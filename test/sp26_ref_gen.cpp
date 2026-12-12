// 参考数据生成器 — 在 MSVC 端编译运行，输出旧版 StreamPunk 的二进制 hex dump
// 编译: MSVC + stream-punk 项目
// 运行: sp26_ref_gen.exe > ref_data.txt
// 用途: 生成的 hex dump 供 sp26 测试对比，验证二进制格式兼容

#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <cstdint>

// 引入 StreamPunk 测试所需类型
#include "stream-punk/StreamPunk.hpp"
#include "00-demo-types/Data.hpp"
#include "test_data_types.hpp"
using namespace sp;

// ============================== 辅助函数 ==============================

void print_hex_section(std::string const& tag, std::string const& data) {
    std::cout << "[" << tag << "]\n";
    std::cout << "SIZE=" << data.size() << "\n";
    std::cout << "HEX=";
    for (unsigned char c : data) {
        std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)c << " ";
    }
    std::cout << std::dec << "\n\n";
}

template<typename T>
std::string serialize_one(T const& v) {
    std::stringstream ss;
    O o(ss);
    o << v;
    return ss.str();
}

// ============================== 测试用例 ==============================

int main() {
    INIT_StreamPunk();

    // ---- 基础类型 ----
    print_hex_section("i32_42",           serialize_one(42));
    print_hex_section("i32_neg1",         serialize_one(-1));
    print_hex_section("u32_max",          serialize_one(0xFFFFFFFFu));
    print_hex_section("f64_314",          serialize_one(3.14));
    print_hex_section("f64_neg1",         serialize_one(-1.0));
    print_hex_section("bool_true",        serialize_one(true));
    print_hex_section("bool_false",       serialize_one(false));
    print_hex_section("char_A",           serialize_one('A'));
    print_hex_section("u8_255",           serialize_one(static_cast<u8>(255)));
    print_hex_section("i64_min",          serialize_one(std::numeric_limits<i64>::min()));
    print_hex_section("i64_max",          serialize_one(std::numeric_limits<i64>::max()));

    // ---- 字符串 ----
    print_hex_section("str_empty",        serialize_one(std::string("")));
    print_hex_section("str_hello",        serialize_one(std::string("hello")));
    print_hex_section("str_unicode",      serialize_one(std::string("你好")));

    // ---- vector ----
    print_hex_section("vec_i32_empty",    serialize_one(std::vector<i32>{}));
    print_hex_section("vec_i32_123",      serialize_one(std::vector<i32>{1, 2, 3}));
    print_hex_section("vec_u8_10_50",     serialize_one(std::vector<u8>{10, 20, 30, 40, 50}));
    print_hex_section("vec_str_hello",    serialize_one(std::vector<std::string>{"hello", "world"}));

    // ---- 结构体 ----
    {
        Test t;
        t.name = "test";
        t.ip = "1.2.3.4";
        t.gateWay = "0.0.0.0";
        print_hex_section("struct_test",  serialize_one(t));
    }

    {
        MQTT m;
        m.host = "mqtt.example.com";
        m.user = "admin";
        m.pwd = "secret";
        print_hex_section("struct_mqtt",  serialize_one(m));
    }

    {
        Position pos;
        pos.x = 1.0;
        pos.y = 2.0;
        pos.z = 3.0;
        print_hex_section("struct_position", serialize_one(pos));
    }

    {
        AllBasicTypes abt = makeAllBasicTypesFilled();
        print_hex_section("struct_all_basic", serialize_one(abt));
    }

    // ---- 枚举 ----
    {
        enum class Color : u8 { Red = 0, Green = 1, Blue = 2 };
        print_hex_section("enum_Color_Red",  serialize_one(Color::Red));
        print_hex_section("enum_Color_Blue", serialize_one(Color::Blue));
    }

    // ---- 嵌套结构体 ----
    {
        Animal a;
        a.species = "Canis";
        a.age = 5;
        print_hex_section("struct_animal", serialize_one(a));
    }

    {
        Dog d;
        d.species = "Canis";
        d.age = 3;
        d.breed = "Golden";
        d.isTrained = true;
        print_hex_section("struct_dog", serialize_one(d));
    }

    // ---- 容器边界 ----
    {
        std::vector<f32> emptyVec;
        print_hex_section("vec_f32_empty", serialize_one(emptyVec));
    }

    {
        std::vector<i32> v = {100, 200, 300};
        print_hex_section("vec_i32_100_300", serialize_one(v));
    }

    // ---- 混合类型 ----
    {
        std::stringstream ss;
        O o(ss);
        o << static_cast<u8>(65)
          << static_cast<u16>(1024)
          << static_cast<i32>(-50000)
          << static_cast<f32>(3.14159f)
          << static_cast<f64>(2.718281828459045)
          << true;
        print_hex_section("mixed_types", ss.str());
    }

    std::cout << "=== REFERENCE DATA GENERATION COMPLETE ===" << std::endl;
    return 0;
}