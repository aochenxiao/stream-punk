// stream-punk_for_cpp26 — 刁钻测试：容器、结构体嵌套、Optional/Tuple/Variant
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <cmath>
#include <vector>
#include <deque>
#include <list>
#include <forward_list>
#include <set>
#include <unordered_set>
#include <map>
#include <unordered_map>
#include <array>
#include <bitset>
#include <optional>
#include <tuple>
#include <variant>
#include <string>
#include <numeric>
#include <memory>

using sp26::u8; using sp26::u16; using sp26::u32; using sp26::u64;
using sp26::i8; using sp26::i16; using sp26::i32; using sp26::i64;
using sp26::f32; using sp26::f64; using sp26::Sz;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

template<typename T>
bool compare_floating(T a, T b) {
    if (std::isnan(a) && std::isnan(b)) return true;
    return std::abs(a - b) < 0.0001;
}

// ============================================================
// 结构体定义
// ============================================================
struct Level3 { f64 value = 0.0; };
SP_REFLECT(Level3, value)

struct Level2 { i32 id = 0; Level3 child; std::string name; };
SP_REFLECT(Level2, id, child, name)

struct Level1 { u64 timestamp = 0; Level2 middle; std::vector<Level2> siblings; bool active = false; };
SP_REFLECT(Level1, timestamp, middle, siblings, active)

struct ManyMembers {
    u8  f1=0; u16 f2=0; u32 f3=0; u64 f4=0;
    i8  f5=0; i16 f6=0; i32 f7=0; i64 f8=0;
    f32 f9=0; f64 f10=0; bool f11=false; char f12=0;
    std::string f13; std::string f14;
};
SP_REFLECT(ManyMembers, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14)

struct PointerBundle {
    std::shared_ptr<u32> sptr;
    std::unique_ptr<f64> uptr;
    i32* rawPtr = nullptr;
};
SP_REFLECT(PointerBundle, sptr, uptr, rawPtr)

enum class BigFlagEnum : u64 {
    NONE=0, BIT0=1ull<<0, BIT32=1ull<<32, BIT63=1ull<<63, ALL=0xFFFFFFFFFFFFFFFFull
};

// ============================================================
// 1. 容器刁钻测试
// ============================================================
void test_container_edge_cases() {
    std::cout << "=== 容器刁钻测试 ===\n";

    {
        std::vector<i32> large(10000);
        std::iota(large.begin(), large.end(), 0);
        auto result = sp26::from_binary<std::vector<i32>>(sp26::to_binary(large));
        check(result.size() == 10000, "large vector: size");
        check(result[0] == 0, "large vector: [0]");
        check(result[5000] == 5000, "large vector: [5000]");
        check(result[9999] == 9999, "large vector: [9999]");
    }

    {
        std::vector<std::vector<std::vector<i32>>> nested3d = {{{1,2},{3,4}},{{5,6},{7,8}}};
        auto result = sp26::from_binary<decltype(nested3d)>(sp26::to_binary(nested3d));
        check(result.size() == 2, "nested3d: outer size");
        check(result[0][0].size() == 2, "nested3d: inner size");
        check(result[0][0][0] == 1, "nested3d: [0][0][0]");
        check(result[1][1][1] == 8, "nested3d: [1][1][1]");
    }

    {
        std::map<i32, std::string> big_map;
        for (int i = 0; i < 100; ++i) big_map[i] = "value_" + std::to_string(i);
        auto result = sp26::from_binary<decltype(big_map)>(sp26::to_binary(big_map));
        check(result.size() == 100, "big map: size");
        check(result[0] == "value_0", "big map: [0]");
        check(result[50] == "value_50", "big map: [50]");
        check(result[99] == "value_99", "big map: [99]");
    }

    {
        std::map<std::string, std::vector<f64>> complex_map;
        complex_map["a"] = {1.1, 2.2}; complex_map["b"] = {3.3, 4.4, 5.5};
        auto result = sp26::from_binary<decltype(complex_map)>(sp26::to_binary(complex_map));
        check(result.size() == 2, "map<vector>: size");
        check(result["a"].size() == 2, "map<vector>: a size");
        check(compare_floating(result["a"][0], 1.1), "map<vector>: a[0]");
        check(result["b"].size() == 3, "map<vector>: b size");
        check(compare_floating(result["b"][2], 5.5), "map<vector>: b[2]");
    }

    {
        std::array<f64, 5> arr = {0.1, 0.2, 0.3, 0.4, 0.5};
        auto result = sp26::from_binary<decltype(arr)>(sp26::to_binary(arr));
        check(result.size() == 5, "array: size");
        check(compare_floating(result[0], 0.1), "array: [0]");
        check(compare_floating(result[4], 0.5), "array: [4]");
    }

    {
        auto test_bs = [](auto N) {
            std::bitset<N> bs; bs.set(0); bs.set(N-1);
            auto r = sp26::from_binary<std::bitset<N>>(sp26::to_binary(bs));
            return r[0] && r[N-1];
        };
        check(test_bs(std::integral_constant<size_t,1>{}), "bitset<1>");
        check(test_bs(std::integral_constant<size_t,7>{}), "bitset<7>");
        check(test_bs(std::integral_constant<size_t,31>{}), "bitset<31>");
        check(test_bs(std::integral_constant<size_t,64>{}), "bitset<64>");
        check(test_bs(std::integral_constant<size_t,255>{}), "bitset<255>");
    }

    {
        std::deque<std::string> dq;
        for (int i = 0; i < 500; ++i) dq.push_back("item_" + std::to_string(i));
        auto result = sp26::from_binary<decltype(dq)>(sp26::to_binary(dq));
        check(result.size() == 500, "deque: size");
        check(result.front() == "item_0", "deque: front");
        check(result.back() == "item_499", "deque: back");
    }

    {
        std::set<i32> s = {5, 3, 1, 4, 2};
        auto result = sp26::from_binary<decltype(s)>(sp26::to_binary(s));
        check(result.size() == 5, "set: size");
        i32 expected = 1;
        for (auto v : result) { check(v == expected, "set: " + std::to_string(v)); ++expected; }
    }

    {
        std::forward_list<u32> fl = {100, 200, 300};
        auto result = sp26::from_binary<decltype(fl)>(sp26::to_binary(fl));
        auto it = result.begin();
        check(*it == 100, "forward_list: [0]"); ++it;
        check(*it == 200, "forward_list: [1]"); ++it;
        check(*it == 300, "forward_list: [2]");
    }

    {
        std::unordered_set<std::string> us = {"red", "green", "blue"};
        auto result = sp26::from_binary<decltype(us)>(sp26::to_binary(us));
        check(result.size() == 3, "unordered_set: size");
        check(result.count("red") == 1, "unordered_set: red");
        check(result.count("green") == 1, "unordered_set: green");
        check(result.count("blue") == 1, "unordered_set: blue");
    }
    std::cout << "\n";
}

