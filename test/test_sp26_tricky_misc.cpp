// stream-punk_for_cpp26 — 刁钻测试：chrono float Rep / atomic / enum / bitset / 空 tuple
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <string>
#include <chrono>
#include <atomic>
#include <bitset>
#include <tuple>
#include <optional>
#include <limits>
#include <cmath>

using namespace sp26;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

// ============================================================
// 1. chrono::duration 的浮点 Rep（精度丢失）
// ============================================================
void test_chrono_float_rep() {
    std::cout << "=== chrono::duration 浮点 Rep ===\n";
    {
        std::chrono::duration<double, std::milli> d(1234.5678);
        auto r = from_binary<decltype(d)>(to_binary(d));
        // 正确实现应保留小数部分 1234.5678
        check(std::abs(r.count() - 1234.5678) < 1e-6,
              "duration<double,milli> 小数精度不变 (实际 " + std::to_string(r.count()) + ")");
    }
    {
        std::chrono::duration<float, std::ratio<1, 1000>> d(0.125f);
        auto r = from_binary<decltype(d)>(to_binary(d));
        check(r.count() == 0.125f, "duration<float> 0.125 精度不变");
    }
    {
        // 负值 + 小数
        std::chrono::duration<double> d(-2.75);
        auto r = from_binary<decltype(d)>(to_binary(d));
        check(std::abs(r.count() - (-2.75)) < 1e-9, "duration<double> 负小数精度");
    }
    std::cout << "\n";
}

// ============================================================
// 2. atomic<bool> / optional<bool>
// ============================================================
void test_atomic_and_optional_bool() {
    std::cout << "=== atomic<bool> / optional<bool> ===\n";
    {
        // 注意：from_binary<atomic<T>> 无法编译（atomic 不可拷贝，from_binary 按值返回）。
        // 这里用手动 I 反序列化到预构造对象，单独验证 atomic 的 write/read 本身是否正确。
        std::atomic<bool> a(true);
        std::stringstream ss; O o(ss); serialize(o, a);
        std::stringstream ss2(ss.str()); I i(ss2);
        std::atomic<bool> r(false);
        deserialize(i, r);
        check(r.load() == true, "atomic<bool> true（手动 I）");
    }
    {
        std::optional<bool> o = true;
        auto r = from_binary<std::optional<bool>>(to_binary(o));
        check(r.has_value() && *r == true, "optional<bool> true");
    }
    {
        std::optional<bool> o = std::nullopt;
        auto r = from_binary<std::optional<bool>>(to_binary(o));
        check(!r.has_value(), "optional<bool> empty");
    }
    std::cout << "\n";
}

// ============================================================
// 3. enum 极端值（负值 / 大 unsigned 值）
// ============================================================
enum class SignedEnum : i16 { NEG = -32768, ZERO = 0, POS = 32767 };
enum class BigUnsignedEnum : u64 { HUGE = 1ull << 63 };

void test_enum_extreme() {
    std::cout << "=== enum 极端值 ===\n";
    check(from_binary<SignedEnum>(to_binary(SignedEnum::NEG)) == SignedEnum::NEG, "enum i16 min");
    check(from_binary<SignedEnum>(to_binary(SignedEnum::POS)) == SignedEnum::POS, "enum i16 max");
    check(from_binary<BigUnsignedEnum>(to_binary(BigUnsignedEnum::HUGE)) == BigUnsignedEnum::HUGE, "enum u64 bit63");
    std::cout << "\n";
}

// ============================================================
// 4. bitset 全位/高位（含 8、9、15、16 这类跨字节边界）
// ============================================================
void test_bitset_full() {
    std::cout << "=== bitset 高位/全位 ===\n";
    auto roundtrip_bitset = [](auto N) {
        std::bitset<N> bs;
        bs.set();      // 全部位置 1
        auto r = from_binary<std::bitset<N>>(to_binary(bs));
        bool ok = (r == bs);
        return ok;
    };
    check(roundtrip_bitset(std::integral_constant<size_t, 1>{}), "bitset<1> all set");
    check(roundtrip_bitset(std::integral_constant<size_t, 8>{}), "bitset<8> all set");
    check(roundtrip_bitset(std::integral_constant<size_t, 9>{}), "bitset<9> all set");
    check(roundtrip_bitset(std::integral_constant<size_t, 15>{}), "bitset<15> all set");
    check(roundtrip_bitset(std::integral_constant<size_t, 16>{}), "bitset<16> all set");
    check(roundtrip_bitset(std::integral_constant<size_t, 31>{}), "bitset<31> all set");
    check(roundtrip_bitset(std::integral_constant<size_t, 32>{}), "bitset<32> all set");
    check(roundtrip_bitset(std::integral_constant<size_t, 63>{}), "bitset<63> all set");
    check(roundtrip_bitset(std::integral_constant<size_t, 64>{}), "bitset<64> all set");
    check(roundtrip_bitset(std::integral_constant<size_t, 255>{}), "bitset<255> all set");
    std::cout << "\n";
}

// ============================================================
// 5. 空 tuple
// ============================================================
void test_empty_tuple() {
    std::cout << "=== 空 tuple ===\n";
    std::tuple<> t;
    auto r = from_binary<std::tuple<>>(to_binary(t));
    check(true, "空 tuple 往返不崩溃（无数据）");
    std::cout << "\n";
}

int main() {
    std::cout << std::unitbuf;
    std::cout << "============================================\n";
    std::cout << "  sp26 tricky: chrono-float / atomic / enum / bitset\n";
    std::cout << "============================================\n\n";

    test_chrono_float_rep();
    test_atomic_and_optional_bool();
    test_enum_extreme();
    test_bitset_full();
    test_empty_tuple();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}