#pragma once
// 测试用自定义类型注册文件
// 包含 demo 类型 + 测试专用类型（Animal/Dog/WorkingDog）
// 测试目标的 include 路径中 test/ 优先于 examples/，
// 因此 StreamPunk.hpp 会找到此文件而非 examples/custom_type.hpp

#include "00-demo-types/customData.hpp"

// 追加测试专用类型的前向声明
namespace sp {
struct Animal;
struct Dog;
struct WorkingDog;
struct V1Player;
struct V2Player;
struct FpA;
struct FpB;
struct V1PlayerTampered;
struct V1PlayerExtended;
}

// 重新定义 Xt_CustomType：demo 类型 + 测试专用类型
#undef Xt_CustomType
#define Xt_CustomType(X__) \
    Xt_CustomType_DEMO(X__) \
    X__(sp::Animal, Animal) \
    X__(sp::Dog, Dog) \
    X__(sp::WorkingDog, WorkingDog) \
    X__(sp::V1Player, V1Player) \
    X__(sp::V2Player, V2Player) \
    X__(sp::FpA, FpA) \
    X__(sp::FpB, FpB) \
    X__(sp::V1PlayerTampered, V1PlayerTampered) \
    X__(sp::V1PlayerExtended, V1PlayerExtended)