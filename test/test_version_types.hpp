#pragma once
// 数据版本演进测试专用类型
// 抽到共享头文件，让所有相关测试目标都能看到完整定义。
// 类型标识不依赖 Xt_CustomType：Xt_CustomType 来自 examples/custom_type.hpp（不可改），
// 所以这里用显式 TypeID_t 特化给每个型号一个稳定且互不相同的 typeId。

#include <map>
#include <optional>
#include <string>
#include <vector>
#include "stream-punk/StreamPunk.hpp"

namespace sp {

struct V1Player;
struct V2Player;

// ===================== 类型身份 =====================
// VersionSchemaRegistry 以 typeID 为主键（versions_[meta.typeID]），而 TypeID_t 的默认值
// 是 e_unknowType，会让不同测试类型塌缩成同一个类型（reg.size() 断言依赖它们互不相同）。
// 显式 id 取 e_customType 之后，避开 Xt_CustomType 已占用的连续枚举区间，不会与 demo 类型撞号。
// 必须写在 UseData 之前：UseData 展开的 typeID() 会立刻实例化 TypeID_t<T>。
template<> struct TypeID_t<V1Player> {
    constexpr inline static Sz id = static_cast<Sz>(E_type::e_customType) + 1;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
template<> struct TypeID_t<V2Player> {
    constexpr inline static Sz id = static_cast<Sz>(E_type::e_customType) + 2;
    constexpr inline static E_type::E kind = E_type::e_customType;
};

// ===================== 旧版本结构（structVer = 1） =====================
struct V1Player : public Base {
#define Xt_V1Player(X__) \
    X__(std::string, name, "") \
    X__(i32, level, 0) \
    X__(f64, score, 0.0) \
    X__(bool, active, false) \
    X__(std::vector<i32>, kills, {}) \
    X__(i64, stamina, 0) \
    X__(std::map<std::string DH i32>, inventory, {}) \
    X__(std::optional<std::string>, nickname, std::nullopt)

    V1Player() = default;
    UseData(V1Player);
};

// ===================== 新版本结构（structVer = 2） =====================
// 变更：+title(增) ；level i32→i64(类型)；kills i32→i64(元素换算)；score→rank(f64→i32 改名+类型)；
//       stamina→power(i64→u32 改名+类型)；inventory 值 i32→i64；-active(删)；nickname 保持
struct V2Player : public Base {
#define Xt_V2Player(X__) \
    X__(std::string, title, "") \
    X__(std::string, name, "") \
    X__(i64, level, 0) \
    X__(std::vector<i64>, kills, {}) \
    X__(i32, rank, 0) \
    X__(u32, power, 0) \
    X__(std::map<std::string DH i64>, inventory, {}) \
    X__(std::optional<std::string>, nickname, std::nullopt)

    V2Player() = default;
    UseData(V2Player);
};

// ===== 指纹测试：结构相同、默认值不同 =====
struct FpA : public Base {
#define Xt_FpA(X__) \
    X__(i32, a, 0) \
    X__(std::string, b, "x")
    FpA() = default;
    UseData(FpA);
};
struct FpB : public Base {
#define Xt_FpB(X__) \
    X__(i32, a, 99) \
    X__(std::string, b, "y")
    FpB() = default;
    UseData(FpB);
};

// ===== 父定义被改（破坏性：删字段） =====
struct V1PlayerTampered : public Base {
#define Xt_V1PlayerTampered(X__) \
    X__(std::string, name, "") \
    X__(i32, level, 0) \
    X__(f64, score, 0.0) \
    X__(std::vector<i32>, kills, {}) \
    X__(i64, stamina, 0) \
    X__(std::map<std::string DH i32>, inventory, {}) \
    X__(std::optional<std::string>, nickname, std::nullopt)
    // 相比 V1Player 删掉了 active → 破坏性改动

    V1PlayerTampered() = default;
    UseData(V1PlayerTampered);
};

// ===== 父定义被改（安全方向：加字段） =====
struct V1PlayerExtended : public Base {
#define Xt_V1PlayerExtended(X__) \
    X__(std::string, name, "") \
    X__(i32, level, 0) \
    X__(f64, score, 0.0) \
    X__(bool, active, false) \
    X__(std::vector<i32>, kills, {}) \
    X__(i64, stamina, 0) \
    X__(std::map<std::string DH i32>, inventory, {}) \
    X__(std::optional<std::string>, nickname, std::nullopt) \
    X__(i32, extra, 0)
    // 相比 V1Player 多了 extra → 安全方向改动

    V1PlayerExtended() = default;
    UseData(V1PlayerExtended);
};

} // namespace sp
