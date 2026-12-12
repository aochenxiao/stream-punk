#pragma once
/*
    test_spoi_common.hpp — SPOI 测试公共类型定义

    确保 test_spoi.cpp 和 test_spoi_builder.cpp 共用同一套类型定义，
    避免 ODR 违规。
*/

#include "test_common.hpp"
#include "stream-punk/StreamPunkSPOI.hpp"
#include "stream-punk/StreamPunkSPOIRange.hpp"
#include <sstream>
#include <vector>

// 前向声明，让 TypeDesc 特化可以引用 sp 命名空间中的类型
namespace sp {
    struct SpoiTestPlayer;
    struct SpoiTestState;
    struct SpoiJoinPlayer;
    struct SpoiJoinState;
}

template<> struct TypeDesc<sp::SpoiTestPlayer> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

template<> struct TypeDesc<sp::SpoiTestState> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

template<> struct TypeDesc<sp::SpoiJoinPlayer> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

template<> struct TypeDesc<sp::SpoiJoinState> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

namespace sp {

struct SpoiTestPlayer : public Base {
    #define Xt_SpoiTestPlayer(X__) \
        X__(std::string, name, "") \
        X__(i32, hp, 100) \
        X__(i32, level, 1) \
        X__(f64, x, 0.0) \
        X__(f64, y, 0.0)
    UseData(SpoiTestPlayer);
};
UseSPOI(SpoiTestPlayer, Xt_SpoiTestPlayer);

struct SpoiTestState : public Base {
    #define Xt_SpoiTestState(X__) \
        X__(std::vector<SpoiTestPlayer>, players, {}) \
        X__(i32, tick, 0) \
        X__(std::string, currentMap, "")
    UseData(SpoiTestState);
};
UseSPOI(SpoiTestState, Xt_SpoiTestState);

// ── 带 map 的测试状态（用于 keys/values 测试）──
// 注意：std::map 的逗号会导致 X 宏解析错误，必须使用类型别名
using SpoiPlayerMap = std::map<std::string, SpoiTestPlayer>;
struct SpoiMapState : public Base {
    #define Xt_SpoiMapState(X__) \
        X__(SpoiPlayerMap, playerMap, {}) \
        X__(std::vector<SpoiTestPlayer>, items, {})
    UseData(SpoiMapState);
};
UseSPOI(SpoiMapState, Xt_SpoiMapState);

// ── 带嵌套容器的玩家（用于 join 测试）──
struct SpoiJoinPlayer : public Base {
    #define Xt_SpoiJoinPlayer(X__) \
        X__(std::string, name, "") \
        X__(std::vector<std::string>, tags, {})
    UseData(SpoiJoinPlayer);
};
UseSPOI(SpoiJoinPlayer, Xt_SpoiJoinPlayer);

struct SpoiJoinState : public Base {
    #define Xt_SpoiJoinState(X__) \
        X__(std::vector<SpoiJoinPlayer>, players, {})
    UseData(SpoiJoinState);
};
UseSPOI(SpoiJoinState, Xt_SpoiJoinState);

} // namespace sp

// ===== 辅助函数：反序列化 SPOI 指令流 =====
inline sp::SpoiStream deserializeStream(std::stringstream& ss) {
    sp::SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    return restored;
}