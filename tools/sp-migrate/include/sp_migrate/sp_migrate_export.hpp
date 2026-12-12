// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once
// ============================================================
// sp_migrate_export.hpp — 业务侧导出模板（header-only）
//
// 在"业务代码"里用它把当前结构的版本元数据导出为存档文件，
// 之后转换工具 / 静态库只依赖这份存档即可工作，业务类型可继续演进。
//
// 用法：
//   // 1) 在 include 任何 StreamPunk 头之前，注册自定义类型
//   //    （demo 里用 demo/custom_type.hpp；也可以自己 #define Xt_CustomType）
//   // 2) 收集各版本：
//   auto v1 = sp_migrate::captureVersion<V1Player>(1);
//   auto v2 = sp_migrate::captureVersion<V2Player>(
//                 2, {{"score", "rank"}, {"stamina", "power"}});   // 改名：旧名→新名
//   // 3) 导出存档：
//   sp_migrate::exportArchiveFile("versions.dat", {v1, v2});
//
// 注意：本头需要 StreamPunk.hpp（X 宏类型体系），只用于导出侧；
//       转换侧（只编译一次的 lib / CLI）只需要 sp_migrate.hpp。
// ============================================================

#include "sp_migrate/sp_migrate.hpp"
#include "stream-punk/StreamPunk.hpp"
#include "stream-punk/StreamPunkVersion.hpp"

namespace sp_migrate {

// 从 C++ 类型捕获一个版本的结构元数据（编译期 X 宏抓字段）
// renames：相对父版本的改名记录（旧名 → 新名），无改名可省略
// overrideTypeID：非 0 时覆盖 typeID。
//   注意：同一逻辑类型的结构演进应保持 typeID 稳定（设计 §6/§11.2）；
//   当新版本用不同的 C++ 类型名（如 V2Player）时，请传入旧版本的 typeID，
//   否则两个版本会以不同 typeID 注册，无法互转。
template<typename T>
TypeVersionMetaData captureVersion(
    uint32_t structVer,
    std::vector<std::pair<std::string, std::string>> const& renames = {},
    uint32_t overrideTypeID = 0) {
    auto m = sp_version::captureTypeMeta<T>(structVer);
    TypeVersionMetaData out;
    out.typeID = overrideTypeID != 0 ? overrideTypeID : m.typeID;
    out.className = m.className;
    out.structVer = structVer;
    out.renames = renames;
    out.fields.reserve(m.fields.size());
    for (auto const& f : m.fields) {
        FieldMeta fm;
        fm.name = f.name;
        fm.desc = descriptorToString(f.desc);
        out.fields.push_back(std::move(fm));
    }
    return out;
}

// 便捷：收集多个版本 → 构建存档 → 写文件
inline void exportArchiveFile(std::string const& path,
                              std::vector<TypeVersionMetaData> const& versions) {
    auto arc = buildArchive(versions);
    saveArchiveFile(arc, path);
}

} // namespace sp_migrate
