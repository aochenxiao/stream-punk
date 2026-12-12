// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type 代码生成器（T5）

    生成物（T5/T6 契约 C4 / C8；形状即契约 C2，包含位置受 C7 约束）：
        generated/registry.gen.hpp      SP_GEN_TYPES / SP_GEN_INIT（不含任何类型特化）
        generated/<key>.typeid.inc      TypeID_t 显式特化——必须在 struct T 定义之前包含
        generated/<key>.typedesc.inc    TypeDesc 显式特化——必须在 struct T 定义之后、
                                        在把 T 当字段的依赖方之前包含
        generated/<key>.fields.inc      字段 X 宏片段，供手写 .hpp 在 struct 内 #include

    为什么按类型拆、而不是把特化堆进 registry.gen.hpp（契约 C7 的实测结论）：
    单体文件若在第一个类型定义后就被包含，会为尚未定义的类型生成 TypeDesc<>，编译失败。

    绝不产出、覆盖手写类型 .hpp；也不做任何 C++ 源码解析/改写。

    确定性（契约 C5）：输出只依赖 TypeRecord 的内容，按 typeId 升序、文件名升序，
    不含时间戳/随机数/目录遍历顺序。
*/

#include "sp_type/model.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace sp_type {

namespace fs = std::filesystem;

// 生成物顶部的「禁止手工编辑」标记（契约 C2 / 计划 §7.2 要求）。
inline constexpr char const* kGeneratedMarker = "// 自动生成，禁止手工编辑";

// 一个生成物：name 是相对 generatedDir 的文件名，content 是完整文本。
struct GeneratedFile {
    std::string name;
    std::string content;
};

/*
    纯函数：把登记记录渲染成生成物，不落盘。
    跳过 status=deleted 的墓碑（墓碑仍占住 typeId，但不进注册表、不出任何每类型片段）。
    返回按 name 升序，保证同一输入逐字节确定。
*/
std::vector<GeneratedFile> render(std::vector<TypeRecord> const& recs);

/*
    渲染并写盘到 generatedDir（目录不存在则创建）。
    只写 render() 给出的文件；不删除、不改动其它文件，因此不会碰手写 .hpp。
    返回实际写入的路径（与 render 的顺序一致）。
*/
std::vector<fs::path> generate(std::vector<TypeRecord> const& recs, fs::path const& generatedDir);

} // namespace sp_type
