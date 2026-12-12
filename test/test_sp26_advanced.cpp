// stream-punk_for_cpp26 — 高级类型测试
// 编译: g++-16 -std=c++26 -freflection
// 参照: e:\project\stream-punk\test\test_optional.cpp, test_tuple.cpp, test_variant.cpp,
//        test_chrono.cpp, test_pointers.cpp, test_enum.cpp

#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <optional>
#include <tuple>
#include <variant>
#include <chrono>
#include <memory>
#include <cmath>
#include <limits>

using sp26::u8;
using sp26::u16;
using sp26::u32;
using sp26::u64;
using sp26::i8;
using sp26::i16;
using sp26::i32;
using sp26::i64;
using sp26::f32;
using sp26::f64;

int passed = 0;
int failed = 0;

void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

template<typename T>
bool compare_floating(T a, T b) {
    return std::abs(a - b) < 0.0001;
}

// ============================================================
// Optional
// ============================================================

void test_optional_basic() {
    std::cout << "=== optional basic ===\n";

    std::optional<int> opt_value(42);
    auto data = sp26::to_binary(opt_value);
    auto opt_in = sp26::from_binary<std::optional<int>>(data);

    check(opt_in.has_value(), "has_value");
    check(*opt_in == 42, "value");

    std::cout << "\n";
}

void test_optional_string() {
    std::cout << "=== optional string ===\n";

    std::optional<std::string> opt_string("test");
    auto data = sp26::to_binary(opt_string);
    auto opt_in = sp26::from_binary<std::optional<std::string>>(data);

    check(opt_in.has_value(), "has_value");
    check(*opt_in == "test", "value");

    std::cout << "\n";
}

void test_optional_empty() {
    std::cout << "=== optional empty ===\n";

    std::optional<double> empty_opt;
    auto data = sp26::to_binary(empty_opt);
    auto opt_in = sp26::from_binary<std::optional<double>>(data);

    check(!opt_in.has_value(), "empty");

    std::cout << "\n";
}

void test_optional_large() {
    std::cout << "=== optional large value ===\n";

    std::optional<i64> large_opt(1'000'000'000'000);
    auto data = sp26::to_binary(large_opt);
    auto opt_in = sp26::from_binary<std::optional<i64>>(data);

    check(opt_in.has_value(), "has_value");
    check(*opt_in == 1'000'000'000'000, "value");

    std::cout << "\n";
}

// ============================================================
// Tuple
// ============================================================

void test_tuple_basic() {
    std::cout << "=== tuple basic ===\n";

    auto original = std::make_tuple(42, 3.14, std::string("hello"), true);
    auto data = sp26::to_binary(original);
    auto deserialized = sp26::from_binary<std::tuple<int, double, std::string, bool>>(data);

    check(std::get<0>(original) == std::get<0>(deserialized), "int");
    check(compare_floating(std::get<1>(original), std::get<1>(deserialized)), "double");
    check(std::get<2>(original) == std::get<2>(deserialized), "string");
    check(std::get<3>(original) == std::get<3>(deserialized), "bool");

    std::cout << "\n";
}

void test_tuple_single() {
    std::cout << "=== tuple single element ===\n";

    auto original = std::make_tuple(42);
    auto data = sp26::to_binary(original);
    auto deserialized = sp26::from_binary<std::tuple<int>>(data);

    check(std::get<0>(original) == std::get<0>(deserialized), "single int");

    std::cout << "\n";
}

void test_tuple_nested() {
    std::cout << "=== tuple nested ===\n";

    using NestedTuple = std::tuple<std::vector<int>, std::string, double>;
    NestedTuple original = std::make_tuple(
        std::vector<int>{1, 2, 3},
        std::string{"test"},
        5.5
    );
    auto data = sp26::to_binary(original);
    auto deserialized = sp26::from_binary<NestedTuple>(data);

    check(std::get<0>(original) == std::get<0>(deserialized), "vector");
    check(std::get<1>(original) == std::get<1>(deserialized), "string");
    check(compare_floating(std::get<2>(original), std::get<2>(deserialized)), "double");

    std::cout << "\n";
}

// ============================================================
// Variant
// ============================================================

void test_variant_int() {
    std::cout << "=== variant int ===\n";

    using TestVariant = std::variant<int, std::string, double>;
    TestVariant v = 42;
    auto data = sp26::to_binary(v);
    auto result = sp26::from_binary<TestVariant>(data);

    check(v.index() == result.index(), "index");
    check(std::get<int>(v) == std::get<int>(result), "value");

    std::cout << "\n";
}

void test_variant_string() {
    std::cout << "=== variant string ===\n";

    using TestVariant = std::variant<int, std::string, double>;
    TestVariant v = std::string("variant_test");
    auto data = sp26::to_binary(v);
    auto result = sp26::from_binary<TestVariant>(data);

    check(v.index() == result.index(), "index");
    check(std::get<std::string>(v) == std::get<std::string>(result), "value");

    std::cout << "\n";
}

