#pragma once
// demo 专用类型注册文件（demo 可独立构建；本目录在 include 路径最前，
// 因此优先于 examples/custom_type.hpp，不会与全局 demo 类型冲突）
namespace sp {
struct V1Player;
struct V2Player;
}

#define Xt_CustomType(X__) \
    X__(sp::V1Player, V1Player) \
    X__(sp::V2Player, V2Player)
