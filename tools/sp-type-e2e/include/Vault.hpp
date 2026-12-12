// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    T13 端到端样例：全局命名空间类型 Vault（typeId 1201）

    存在的理由：计划 §9.4 的官方示例 `sp-type add player --class Player` 用的是**裸类名**
    （className 不含 "::"）。此前 qual_name 只在含 "::" 时补全局前缀，生成物写成
    `template<> struct TypeID_t<Player>` —— 片段本身在 namespace sp 内，这里的 Player
    被解析成 sp::Player（不存在），手写 .hpp 一包含就编译失败。
    既有样例 game::Player / game::Inventory 都含 "::"，恰好绕过该缺陷；
    本文件用**真实编译**（不是字符串断言）覆盖裸名路径。

    包含顺序仍按契约 C7，四条不可调整：
        (1) 前置声明 struct Vault —— TypeID_t 特化至少需要该名字已声明
        (2) generated/vault.typeid.inc —— TypeID_t 特化，必须在 struct 定义之前
        (3) struct 定义 + UseData(Vault)
        (4) generated/vault.typedesc.inc —— TypeDesc 特化，必须在 struct 定义之后

    与 game/Inventory.hpp 的唯一差别：Vault 自己在**全局命名空间**，没有外层 namespace
    可以包裹 using namespace sp，所以那行必须写在全局作用域。
    UseData 展开的 Sz / O / I / DeepCopier / TypesDesc / Base 都是 sp 里的非限定名。
*/

#include <string>

#include "stream-punk/StreamPunk.hpp"

struct Vault;   // (1) 前置声明：只需名字可见

#include "generated/vault.typeid.inc"   // (2) TypeID_t<::Vault> 特化（定义之前）

using namespace sp;   // UseData 展开的非限定名；裸名类型只能放在全局作用域

struct Vault : public sp::Base {
#include "generated/vault.fields.inc"   // 字段成员（struct 体内）
    Vault() = default;
    UseData(Vault);
};

#include "generated/vault.typedesc.inc"   // (4) TypeDesc 特化（定义之后）