void test_variant_double() {
    std::cout << "=== variant double ===\n";

    using TestVariant = std::variant<int, std::string, double>;
    TestVariant v = 3.14159265;
    auto data = sp26::to_binary(v);
    auto result = sp26::from_binary<TestVariant>(data);

    check(v.index() == result.index(), "index");
    check(std::abs(std::get<double>(v) - std::get<double>(result)) < 0.000001, "value");

    std::cout << "\n";
}

void test_variant_bool() {
    std::cout << "=== variant with bool ===\n";

    using BoolVar = std::variant<int, bool, std::string>;
    BoolVar v = true;
    auto data = sp26::to_binary(v);
    auto result = sp26::from_binary<BoolVar>(data);

    check(result.index() == 1, "index");
    check(std::get<bool>(result) == true, "value");

    std::cout << "\n";
}

void test_variant_multiple() {
    std::cout << "=== variant multiple types roundtrip ===\n";

    using TestVariant = std::variant<int, std::string, double>;
    std::stringstream ss;
    sp26::O o(ss);
    TestVariant v1 = 42;
    TestVariant v2 = std::string("hello");
    TestVariant v3 = 3.14;
    sp26::serialize(o, v1);
    sp26::serialize(o, v2);
    sp26::serialize(o, v3);

    std::stringstream ss2(ss.str());
    sp26::I i(ss2);
    TestVariant r1, r2, r3;
    sp26::deserialize(i, r1);
    sp26::deserialize(i, r2);
    sp26::deserialize(i, r3);

    check(r1.index() == 0 && std::get<int>(r1) == 42, "roundtrip int");
    check(r2.index() == 1 && std::get<std::string>(r2) == "hello", "roundtrip string");
    check(r3.index() == 2 && std::abs(std::get<double>(r3) - 3.14) < 0.001, "roundtrip double");

    std::cout << "\n";
}

void test_variant_invalid_index() {
    std::cout << "=== variant invalid index ===\n";

    using TestVariant = std::variant<int, std::string, double>;
    std::stringstream bad_ss;
    sp26::O o(bad_ss);
    sp26::serialize(o, static_cast<sp26::Sz>(999));
    sp26::serialize(o, 0);

    std::stringstream ss2(bad_ss.str());
    sp26::I i(ss2);
    TestVariant v;
    try {
        sp26::deserialize(i, v);
        check(false, "should have thrown");
    } catch (sp26::SpDataError const&) {
        check(true, "throws SpDataError on invalid index");
    } catch (std::runtime_error const&) {
        check(true, "throws runtime_error on invalid index");
    }

    std::cout << "\n";
}

// ============================================================
// Chrono
// ============================================================

void test_chrono_seconds() {
    std::cout << "=== chrono seconds ===\n";

    auto src = std::chrono::seconds(5);
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<std::chrono::seconds>(data);

    check(src == dest, "seconds");

    std::cout << "\n";
}

void test_chrono_milliseconds() {
    std::cout << "=== chrono milliseconds ===\n";

    auto src = std::chrono::milliseconds(100);
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<std::chrono::milliseconds>(data);

    check(src == dest, "milliseconds");

    std::cout << "\n";
}

void test_chrono_microseconds() {
    std::cout << "=== chrono microseconds ===\n";

    auto src = std::chrono::microseconds(123456);
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<std::chrono::microseconds>(data);

    check(src == dest, "microseconds");

    std::cout << "\n";
}

void test_chrono_nanoseconds() {
    std::cout << "=== chrono nanoseconds ===\n";

    auto src = std::chrono::nanoseconds(999999999);
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<std::chrono::nanoseconds>(data);

    check(src == dest, "nanoseconds");

    std::cout << "\n";
}

void test_chrono_time_point() {
    std::cout << "=== chrono time_point ===\n";

    auto now = std::chrono::system_clock::now();
    auto data = sp26::to_binary(now);
    auto dest = sp26::from_binary<std::chrono::system_clock::time_point>(data);

    auto diff = std::chrono::duration_cast<std::chrono::milliseconds>(now - dest).count();
    check(std::abs(diff) < 2, "time_point roundtrip");

    std::cout << "\n";
}

void test_chrono_time_point_zero() {
    std::cout << "=== chrono time_point zero ===\n";

    std::chrono::system_clock::time_point src{};
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<std::chrono::system_clock::time_point>(data);

    check(dest == src, "zero time_point");

    std::cout << "\n";
}

