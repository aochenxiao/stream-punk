// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    T9 端到端样例：依赖方 game::Player（typeId 1102），含一个 Inventory 字段

    契约 C7 的两条位置约束在这里体现：
      - Player 自己的 TypeID_t 必须在 struct Player 之前（由 player.typeid.inc 提供）；
      - Inventory 的 TypeDesc 必须已经可见 —— 由 game/Inventory.hpp 尾部的
        inventory.typedesc.inc 带来，所以本文件第一件事就是包含它。
        少了这一条，Player 的 _desc 在类体解析时拿不到完整的 TypeDesc<Inventory>。

    Player 自己的 typedesc.inc 同样放在 struct 之后（供 Player 的依赖方使用）。
*/

#include <string>

#include "game/Inventory.hpp"   // 先包含被依赖类型（其尾部已含 TypeDesc<Inventory>）

#include "stream-punk/StreamPunk.hpp"

namespace game {
struct Player;
}

#include "generated/player.typeid.inc"   // TypeID_t 特化（定义之前）

namespace game {
using namespace sp;   // UseData 展开的非限定名（Sz/O/I/DeepCopier/TypesDesc/Base）

struct Player : public sp::Base {
#include "generated/player.fields.inc"   // 字段成员（含 game::Inventory inventory）
    Player() = default;
    UseData(Player);
};

} // namespace game

#include "generated/player.typedesc.inc"   // TypeDesc 特化（定义之后）
