// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    T9 端到端样例：被依赖类型 game::Inventory（typeId 1101）

    本文件的包含顺序就是 T5/T6 契约 C7 的标准写法，四条顺序都不可调整：
        (1) 前置声明 struct Inventory —— TypeID_t 特化至少需要该名字已声明
        (2) generated/inventory.typeid.inc —— TypeID_t 特化，必须在 struct 定义之前
            （UseData 展开的 typeID() 会立刻实例化它，放后面报 specialization after instantiation）
        (3) struct 定义 + UseData(Inventory)
        (4) generated/inventory.typedesc.inc —— TypeDesc 特化，必须在 struct 定义之后，
            且在把 Inventory 当字段的依赖方（Player.hpp）之前
            （依赖方在类体解析时就实例化 TypesDesc<...>，需要完整类型）

    两个片段都必须在**全局作用域**包含：片段内部自带 namespace sp，
    特化不能写成全局限定的形式（GCC 拒绝 template<> struct ::sp::X<T> {}）。

    using namespace sp：UseData 展开的 Sz / O / I / DeepCopier / TypesDesc / Base
    都是 sp 里的非限定名，而业务类型放在自己的命名空间里，因此这里把它们引进来。
    作用域仅限 namespace game，不影响包含方。
*/

#include <string>

#include "stream-punk/StreamPunk.hpp"

namespace game {
struct Inventory;   // (1) 前置声明：只需名字可见
}

#include "generated/inventory.typeid.inc"   // (2) TypeID_t 特化（定义之前）

namespace game {
using namespace sp;   // UseData 展开的非限定名（Sz/O/I/DeepCopier/TypesDesc/Base）

struct Inventory : public sp::Base {
#include "generated/inventory.fields.inc"   // 字段成员（struct 体内）
    Inventory() = default;
    UseData(Inventory);
};

} // namespace game

#include "generated/inventory.typedesc.inc"   // (4) TypeDesc 特化（定义之后）