void test_chrono_mixed() {
    std::cout << "=== chrono mixed types ===\n";

    std::stringstream ss;
    sp26::O o(ss);
    auto sec = std::chrono::seconds(42);
    auto ms = std::chrono::milliseconds(123);
    sp26::serialize(o, sec);
    sp26::serialize(o, ms);

    std::stringstream ss2(ss.str());
    sp26::I i(ss2);
    std::chrono::seconds sec_dest{0};
    std::chrono::milliseconds ms_dest{0};
    sp26::deserialize(i, sec_dest);
    sp26::deserialize(i, ms_dest);

    check(sec == sec_dest, "seconds");
    check(ms == ms_dest, "milliseconds");

    std::cout << "\n";
}

// ============================================================
// Pointers
// ============================================================

void test_shared_ptr_basic() {
    std::cout << "=== shared_ptr basic ===\n";

    auto sptr1 = std::make_shared<u32>(42);
    auto data = sp26::to_binary(sptr1);
    auto sptr_in = sp26::from_binary<std::shared_ptr<u32>>(data);

    check(sptr_in != nullptr, "not null");
    check(*sptr_in == 42, "value");

    std::cout << "\n";
}

void test_shared_ptr_null() {
    std::cout << "=== shared_ptr null ===\n";

    std::shared_ptr<i32> nullSptr;
    auto data = sp26::to_binary(nullSptr);
    auto resSptr = sp26::from_binary<std::shared_ptr<i32>>(data);

    check(resSptr == nullptr, "null");

    std::cout << "\n";
}

void test_shared_ptr_vector() {
    std::cout << "=== shared_ptr vector ===\n";

    auto sptrVec = std::make_shared<std::vector<i32>>(std::vector<i32>{1, 2, 3, 4, 5});
    auto data = sp26::to_binary(sptrVec);
    auto resSptrVec = sp26::from_binary<std::shared_ptr<std::vector<i32>>>(data);

    check(resSptrVec != nullptr, "not null");
    check(*sptrVec == *resSptrVec, "vector content");

    std::cout << "\n";
}

void test_shared_ptr_string() {
    std::cout << "=== shared_ptr string ===\n";

    auto sptrStr = std::make_shared<std::string>("shared string");
    auto data = sp26::to_binary(sptrStr);
    auto resSptrStr = sp26::from_binary<std::shared_ptr<std::string>>(data);

    check(resSptrStr != nullptr, "not null");
    check(*resSptrStr == "shared string", "value");

    std::cout << "\n";
}

void test_unique_ptr_basic() {
    std::cout << "=== unique_ptr basic ===\n";

    auto uptr1 = std::make_unique<u64>(999);
    auto data = sp26::to_binary(uptr1);
    auto uptr_in = sp26::from_binary<std::unique_ptr<u64>>(data);

    check(uptr_in != nullptr, "not null");
    check(*uptr_in == 999, "value");

    std::cout << "\n";
}

void test_unique_ptr_null() {
    std::cout << "=== unique_ptr null ===\n";

    std::unique_ptr<i32> nullUptr;
    auto data = sp26::to_binary(nullUptr);
    auto resUptr = sp26::from_binary<std::unique_ptr<i32>>(data);

    check(resUptr == nullptr, "null");

    std::cout << "\n";
}

void test_unique_ptr_string() {
    std::cout << "=== unique_ptr string ===\n";

    auto uptrStr = std::make_unique<std::string>("unique_ptr test");
    auto data = sp26::to_binary(uptrStr);
    auto resUptrStr = sp26::from_binary<std::unique_ptr<std::string>>(data);

    check(resUptrStr != nullptr, "not null");
    check(*uptrStr == *resUptrStr, "value");

    std::cout << "\n";
}

void test_weak_ptr_basic() {
    std::cout << "=== weak_ptr basic ===\n";

    auto sptr = std::make_shared<u32>(77);
    std::weak_ptr<u32> wptr = sptr;
    auto data_w = sp26::to_binary(wptr);
    auto data_s = sp26::to_binary(sptr);
    check(data_w == data_s, "weak_ptr serializes same as shared_ptr");

    auto sptr_in = sp26::from_binary<std::shared_ptr<u32>>(data_w);
    check(sptr_in != nullptr, "deserialized from weak_ptr data not null");
    check(*sptr_in == 77, "value");

    std::cout << "\n";
}

void test_raw_pointer() {
    std::cout << "=== raw pointer ===\n";

    u32 rawVal = 12345;
    u32* rawPtr = &rawVal;
    auto data = sp26::to_binary(rawPtr);
    auto resPtr = sp26::from_binary<u32*>(data);

    check(resPtr != nullptr, "not null");
    check(*resPtr == rawVal, "value");

    std::cout << "\n";
}

