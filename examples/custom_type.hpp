#pragma once
// 用户自定义类型注册文件
// 此文件由 StreamPunk.hpp 自动包含，用户在此定义 Xt_CustomType 宏
// 当前用于测试：引入 00-demo-types 中的自定义类型
#include "00-demo-types/customData.hpp"

#undef Xt_CustomType
#define Xt_CustomType(X__) \
    Xt_CustomType_DEMO(X__)