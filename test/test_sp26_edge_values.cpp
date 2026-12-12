// stream-punk_for_cpp26 — 刁钻测试：数值边界、字符串、二进制格式、错误处理
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <cmath>
#include <limits>
#include <string>
#include <vector>
#include <optional>
#include <variant>
#include <chrono>
#include <filesystem>
#include <memory>

using sp26::u8; using sp26::u16; using sp26::u32; using sp26::u64;
using sp26::i8; using sp26::i16; using sp26::i32; using sp26::i64;
using sp26::f32; using sp26::f64; using sp26::Sz;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

// ============================================================
// 1. 数值边界值
// ============================================================
void test_boundary_values() {
    std::cout << "=== 数值边界值 ===\n";
    check(sp26::from_binary<u8>(sp26::to_binary(std::numeric_limits<u8>::min())) == 0, "u8 min");
    check(sp26::from_binary<u8>(sp26::to_binary(std::numeric_limits<u8>::max())) == 255, "u8 max");
    check(sp26::from_binary<u16>(sp26::to_binary(std::numeric_limits<u16>::max())) == 65535, "u16 max");
    check(sp26::from_binary<u32>(sp26::to_binary(std::numeric_limits<u32>::max())) == 4294967295u, "u32 max");
    check(sp26::from_binary<u64>(sp26::to_binary(std::numeric_limits<u64>::max())) == 18446744073709551615ull, "u64 max");
    check(sp26::from_binary<i8>(sp26::to_binary(std::numeric_limits<i8>::min())) == -128, "i8 min");
    check(sp26::from_binary<i8>(sp26::to_binary(std::numeric_limits<i8>::max())) == 127, "i8 max");
    check(sp26::from_binary<i16>(sp26::to_binary(std::numeric_limits<i16>::min())) == -32768, "i16 min");
    check(sp26::from_binary<i32>(sp26::to_binary(std::numeric_limits<i32>::min())) == std::numeric_limits<i32>::min(), "i32 min");
    check(sp26::from_binary<i64>(sp26::to_binary(std::numeric_limits<i64>::min())) == std::numeric_limits<i64>::min(), "i64 min");
    check(sp26::from_binary<u32>(sp26::to_binary(static_cast<u32>(0))) == 0, "u32 zero");
    check(sp26::from_binary<i32>(sp26::to_binary(static_cast<i32>(0))) == 0, "i32 zero");
    check(sp26::from_binary<f64>(sp26::to_binary(0.0)) == 0.0, "f64 zero");
    check(sp26::from_binary<f32>(sp26::to_binary(0.0f)) == 0.0f, "f32 zero");
    f64 neg_zero = -0.0;
    check(sp26::from_binary<f64>(sp26::to_binary(neg_zero)) == neg_zero, "f64 negative zero");
    f64 inf = std::numeric_limits<f64>::infinity();
    f64 neg_inf = -std::numeric_limits<f64>::infinity();
    f64 nan_val = std::numeric_limits<f64>::quiet_NaN();
    f64 min_denorm = std::numeric_limits<f64>::denorm_min();
    check(std::isinf(sp26::from_binary<f64>(sp26::to_binary(inf))), "f64 +inf");
    check(std::isinf(sp26::from_binary<f64>(sp26::to_binary(neg_inf))), "f64 -inf");
    check(std::isnan(sp26::from_binary<f64>(sp26::to_binary(nan_val))), "f64 NaN");
    check(sp26::from_binary<f64>(sp26::to_binary(min_denorm)) == min_denorm, "f64 denorm_min");
    std::cout << "\n";
}

// ============================================================
// 2. 字符串刁钻测试
// ============================================================
void test_string_edge_cases() {
    std::cout << "=== 字符串刁钻测试 ===\n";
    check(sp26::from_binary<std::string>(sp26::to_binary(std::string(""))).empty(), "empty string");
    check(sp26::from_binary<std::string>(sp26::to_binary(std::string("X"))) == "X", "single char");

    std::string with_null("AB\0CD\0EF", 7);
    auto data = sp26::to_binary(with_null);
    auto result = sp26::from_binary<std::string>(data);
    check(result.size() == 7, "embedded null: size");
    check(result[0] == 'A', "embedded null: [0]");
    check(result[2] == '\0', "embedded null: [2]");
    check(result[3] == 'C', "embedded null: [3]");
    check(result[5] == '\0', "embedded null: [5]");
    check(result[6] == 'E', "embedded null: [6]");

    std::string chinese = "\344\275\240\345\245\275\344\270\226\347\225\214\357\274\201Hello, \344\270\226\347\225\214!";
    check(sp26::from_binary<std::string>(sp26::to_binary(chinese)) == chinese, "Chinese Unicode");

    std::string emoji = "Hello \360\237\216\211\360\237\214\215\360\237\232\200!";
    check(sp26::from_binary<std::string>(sp26::to_binary(emoji)) == emoji, "emoji");

    std::string long_str(10000, 'Z');
    check(sp26::from_binary<std::string>(sp26::to_binary(long_str)) == long_str, "long string 10KB");

    std::string controls = "\x01\x02\x03\x1F\x7F";
    check(sp26::from_binary<std::string>(sp26::to_binary(controls)) == controls, "control chars");

    std::wstring wide = L"Wide String \x5bbd\x5b57\x7b26\x4e32";
    check(sp26::from_binary<std::wstring>(sp26::to_binary(wide)) == wide, "wstring");

    check(sp26::from_binary<std::u16string>(sp26::to_binary(std::u16string{u'a','b','c'})) == std::u16string{u'a','b','c'}, "u16string");
    check(sp26::from_binary<std::u32string>(sp26::to_binary(std::u32string{U'x',U'y',U'z'})) == std::u32string{U'x',U'y',U'z'}, "u32string");

    {
        std::string s1 = "short", s2 = "";
        std::string s3(500, 'B');
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, s1); sp26::serialize(o, s2); sp26::serialize(o, s3);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::string r1, r2, r3;
        sp26::deserialize(i, r1); sp26::deserialize(i, r2); sp26::deserialize(i, r3);
        check(s1 == r1, "mixed sizes: short");
        check(r2.empty(), "mixed sizes: empty");
        check(s3 == r3, "mixed sizes: long");
    }
    std::cout << "\n";
}

