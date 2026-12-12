#pragma once
// 示例 22 专用的类型注册文件。
// 只在构建本示例时生效（通过 target_include_directories 优先命中），
// 避免把仅在 main.cpp 中定义的类型注册给 sp-gen 等通用目标。

#include "00-demo-types/customData.hpp"

namespace sp {
struct V1Player;
struct V2Player;
} // namespace sp

#undef Xt_CustomType
#define Xt_CustomType(X__) \
    Xt_CustomType_DEMO(X__) \
    X__(sp::V1Player, V1Player) \
    X__(sp::V2Player, V2Player)
