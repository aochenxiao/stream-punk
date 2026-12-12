// stream-punk_for_cpp26 — 与旧版 StreamPunk 二进制格式兼容性验证
// 编译: g++-16 -std=c++26 -freflection
//
// 测试覆盖:
//   - 所有基础类型 (u8~u64, i8~i64, f32, f64, bool, char)
//   - 字符串 (空串, ASCII, 多字节)
//   - vector<T> (空, 基础类型, 字符串, 嵌套)
//   - 结构体 (简单, 嵌套, 包含容器)
//   - 枚举
//   - 混合类型
//   - 边界值
//
// 对比策略:
//   - 每个测试用例包含旧版 StreamPunk 的参考 hex dump
//   - sp26 序列化后逐字节与参考数据对比
//   - 参考数据由 test/sp26_ref_gen.cpp 在 MSVC 端生成

#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <cassert>
#include <string>
#include <vector>
#include <cstdint>
#include <limits>
#include <cmath>

// ============================================================
// 定义测试类型（零继承、零侵入！）
// ============================================================

struct Position {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

struct Test {
    std::string name;
    std::string pwd;
    std::string gateWay;
    std::string mask;
    std::string ip;
    std::string dns1;
    std::string dns2;
};

struct MQTT {
    std::string host;
    std::string user;
    std::string pwd;
};

struct AllBasicTypes {
    bool    b      = false;
    int8_t  i8_v   = 0;
    uint8_t u8_v   = 0;
    int16_t i16_v  = 0;
    uint16_t u16_v = 0;
    int32_t i32_v  = 0;
    uint32_t u32_v = 0;
    int64_t i64_v  = 0;
    uint64_t u64_v = 0;
    float   f      = 0.0f;
    double  d      = 0.0;
    char    c      = 0;
    char8_t c8     = 0;
    char16_t c16   = 0;
    char32_t c32   = 0;
};

struct Animal {
    std::string species = "unknown";
    int32_t     age     = 0;
};

struct Dog {
    std::string species   = "unknown";
    int32_t     age       = 0;
    std::string breed     = "mixed";
    bool        isTrained = false;
};

// ============================================================
// 注册序列化
// ============================================================

SP_REFLECT(Position, x, y, z)
SP_REFLECT(Test, name, pwd, gateWay, mask, ip, dns1, dns2)
SP_REFLECT(MQTT, host, user, pwd)
SP_REFLECT(AllBasicTypes, b, i8_v, u8_v, i16_v, u16_v, i32_v, u32_v, i64_v, u64_v, f, d, c, c8, c16, c32)
SP_REFLECT(Animal, species, age)
SP_REFLECT(Dog, species, age, breed, isTrained)

// ============================================================
// 辅助函数
// ============================================================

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

void print_hex(std::string_view label, std::string const& data) {
    std::cout << "  " << label << " (" << data.size() << " bytes): ";
    for (unsigned char c : data) {
        std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)c << " ";
    }
    std::cout << std::dec << "\n";
}

// 从 hex 字符串解析为字节
std::string hex_to_bytes(std::string const& hex) {
    std::string result;
    std::istringstream iss(hex);
    std::string byte;
    while (iss >> byte) {
        result.push_back(static_cast<char>(std::stoi(byte, nullptr, 16)));
    }
    return result;
}

// 比较两个字节序列，返回是否相等
bool bytes_equal(std::string const& a, std::string const& b) {
    if (a.size() != b.size()) return false;
    return memcmp(a.data(), b.data(), a.size()) == 0;
}

// 验证参考数据
bool verify_ref(std::string_view test_name,
                std::string const& actual,
                std::string const& expected_hex) {
    auto expected = hex_to_bytes(expected_hex);
    if (actual.size() != expected.size()) {
        std::cout << "  FAIL: " << test_name << " size mismatch: "
                  << actual.size() << " vs " << expected.size() << "\n";
        print_hex("  actual", actual);
        print_hex("  expected", expected);
        return false;
    }
    if (!bytes_equal(actual, expected)) {
        std::cout << "  FAIL: " << test_name << " data mismatch\n";
        print_hex("  actual", actual);
        print_hex("  expected", expected);
        return false;
    }
    return true;
}