// ============================================================
// 3. 二进制格式验证
// ============================================================
struct Point { f64 x, y, z; };
SP_REFLECT(Point, x, y, z)

void test_binary_format() {
    std::cout << "=== 二进制格式验证 ===\n";
    auto d8 = sp26::to_binary(static_cast<u8>(0xAB));
    check(d8.size() == 1, "u8 size");
    check(static_cast<u8>(d8[0]) == 0xAB, "u8 byte");

    check(sp26::to_binary(static_cast<u16>(0xABCD)).size() == 2, "u16 size");
    check(sp26::to_binary(static_cast<u32>(0x12345678)).size() == 4, "u32 size");
    check(sp26::to_binary(static_cast<u64>(0x1122334455667788)).size() == 8, "u64 size");
    check(sp26::to_binary(true).size() == 1, "bool true size");
    check(sp26::to_binary(false).size() == 1, "bool false size");
    check(sp26::to_binary(std::string("ABCD")).size() == 8, "string size");
    check(sp26::to_binary(std::vector<u32>{1, 2, 3}).size() == 16, "vector<u32,3> size");
    check(sp26::to_binary(std::vector<u32>{}).size() == 4, "empty vector size");

    Point p{1.0, 2.0, 3.0};
    check(sp26::to_binary(p).size() == 24, "Point size (3*doubles)");

    sp26::StreamPunkTime t{1234567890, 987654321};
    check(sp26::to_binary(t).size() == 16, "StreamPunkTime size");
    check(sp26::to_binary(std::optional<i32>(42)).size() == 5, "optional<i32> size (1+4)");
    check(sp26::to_binary(std::optional<i32>{}).size() == 1, "optional empty size");
    check(sp26::to_binary(std::variant<i32, f64>(std::in_place_index<0>, 42)).size() == 4 + 4, "variant<i32> size (4+4)");
    std::cout << "\n";
}

// ============================================================
// 4. 错误处理
// ============================================================
void test_error_handling() {
    std::cout << "=== 错误处理 ===\n";
    try {
        std::stringstream empty_ss;
        sp26::I i(empty_ss);
        u32 val;
        sp26::deserialize(i, val);
        check(false, "empty stream should throw");
    } catch (const sp26::SpDataError&) { check(true, "empty stream throws SpDataError"); }
    catch (...) { check(false, "wrong exception type"); }

    try {
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, std::string("Hello World!"));
        std::string data = ss.str();
        std::string truncated = data.substr(0, 8);
        std::stringstream ss2(truncated);
        sp26::I i(ss2);
        std::string result;
        sp26::deserialize(i, result);
        check(false, "truncated string should throw");
    } catch (const sp26::SpDataError&) { check(true, "truncated string throws SpDataError"); }
    catch (...) { check(false, "wrong exception type for truncated string"); }

    try {
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, std::vector<u32>{1, 2, 3, 4, 5});
        std::string data = ss.str();
        std::string truncated = data.substr(0, 8);
        std::stringstream ss2(truncated);
        sp26::I i(ss2);
        std::vector<u32> result;
        sp26::deserialize(i, result);
        check(false, "truncated vector should throw");
    } catch (const sp26::SpDataError&) { check(true, "truncated vector throws SpDataError"); }
    catch (...) { check(false, "wrong exception type for truncated vector"); }

    try {
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, static_cast<Sz>(999));
        sp26::serialize(o, static_cast<i32>(0));
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::variant<i32, f64, std::string> v;
        sp26::deserialize(i, v);
        check(false, "invalid variant index should throw");
    } catch (const sp26::SpDataError&) { check(true, "invalid variant index throws SpDataError"); }
    catch (...) { check(false, "wrong exception type for invalid variant index"); }

    try {
        std::string empty;
        std::stringstream ss(empty);
        sp26::I i(ss);
        std::optional<i32> opt;
        sp26::deserialize(i, opt);
        check(false, "truncated optional should throw");
    } catch (const sp26::SpDataError&) { check(true, "truncated optional throws SpDataError"); }
    catch (...) { check(false, "wrong exception type for truncated optional"); }
    std::cout << "\n";
}

int main() {
    std::cout << "============================================\n";
    std::cout << "  sp26 edge: values / strings / format / errors\n";
    std::cout << "============================================\n\n";

    test_boundary_values();
    test_string_edge_cases();
    test_binary_format();
    test_error_handling();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}