// ============================================================
// 2. 结构体嵌套
// ============================================================
void test_struct_edge_cases() {
    std::cout << "=== 结构体嵌套 ===\n";

    {
        Level1 l1;
        l1.timestamp = 1234567890123;
        l1.middle.id = 42; l1.middle.child.value = 3.14159; l1.middle.name = "middle";
        l1.siblings = {Level2{1, Level3{1.1}, "sib1"}, Level2{2, Level3{2.2}, "sib2"}};
        l1.active = true;
        auto result = sp26::from_binary<Level1>(sp26::to_binary(l1));
        check(result.timestamp == 1234567890123, "nest3: timestamp");
        check(result.middle.id == 42, "nest3: middle.id");
        check(compare_floating(result.middle.child.value, 3.14159), "nest3: child.value");
        check(result.middle.name == "middle", "nest3: middle.name");
        check(result.siblings.size() == 2, "nest3: siblings size");
        check(result.siblings[1].name == "sib2", "nest3: siblings[1].name");
        check(result.active == true, "nest3: active");
    }

    {
        ManyMembers m;
        m.f1=255; m.f2=65535; m.f3=4294967295u; m.f4=18446744073709551615ull;
        m.f5=-128; m.f6=-32768; m.f7=-2147483648; m.f8=std::numeric_limits<i64>::min();
        m.f9=3.14f; m.f10=2.718281828; m.f11=true; m.f12='Z'; m.f13="Hello"; m.f14="World";
        auto result = sp26::from_binary<ManyMembers>(sp26::to_binary(m));
        check(result.f1==255, "many: f1"); check(result.f2==65535, "many: f2");
        check(result.f3==4294967295u, "many: f3"); check(result.f4==18446744073709551615ull, "many: f4");
        check(result.f5==-128, "many: f5"); check(result.f6==-32768, "many: f6");
        check(result.f7==-2147483648, "many: f7"); check(result.f8==std::numeric_limits<i64>::min(), "many: f8");
        check(compare_floating(result.f9, 3.14f), "many: f9"); check(compare_floating(result.f10, 2.718281828), "many: f10");
        check(result.f11==true, "many: f11"); check(result.f12=='Z', "many: f12");
        check(result.f13=="Hello", "many: f13"); check(result.f14=="World", "many: f14");
    }

    {
        PointerBundle pb;
        pb.sptr = std::make_shared<u32>(42);
        pb.uptr = std::make_unique<f64>(3.14159);
        pb.rawPtr = new i32(-100);
        auto result = sp26::from_binary<PointerBundle>(sp26::to_binary(pb));
        check(result.sptr != nullptr, "ptr bundle: sptr not null");
        check(*result.sptr == 42, "ptr bundle: sptr value");
        check(result.uptr != nullptr, "ptr bundle: uptr not null");
        check(compare_floating(*result.uptr, 3.14159), "ptr bundle: uptr value");
        check(result.rawPtr != nullptr, "ptr bundle: rawPtr not null");
        check(*result.rawPtr == -100, "ptr bundle: rawPtr value");
        delete pb.rawPtr;
    }
    std::cout << "\n";
}