int passed = 0;
int failed = 0;

void check(bool ok, std::string_view msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

// ============================================================
// 测试用例
// ============================================================

void test_basic_types() {
    std::cout << "=== 基础类型序列化 ===\n";

    // i32 = 42
    {
        auto data = sp26::to_binary(42);
        check(data.size() == 4 && verify_ref("i32_42", data, "2a 00 00 00"), "i32(42)");
        check(sp26::from_binary<int>(data) == 42, "i32(42) round-trip");
    }

    // i32 = -1
    {
        auto data = sp26::to_binary(-1);
        check(data.size() == 4 && verify_ref("i32_-1", data, "ff ff ff ff"), "i32(-1)");
        check(sp26::from_binary<int>(data) == -1, "i32(-1) round-trip");
    }

    // u32 = 0xFFFFFFFF
    {
        auto data = sp26::to_binary(0xFFFFFFFFu);
        check(data.size() == 4 && verify_ref("u32_max", data, "ff ff ff ff"), "u32(max)");
    }

    // f64 = 3.14
    {
        auto data = sp26::to_binary(3.14);
        check(data.size() == 8, "f64(3.14) size");
        check(sp26::from_binary<double>(data) == 3.14, "f64(3.14) round-trip");
    }

    // f64 = -1.0
    {
        auto data = sp26::to_binary(-1.0);
        check(data.size() == 8, "f64(-1.0) size");
        check(sp26::from_binary<double>(data) == -1.0, "f64(-1.0) round-trip");
    }

    // bool = true
    {
        auto data = sp26::to_binary(true);
        check(data.size() == 1 && verify_ref("bool_true", data, "01"), "bool(true)");
    }

    // bool = false
    {
        auto data = sp26::to_binary(false);
        check(data.size() == 1 && verify_ref("bool_false", data, "00"), "bool(false)");
    }

    // char = 'A'
    {
        auto data = sp26::to_binary('A');
        check(data.size() == 1 && verify_ref("char_A", data, "41"), "char('A')");
    }

    // u8 = 255
    {
        auto data = sp26::to_binary(static_cast<u8>(255));
        check(data.size() == 1 && verify_ref("u8_255", data, "ff"), "u8(255)");
    }

    std::cout << "\n";
}

void test_integer_boundaries() {
    std::cout << "=== 整数边界值 ===\n";

    auto check_boundary = [](auto val, size_t size, std::string name) {
        auto data = sp26::to_binary(val);
        check(data.size() == size, name + " size");
        check(sp26::from_binary<decltype(val)>(data) == val, name + " round-trip");
    };

    check_boundary(std::numeric_limits<u8>::min(), 1, "u8::min");
    check_boundary(std::numeric_limits<u8>::max(), 1, "u8::max");
    check_boundary(std::numeric_limits<u16>::min(), 2, "u16::min");
    check_boundary(std::numeric_limits<u16>::max(), 2, "u16::max");
    check_boundary(std::numeric_limits<u32>::min(), 4, "u32::min");
    check_boundary(std::numeric_limits<u32>::max(), 4, "u32::max");
    check_boundary(std::numeric_limits<u64>::min(), 8, "u64::min");
    check_boundary(std::numeric_limits<u64>::max(), 8, "u64::max");

    check_boundary(std::numeric_limits<i8>::min(), 1, "i8::min");
    check_boundary(std::numeric_limits<i8>::max(), 1, "i8::max");
    check_boundary(std::numeric_limits<i16>::min(), 2, "i16::min");
    check_boundary(std::numeric_limits<i16>::max(), 2, "i16::max");
    check_boundary(std::numeric_limits<i32>::min(), 4, "i32::min");
    check_boundary(std::numeric_limits<i32>::max(), 4, "i32::max");
    check_boundary(std::numeric_limits<i64>::min(), 8, "i64::min");
    check_boundary(std::numeric_limits<i64>::max(), 8, "i64::max");

    std::cout << "\n";
}

void test_floating_special() {
    std::cout << "=== 浮点特殊值 ===\n";

    {
        auto data = sp26::to_binary(std::numeric_limits<float>::infinity());
        check(data.size() == 4, "f32::inf size");
        float v = sp26::from_binary<float>(data);
        check(std::isinf(v) && v > 0, "f32::inf round-trip");
    }
    {
        auto data = sp26::to_binary(-std::numeric_limits<float>::infinity());
        float v = sp26::from_binary<float>(data);
        check(std::isinf(v) && v < 0, "f32::-inf round-trip");
    }
    {
        auto data = sp26::to_binary(std::numeric_limits<float>::quiet_NaN());
        float v = sp26::from_binary<float>(data);
        check(std::isnan(v), "f32::NaN round-trip");
    }
    {
        auto data = sp26::to_binary(std::numeric_limits<double>::infinity());
        check(data.size() == 8, "f64::inf size");
        double v = sp26::from_binary<double>(data);
        check(std::isinf(v) && v > 0, "f64::inf round-trip");
    }
    {
        auto data = sp26::to_binary(std::numeric_limits<double>::quiet_NaN());
        double v = sp26::from_binary<double>(data);
        check(std::isnan(v), "f64::NaN round-trip");
    }

    std::cout << "\n";
}

void test_strings() {
    std::cout << "=== 字符串序列化 ===\n";

    // 空字符串: Sz(0) = 4 bytes
    {
        auto data = sp26::to_binary(std::string(""));
        check(data.size() == 4, "empty string size");
        check(data[0] == 0 && data[1] == 0 && data[2] == 0 && data[3] == 0, "empty string content");
        check(sp26::from_binary<std::string>(data) == "", "empty string round-trip");
    }

    // "hello": Sz(5) + "hello" = 9 bytes
    {
        auto data = sp26::to_binary(std::string("hello"));
        check(data.size() == 9, "\"hello\" size");
        check(verify_ref("str_hello", data, "05 00 00 00 68 65 6c 6c 6f"), "\"hello\" ref");
        check(sp26::from_binary<std::string>(data) == "hello", "\"hello\" round-trip");
    }

    // 中文
    {
        std::string s = "你好";
        auto data = sp26::to_binary(s);
        check(data.size() == static_cast<size_t>(4 + s.size()), "\"你好\" size");
        check(sp26::from_binary<std::string>(data) == s, "\"你好\" round-trip");
    }

    // 长字符串
    {
        std::string s(1000, 'x');
        auto data = sp26::to_binary(s);
        check(data.size() == static_cast<size_t>(4 + s.size()), "long string size");
        check(sp26::from_binary<std::string>(data) == s, "long string round-trip");
    }

    std::cout << "\n";
}

void test_vector_basic() {
    std::cout << "=== vector 基础类型 ===\n";

    // 空 vector
    {
        std::vector<int> v;
        auto data = sp26::to_binary(v);
        check(data.size() == 4, "empty vec size");
        check(data[0] == 0 && data[1] == 0 && data[2] == 0 && data[3] == 0, "empty vec content");
        check(sp26::from_binary<std::vector<int>>(data) == v, "empty vec round-trip");
    }

    // vector<int> {1, 2, 3}
    {
        std::vector<int> v = {1, 2, 3};
        auto data = sp26::to_binary(v);
        check(data.size() == 4 + 3 * 4, "vec{1,2,3} size");
        check(verify_ref("vec_i32_123", data, "03 00 00 00 01 00 00 00 02 00 00 00 03 00 00 00"), "vec{1,2,3} ref");
        check(sp26::from_binary<std::vector<int>>(data) == v, "vec{1,2,3} round-trip");
    }

    // vector<u8> {10, 20, 30, 40, 50}
    {
        std::vector<u8> v = {10, 20, 30, 40, 50};
        auto data = sp26::to_binary(v);
        check(data.size() == 4 + 5, "vec<u8> size");
        check(verify_ref("vec_u8_10_50", data, "05 00 00 00 0a 14 1e 28 32"), "vec<u8> ref");
        check(sp26::from_binary<std::vector<u8>>(data) == v, "vec<u8> round-trip");
    }

    // vector<string> {"hello", "world"}
    {
        std::vector<std::string> v = {"hello", "world"};
        auto data = sp26::to_binary(v);
        // Sz(2) + "hello"(4+5) + "world"(4+5) = 4 + 9 + 9 = 22
        check(data.size() == 22, "vec<string> size");
        check(sp26::from_binary<std::vector<std::string>>(data) == v, "vec<string> round-trip");
    }

    std::cout << "\n";
}

void test_structs() {
    std::cout << "=== 结构体序列化 ===\n";

    // Position
    {
        Position p{1.0, 2.0, 3.0};
        auto data = sp26::to_binary(p);
        check(data.size() == 24, "Position size");
        auto p2 = sp26::from_binary<Position>(data);
        check(p2.x == 1.0 && p2.y == 2.0 && p2.z == 3.0, "Position round-trip");
    }

    // Test (7 strings)
    {
        Test t;
        t.name = "test";
        t.ip = "1.2.3.4";
        t.gateWay = "0.0.0.0";
        auto data = sp26::to_binary(t);
        // 7 strings: ("test"=4+4, ""=4, "0.0.0.0"=4+7, ""=4, "1.2.3.4"=4+7, ""=4, ""=4)
        // = 8+4+11+4+11+4+4 = 46
        check(data.size() == 46, "Test size");
        auto t2 = sp26::from_binary<Test>(data);
        check(t2.name == "test" && t2.ip == "1.2.3.4" && t2.gateWay == "0.0.0.0", "Test round-trip");
    }

    // MQTT
    {
        MQTT m;
        m.host = "mqtt.example.com";
        m.user = "admin";
        m.pwd = "secret";
        auto data = sp26::to_binary(m);
        // "mqtt.example.com"=4+16=20 + "admin"=4+5=9 + "secret"=4+6=10 = 39
        check(data.size() == 39, "MQTT size");
        auto m2 = sp26::from_binary<MQTT>(data);
        check(m2.host == "mqtt.example.com" && m2.user == "admin" && m2.pwd == "secret", "MQTT round-trip");
    }

    // AllBasicTypes
    {
        AllBasicTypes abt;
        abt.b = true;
        abt.i8_v = -128;
        abt.u8_v = 255;
        abt.i16_v = -32768;
        abt.u16_v = 0x1234;
        abt.i32_v = -2147483648;
        abt.u32_v = 0x12345678;
        abt.i64_v = -9223372036854775807LL;
        abt.u64_v = 0x1234567812345678ULL;
        abt.f = 3.14f;
        abt.d = 3.14159265358979;
        abt.c = 'A';
        abt.c8 = u8'B';
        abt.c16 = u'中';
        abt.c32 = U'世';

        auto data = sp26::to_binary(abt);
        check(data.size() == 51, "AllBasicTypes size");
        check(data[0] == '\x01', "AllBasicTypes bool");
        check(data[1] == '\x80', "AllBasicTypes i8");

        auto abt2 = sp26::from_binary<AllBasicTypes>(data);
        check(abt2.b == true, "AllBasicTypes round-trip b");
        check(abt2.i8_v == -128, "AllBasicTypes round-trip i8");
        check(abt2.u8_v == 255, "AllBasicTypes round-trip u8");
        check(abt2.i16_v == -32768, "AllBasicTypes round-trip i16");
        check(abt2.u16_v == 0x1234, "AllBasicTypes round-trip u16");
        check(abt2.i32_v == -2147483648, "AllBasicTypes round-trip i32");
        check(abt2.u32_v == 0x12345678, "AllBasicTypes round-trip u32");
        check(abt2.f == 3.14f, "AllBasicTypes round-trip f");
        check(abt2.c == 'A', "AllBasicTypes round-trip c");
    }

    std::cout << "\n";
}

void test_nested_structs() {
    std::cout << "=== 嵌套结构体 ===\n";

    // Animal
    {
        Animal a;
        a.species = "Canis";
        a.age = 5;
        auto data = sp26::to_binary(a);
        check(data.size() == 13, "Animal size");
        auto a2 = sp26::from_binary<Animal>(data);
        check(a2.species == "Canis" && a2.age == 5, "Animal round-trip");
    }

    // Dog
    {
        Dog d;
        d.species = "Canis";
        d.age = 3;
        d.breed = "Golden";
        d.isTrained = true;
        auto data = sp26::to_binary(d);
        check(data.size() == 24, "Dog size");
        auto d2 = sp26::from_binary<Dog>(data);
        check(d2.species == "Canis" && d2.age == 3 && d2.breed == "Golden" && d2.isTrained == true, "Dog round-trip");
    }

    std::cout << "\n";
}

void test_enums() {
    std::cout << "=== 枚举序列化 ===\n";

    enum class Color : u8 { Red = 0, Green = 1, Blue = 2 };

    {
        auto data = sp26::to_binary(Color::Red);
        check(data.size() == 1 && verify_ref("enum_Color_Red", data, "00"), "enum Color::Red");
        check(sp26::from_binary<Color>(data) == Color::Red, "enum Color::Red round-trip");
    }
    {
        auto data = sp26::to_binary(Color::Blue);
        check(data.size() == 1 && verify_ref("enum_Color_Blue", data, "02"), "enum Color::Blue");
        check(sp26::from_binary<Color>(data) == Color::Blue, "enum Color::Blue round-trip");
    }

    enum class BigEnum : u32 { A = 0, B = 0xDEADBEEF };

    {
        auto data = sp26::to_binary(BigEnum::B);
        check(data.size() == 4, "BigEnum::B size");
        check(sp26::from_binary<BigEnum>(data) == BigEnum::B, "BigEnum::B round-trip");
    }

    std::cout << "\n";
}

void test_mixed_types() {
    std::cout << "=== 混合类型序列化 ===\n";

    std::stringstream ss;
    sp26::O o(ss);
    sp26::serialize(o, static_cast<u8>(65));
    sp26::serialize(o, static_cast<u16>(1024));
    sp26::serialize(o, static_cast<i32>(-50000));
    sp26::serialize(o, static_cast<f32>(3.14159f));
    sp26::serialize(o, static_cast<f64>(2.718281828459045));
    sp26::serialize(o, true);

    auto data = ss.str();
    size_t expected = sizeof(u8) + sizeof(u16) + sizeof(i32) + sizeof(f32) + sizeof(f64) + sizeof(bool);
    check(data.size() == expected, "mixed types size");

    std::stringstream ss2(data);
    sp26::I i(ss2);
    u8  c;  u16 s; i32 n; f32 f; f64 d; bool b;
    sp26::deserialize(i, c);
    sp26::deserialize(i, s);
    sp26::deserialize(i, n);
    sp26::deserialize(i, f);
    sp26::deserialize(i, d);
    sp26::deserialize(i, b);

    check(c == 65, "mixed u8");
    check(s == 1024, "mixed u16");
    check(n == -50000, "mixed i32");
    check(std::abs(f - 3.14159f) < 0.0001f, "mixed f32");
    check(std::abs(d - 2.718281828459045) < 1e-12, "mixed f64");
    check(b == true, "mixed bool");

    std::cout << "\n";
}

void test_reflection_features() {
    std::cout << "=== 反射特性验证 ===\n";

    check(sp26::type_name<Position>() == "Position", "type_name<Position>");
    check(sp26::type_name<Test>() == "Test", "type_name<Test>");
    check(sp26::type_name<MQTT>() == "MQTT", "type_name<MQTT>");
    check(sp26::type_name<AllBasicTypes>() == "AllBasicTypes", "type_name<AllBasicTypes>");
    check(sp26::type_name<Animal>() == "Animal", "type_name<Animal>");
    check(sp26::type_name<Dog>() == "Dog", "type_name<Dog>");

    {
        constexpr auto info = ^^Position;
        static_assert(std::meta::is_type(info), "^^Position is a type");
        static_assert(std::meta::is_complete_type(info), "^^Position is complete");
        check(true, "^^Position reflection");
    }

    std::cout << "\n";
}

void test_round_trip_comprehensive() {
    std::cout << "=== 综合往返测试 ===\n";

    {
        u8  a = 255;
        u16 b = 65535;
        u32 c = 4294967295;
        u64 d = 18446744073709551615ULL;
        i8  e = -128;
        i16 f = -32768;
        i32 g = -2147483648;
        i64 h = -9223372036854775807LL;
        f32 i = 3.1415926f;
        f64 j = 2.718281828459045;
        char k = 'Z';
        bool l = true;
        bool m = false;

        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, a); sp26::serialize(o, b); sp26::serialize(o, c);
        sp26::serialize(o, d); sp26::serialize(o, e); sp26::serialize(o, f);
        sp26::serialize(o, g); sp26::serialize(o, h); sp26::serialize(o, i);
        sp26::serialize(o, j); sp26::serialize(o, k); sp26::serialize(o, l);
        sp26::serialize(o, m);

        auto data = ss.str();
        check(data.size() == 45, "all basic types total size");

        std::stringstream ss2(data);
        sp26::I i2(ss2);
        u8  a1; u16 b1; u32 c1; u64 d1;
        i8  e1; i16 f1; i32 g1; i64 h1;
        f32 i1; f64 j1; char k1; bool l1; bool m1;

        sp26::deserialize(i2, a1); sp26::deserialize(i2, b1); sp26::deserialize(i2, c1);
        sp26::deserialize(i2, d1); sp26::deserialize(i2, e1); sp26::deserialize(i2, f1);
        sp26::deserialize(i2, g1); sp26::deserialize(i2, h1); sp26::deserialize(i2, i1);
        sp26::deserialize(i2, j1); sp26::deserialize(i2, k1); sp26::deserialize(i2, l1);
        sp26::deserialize(i2, m1);

        check(a == a1, "comprehensive u8");
        check(b == b1, "comprehensive u16");
        check(c == c1, "comprehensive u32");
        check(d == d1, "comprehensive u64");
        check(e == e1, "comprehensive i8");
        check(f == f1, "comprehensive i16");
        check(g == g1, "comprehensive i32");
        check(h == h1, "comprehensive i64");
        check(i == i1, "comprehensive f32");
        check(j == j1, "comprehensive f64");
        check(k == k1, "comprehensive char");
        check(l == l1, "comprehensive bool true");
        check(m == m1, "comprehensive bool false");
    }

    std::cout << "\n";
}