void test_null_pointer_consistency() {
    std::cout << "=== null pointer consistency ===\n";

    std::stringstream ss;
    sp26::O o(ss);
    std::shared_ptr<i32> nullSptr;
    std::unique_ptr<f64> nullUptr;
    std::weak_ptr<bool> nullWptr;

    sp26::serialize(o, nullSptr);
    sp26::serialize(o, nullUptr);
    sp26::serialize(o, nullWptr);

    std::stringstream ss2(ss.str());
    sp26::I i(ss2);
    std::shared_ptr<i32> resNullSptr = std::make_shared<i32>(1);
    std::unique_ptr<f64> resNullUptr = std::make_unique<f64>(3.14);
    std::weak_ptr<bool> resNullWptr;

    sp26::deserialize(i, resNullSptr);
    sp26::deserialize(i, resNullUptr);
    sp26::deserialize(i, resNullWptr);

    check(resNullSptr == nullptr, "null shared_ptr");
    check(resNullUptr == nullptr, "null unique_ptr");
    check(resNullWptr.expired(), "null weak_ptr");

    std::cout << "\n";
}

// ============================================================
// Enum
// ============================================================

void test_enum_basic() {
    std::cout << "=== enum basic ===\n";

    enum class Color : u8 { Red = 0, Green = 1, Blue = 2 };

    auto data = sp26::to_binary(Color::Green);
    check(data.size() == 1, "size");
    auto result = sp26::from_binary<Color>(data);
    check(result == Color::Green, "Green");

    auto data2 = sp26::to_binary(Color::Blue);
    auto result2 = sp26::from_binary<Color>(data2);
    check(result2 == Color::Blue, "Blue");

    std::cout << "\n";
}

void test_enum_big() {
    std::cout << "=== enum big ===\n";

    enum class BigEnum : u32 { A = 0, B = 0xDEADBEEF };
    auto data = sp26::to_binary(BigEnum::B);
    check(data.size() == 4, "size");
    auto result = sp26::from_binary<BigEnum>(data);
    check(result == BigEnum::B, "BigEnum::B");

    std::cout << "\n";
}

void test_enum_mixed() {
    std::cout << "=== enum mixed types ===\n";

    enum class Color : u8 { Red = 0, Green = 1, Blue = 2 };
    enum class Status : i32 { OK = 200, Error = 500 };

    std::stringstream ss;
    sp26::O o(ss);
    sp26::serialize(o, Color::Green);
    sp26::serialize(o, Status::Error);

    std::stringstream ss2(ss.str());
    sp26::I i(ss2);
    Color c{};
    Status s{};
    sp26::deserialize(i, c);
    sp26::deserialize(i, s);

    check(c == Color::Green, "Green");
    check(s == Status::Error, "Error");

    std::cout << "\n";
}

void test_enum_flags() {
    std::cout << "=== enum bitwise flags ===\n";

    enum class Flags : u8 {
        NONE = 0,
        READ = 1 << 0,
        WRITE = 1 << 1,
        EXECUTE = 1 << 2
    };

    Flags combined = static_cast<Flags>(
        static_cast<int>(Flags::READ) | static_cast<int>(Flags::WRITE));
    auto data = sp26::to_binary(combined);
    auto result = sp26::from_binary<Flags>(data);

    check(static_cast<int>(result) == static_cast<int>(combined), "value");
    check((static_cast<int>(result) & static_cast<int>(Flags::READ)) != 0, "READ set");
    check((static_cast<int>(result) & static_cast<int>(Flags::WRITE)) != 0, "WRITE set");
    check((static_cast<int>(result) & static_cast<int>(Flags::EXECUTE)) == 0, "EXECUTE not set");

    std::cout << "\n";
}

// ============================================================
// 主函数
// ============================================================

int main() {
    std::cout << "============================================\n";
    std::cout << "  stream-punk_for_cpp26 - 高级类型测试\n";
    std::cout << "============================================\n\n";

    test_optional_basic();
    test_optional_string();
    test_optional_empty();
    test_optional_large();

    test_tuple_basic();
    test_tuple_single();
    test_tuple_nested();

    test_variant_int();
    test_variant_string();
    test_variant_double();
    test_variant_bool();
    test_variant_multiple();
    test_variant_invalid_index();

    test_chrono_seconds();
    test_chrono_milliseconds();
    test_chrono_microseconds();
    test_chrono_nanoseconds();
    test_chrono_time_point();
    test_chrono_time_point_zero();
    test_chrono_mixed();

    test_shared_ptr_basic();
    test_shared_ptr_null();
    test_shared_ptr_vector();
    test_shared_ptr_string();
    test_unique_ptr_basic();
    test_unique_ptr_null();
    test_unique_ptr_string();
    test_weak_ptr_basic();
    test_raw_pointer();
    test_null_pointer_consistency();

    test_enum_basic();
    test_enum_big();
    test_enum_mixed();
    test_enum_flags();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";

    return failed > 0 ? 1 : 0;
}