// ============================================================
// 3. Optional / Tuple / Variant
// ============================================================
void test_optional_tuple_variant_edge() {
    std::cout << "=== Optional/Tuple/Variant 刁钻 ===\n";

    {
        std::optional<std::optional<i32>> nested = std::optional<i32>(42);
        auto result = sp26::from_binary<decltype(nested)>(sp26::to_binary(nested));
        check(result.has_value() && result->has_value() && **result == 42, "nested optional: value");
    }
    {
        std::optional<std::optional<i32>> nested = std::optional<i32>{};
        auto result = sp26::from_binary<decltype(nested)>(sp26::to_binary(nested));
        check(result.has_value() && !result->has_value(), "nested opt empty inner");
    }
    {
        std::optional<std::optional<i32>> empty;
        auto result = sp26::from_binary<decltype(empty)>(sp26::to_binary(empty));
        check(!result.has_value(), "nested opt empty outer");
    }
    {
        std::optional<std::vector<i32>> opt_vec = std::vector<i32>{1, 2, 3};
        auto result = sp26::from_binary<decltype(opt_vec)>(sp26::to_binary(opt_vec));
        check(result.has_value() && result->size() == 3, "optional<vector>: size");
        check((*result)[0] == 1, "optional<vector>: [0]");
    }

    {
        auto t = std::make_tuple(i32(42), f64(3.14), std::string("hello"), true, u8(255));
        auto result = sp26::from_binary<decltype(t)>(sp26::to_binary(t));
        check(std::get<0>(result)==42, "tuple: i32");
        check(compare_floating(std::get<1>(result), 3.14), "tuple: f64");
        check(std::get<2>(result)=="hello", "tuple: string");
        check(std::get<3>(result)==true, "tuple: bool");
        check(std::get<4>(result)==255, "tuple: u8");
    }

    {
        std::variant<i32, f64, std::string, bool, u8> v = std::string("variant test");
        auto result = sp26::from_binary<decltype(v)>(sp26::to_binary(v));
        check(result.index()==2, "variant: index");
        check(std::get<std::string>(result)=="variant test", "variant: value");
    }

    {
        using V = std::variant<i32, f64, std::string>;
        V v1 = 42; auto r1 = sp26::from_binary<V>(sp26::to_binary(v1));
        check(r1.index()==0 && std::get<0>(r1)==42, "variant switch: i32");
        V v2 = 3.14159; auto r2 = sp26::from_binary<V>(sp26::to_binary(v2));
        check(r2.index()==1 && compare_floating(std::get<1>(r2), 3.14159), "variant switch: f64");
        V v3 = std::string("variant"); auto r3 = sp26::from_binary<V>(sp26::to_binary(v3));
        check(r3.index()==2 && std::get<2>(r3)=="variant", "variant switch: string");
    }

    // 大 variant 类型集
    {
        using BigV = std::variant<i32, f64, std::string, bool, u8, u16, u32, u64, i8, i16>;
        BigV v = u64(999888777666555444ull);
        auto result = sp26::from_binary<BigV>(sp26::to_binary(v));
        check(result.index()==7, "big variant: index");
        check(std::get<7>(result)==999888777666555444ull, "big variant: value");
    }
    std::cout << "\n";
}

// ============================================================
// 4. 空指针与空容器
// ============================================================
void test_null_and_empty() {
    std::cout << "=== 空指针与空容器 ===\n";
    check(sp26::from_binary<std::shared_ptr<i32>>(sp26::to_binary(std::shared_ptr<i32>{})) == nullptr, "null shared_ptr");
    check(sp26::from_binary<std::unique_ptr<f64>>(sp26::to_binary(std::unique_ptr<f64>{})) == nullptr, "null unique_ptr");
    check(sp26::from_binary<i32*>(sp26::to_binary(static_cast<i32*>(nullptr))) == nullptr, "null raw ptr");

    {
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, std::vector<u8>{});
        sp26::serialize(o, std::deque<i32>{});
        sp26::serialize(o, std::list<std::string>{});
        sp26::serialize(o, std::set<f64>{});
        sp26::serialize(o, std::map<i32, bool>{});
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::vector<u8> rv; std::deque<i32> rd; std::list<std::string> rl;
        std::set<f64> rs; std::map<i32, bool> rm;
        sp26::deserialize(i, rv); sp26::deserialize(i, rd);
        sp26::deserialize(i, rl); sp26::deserialize(i, rs);
        sp26::deserialize(i, rm);
        check(rv.empty(), "empty: vector"); check(rd.empty(), "empty: deque");
        check(rl.empty(), "empty: list"); check(rs.empty(), "empty: set");
        check(rm.empty(), "empty: map");
    }
    std::cout << "\n";
}

int main() {
    std::cout << "============================================\n";
    std::cout << "  sp26 edge: containers / structs / opt-tup-var\n";
    std::cout << "============================================\n\n";

    test_container_edge_cases();
    test_struct_edge_cases();
    test_optional_tuple_variant_edge();
    test_null_and_empty();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}