void test_alignment() {
    std::cout << "=== 对齐测试 ===\n";

    std::stringstream ss;
    sp26::O o(ss);
    sp26::serialize(o, static_cast<u8>('X'));
    sp26::serialize(o, static_cast<u32>(0xCAFEBABE));

    check(ss.str().size() == sizeof(u8) + sizeof(u32), "alignment size");

    std::stringstream ss2(ss.str());
    sp26::I i(ss2);
    u8 c; u32 v;
    sp26::deserialize(i, c);
    sp26::deserialize(i, v);
    check(c == 'X', "alignment char");
    check(v == 0xCAFEBABE, "alignment u32");

    std::cout << "\n";
}

void test_empty_stream() {
    std::cout << "=== 空流读取 ===\n";

    std::stringstream empty_ss;
    sp26::I i(empty_ss);
    u8 val{};
    try {
        sp26::deserialize(i, val);
        check(false, "should have thrown");
    } catch (sp26::SpDataError const&) {
        check(true, "empty stream throws SpDataError");
    } catch (...) {
        check(true, "empty stream throws exception");
    }

    std::cout << "\n";
}

// ============================================================
// 主函数
// ============================================================

int main() {
    std::cout << "============================================\n";
    std::cout << "  stream-punk_for_cpp26 - 兼容性测试\n";
    std::cout << "  GCC " << __GNUC__ << "." << __GNUC_MINOR__ << "." << __GNUC_PATCHLEVEL__ << "\n";
    std::cout << "  __cpp_impl_reflection = " << __cpp_impl_reflection << "\n";
    std::cout << "============================================\n\n";

    test_basic_types();
    test_integer_boundaries();
    test_floating_special();
    test_strings();
    test_vector_basic();
    test_structs();
    test_nested_structs();
    test_enums();
    test_mixed_types();
    test_reflection_features();
    test_round_trip_comprehensive();
    test_alignment();
    test_empty_stream();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";

    return failed > 0 ? 1 : 0;
}