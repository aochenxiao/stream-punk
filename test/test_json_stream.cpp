#include "test_common.hpp"
#include "stream-punk/StreamPunkJson.hpp"
#include <iostream>
#include <sstream>
#include <climits>
#include <cmath>
#include <filesystem>
#include <chrono>
#include <bitset>
#include <optional>
#include <variant>
#include <tuple>
#include <atomic>
#include <deque>
#include <list>
#include <forward_list>
#include <set>
#include <unordered_set>
#include <map>
#include <unordered_map>
#include <array>

// ===================== 辅助函数 =====================

// 将值序列化为流式 JSON 字符串
template<typename T>
std::string toJsonStreamStr(T const& v) {
    std::stringstream ss;
    spToJsonStream(v, ss);
    return ss.str();
}

// 从流式 JSON 字符串反序列化
template<typename T>
T fromJsonStreamStr(std::string_view sv) {
    JsonStreamReader r{sv};
    T v{};
    spFromJsonStream(r, v);
    return v;
}

// ===================== 基本类型测试 =====================

TEST_SUITE("JSON流式 基本类型") {

    TEST_CASE("流式写入 bool") {
        CHECK(toJsonStreamStr(true) == "true");
        CHECK(toJsonStreamStr(false) == "false");
    }

    TEST_CASE("流式写入 整数") {
        CHECK(toJsonStreamStr(i32(0)) == "0");
        CHECK(toJsonStreamStr(i32(42)) == "42");
        CHECK(toJsonStreamStr(i32(-100)) == "-100");
        CHECK(toJsonStreamStr(i64(9223372036854775807LL)) == "9223372036854775807");
        CHECK(toJsonStreamStr(u32(4294967295U)) == "4294967295");
        CHECK(toJsonStreamStr(u64(18446744073709551615ULL)) == "18446744073709551615");
    }

    TEST_CASE("流式写入 浮点数") {
        std::string s = toJsonStreamStr(3.14);
        CHECK(s.find("3.14") != std::string::npos);
        s = toJsonStreamStr(0.0);
        CHECK(s.find("0") != std::string::npos);
    }

    TEST_CASE("流式写入 NaN 和 Inf") {
        CHECK(toJsonStreamStr(std::numeric_limits<f64>::quiet_NaN()) == "null");
        CHECK(toJsonStreamStr(std::numeric_limits<f64>::infinity()) == "1e999");
        CHECK(toJsonStreamStr(-std::numeric_limits<f64>::infinity()) == "-1e999");
    }

    TEST_CASE("流式写入 string") {
        CHECK(toJsonStreamStr(std::string("hello")) == "\"hello\"");
        CHECK(toJsonStreamStr(std::string("")) == "\"\"");
    }

    TEST_CASE("流式写入 string 转义") {
        std::string s = toJsonStreamStr(std::string("line1\nline2\t\"quoted\""));
        CHECK(s.find("\\n") != std::string::npos);
        CHECK(s.find("\\t") != std::string::npos);
        CHECK(s.find("\\\"") != std::string::npos);
    }

    TEST_CASE("流式写入 ch") {
        CHECK(toJsonStreamStr('A') == "\"A\"");
        CHECK(toJsonStreamStr('\0') == "\"\\u0000\"");
    }

    TEST_CASE("流式写入 ch8") {
        CHECK(toJsonStreamStr(ch8('B')) == "\"B\"");
    }

    TEST_CASE("流式写入 ch16") {
        CHECK(toJsonStreamStr(ch16(65)) == "65");
    }

    TEST_CASE("流式写入 ch32") {
        CHECK(toJsonStreamStr(ch32(66)) == "66");
    }

    TEST_CASE("流式写入 enum") {
        enum class Color { Red = 0, Green = 1, Blue = 2 };
        CHECK(toJsonStreamStr(Color::Green) == "1");
    }

    // -- 读取 --
    TEST_CASE("流式读取 bool") {
        CHECK(fromJsonStreamStr<bool>("true") == true);
        CHECK(fromJsonStreamStr<bool>("false") == false);
    }

    TEST_CASE("流式读取 整数") {
        CHECK(fromJsonStreamStr<i32>("42") == 42);
        CHECK(fromJsonStreamStr<i32>("-100") == -100);
        CHECK(fromJsonStreamStr<i64>("9223372036854775807") == 9223372036854775807LL);
        CHECK(fromJsonStreamStr<u32>("4294967295") == 4294967295U);
    }

    TEST_CASE("流式读取 浮点数") {
        f64 v = fromJsonStreamStr<f64>("3.14");
        CHECK(v == doctest::Approx(3.14));
        v = fromJsonStreamStr<f64>("-2.5e2");
        CHECK(v == doctest::Approx(-250.0));
    }

    TEST_CASE("流式读取 string") {
        CHECK(fromJsonStreamStr<std::string>("\"hello\"") == "hello");
        CHECK(fromJsonStreamStr<std::string>("\"\"") == "");
    }

    TEST_CASE("流式读取 string 转义") {
        CHECK(fromJsonStreamStr<std::string>("\"hello\\nworld\"") == "hello\nworld");
        CHECK(fromJsonStreamStr<std::string>("\"tab\\there\"") == "tab\there");
    }

    TEST_CASE("流式读取 ch") {
        CHECK(fromJsonStreamStr<ch>("\"X\"") == 'X');
    }

    TEST_CASE("流式读取 enum") {
        enum class Color { Red = 0, Green = 1, Blue = 2 };
        CHECK(fromJsonStreamStr<Color>("1") == Color::Green);
    }

    // -- 往返 --
    TEST_CASE("流式 bool 往返") {
        for (bool v : {true, false}) {
            std::string s = toJsonStreamStr(v);
            bool result = fromJsonStreamStr<bool>(s);
            CHECK(result == v);
        }
    }

    TEST_CASE("流式 i32 往返") {
        for (i32 v : {0, 1, -1, 42, -100, 2147483647, -2147483647 - 1}) {
            std::string s = toJsonStreamStr(v);
            i32 result = fromJsonStreamStr<i32>(s);
            CHECK(result == v);
        }
    }

    TEST_CASE("流式 f64 往返") {
        for (f64 v : {0.0, 1.0, -1.0, 3.1415926535, -2.71828, 1e10, -1e-10}) {
            std::string s = toJsonStreamStr(v);
            f64 result = fromJsonStreamStr<f64>(s);
            CHECK(result == doctest::Approx(v));
        }
    }

    TEST_CASE("流式 string 往返") {
        for (std::string v : {"", "hello", "a", "hello world", "123"}) {
            std::string s = toJsonStreamStr(v);
            std::string result = fromJsonStreamStr<std::string>(s);
            CHECK(result == v);
        }
    }
}

// ===================== 容器类型测试 =====================

TEST_SUITE("JSON流式 容器类型") {

    TEST_CASE("流式 vector<int>") {
        std::vector<int> src = {1, 2, 3, 4, 5};
        std::string s = toJsonStreamStr(src);
        CHECK(s == "[1,2,3,4,5]");

        std::vector<int> dst = fromJsonStreamStr<std::vector<int>>(s);
        CHECK(dst.size() == 5);
        CHECK(dst[0] == 1);
        CHECK(dst[4] == 5);
    }

    TEST_CASE("流式 vector<string>") {
        std::vector<std::string> src = {"a", "bb", "ccc"};
        std::string s = toJsonStreamStr(src);
        CHECK(s == "[\"a\",\"bb\",\"ccc\"]");

        auto dst = fromJsonStreamStr<std::vector<std::string>>(s);
        CHECK(dst.size() == 3);
        CHECK(dst[0] == "a");
        CHECK(dst[2] == "ccc");
    }

    TEST_CASE("流式 vector 空") {
        std::vector<int> src;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "[]");

        auto dst = fromJsonStreamStr<std::vector<int>>(s);
        CHECK(dst.empty());
    }

    TEST_CASE("流式 vector 嵌套") {
        std::vector<std::vector<int>> src = {{1, 2}, {3, 4, 5}, {}};
        std::string s = toJsonStreamStr(src);
        CHECK(s == "[[1,2],[3,4,5],[]]");

        auto dst = fromJsonStreamStr<std::vector<std::vector<int>>>(s);
        CHECK(dst.size() == 3);
        CHECK(dst[0].size() == 2);
        CHECK(dst[0][0] == 1);
        CHECK(dst[1].size() == 3);
        CHECK(dst[2].empty());
    }

    TEST_CASE("流式 array") {
        std::array<int, 3> src = {10, 20, 30};
        std::string s = toJsonStreamStr(src);
        CHECK(s == "[10,20,30]");

        std::array<int, 3> dst = {};
        dst = fromJsonStreamStr<std::array<int, 3>>(s);
        CHECK(dst[0] == 10);
        CHECK(dst[1] == 20);
        CHECK(dst[2] == 30);
    }

    TEST_CASE("流式 deque") {
        std::deque<f64> src = {1.1, 2.2, 3.3};
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::deque<f64>>(s);
        CHECK(dst.size() == 3);
        CHECK(dst[0] == doctest::Approx(1.1));
        CHECK(dst[2] == doctest::Approx(3.3));
    }

    TEST_CASE("流式 list") {
        std::list<int> src = {10, 20, 30};
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::list<int>>(s);
        CHECK(dst.size() == 3);
        auto it = dst.begin();
        CHECK(*it++ == 10);
        CHECK(*it++ == 20);
        CHECK(*it++ == 30);
    }

    TEST_CASE("流式 set") {
        std::set<int> src = {3, 1, 2};
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::set<int>>(s);
        CHECK(dst.size() == 3);
        CHECK(dst.count(1) == 1);
        CHECK(dst.count(2) == 1);
        CHECK(dst.count(3) == 1);
    }

    TEST_CASE("流式 unordered_set") {
        std::unordered_set<std::string> src = {"x", "y"};
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::unordered_set<std::string>>(s);
        CHECK(dst.size() == 2);
        CHECK(dst.count("x") == 1);
        CHECK(dst.count("y") == 1);
    }

    TEST_CASE("流式 forward_list") {
        std::forward_list<int> src = {1, 2, 3};
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::forward_list<int>>(s);
        auto it = dst.begin();
        CHECK(*it++ == 1);
        CHECK(*it++ == 2);
        CHECK(*it++ == 3);
        CHECK(it == dst.end());
    }

    TEST_CASE("流式 map<string, int>") {
        std::map<std::string, int> src = {{"a", 1}, {"b", 2}};
        std::string s = toJsonStreamStr(src);
        // 检查 JSON 对象格式
        CHECK(s.find("\"a\":1") != std::string::npos);
        CHECK(s.find("\"b\":2") != std::string::npos);

        auto dst = fromJsonStreamStr<std::map<std::string, int>>(s);
        CHECK(dst.size() == 2);
        CHECK(dst["a"] == 1);
        CHECK(dst["b"] == 2);
    }

    TEST_CASE("流式 map<int, string> (非string key)") {
        std::map<int, std::string> src = {{1, "one"}, {2, "two"}};
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::map<int, std::string>>(s);
        CHECK(dst.size() == 2);
        CHECK(dst[1] == "one");
        CHECK(dst[2] == "two");
    }

    TEST_CASE("流式 unordered_map<string, f64>") {
        std::unordered_map<std::string, f64> src = {{"pi", 3.14}, {"e", 2.71}};
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::unordered_map<std::string, f64>>(s);
        CHECK(dst.size() == 2);
    }

    TEST_CASE("流式 map 空") {
        std::map<std::string, int> src;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "{}");

        auto dst = fromJsonStreamStr<std::map<std::string, int>>(s);
        CHECK(dst.empty());
    }
}

// ===================== 特殊类型测试 =====================

TEST_SUITE("JSON流式 特殊类型") {

    TEST_CASE("流式 optional 有值") {
        std::optional<int> src = 42;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "42");

        auto dst = fromJsonStreamStr<std::optional<int>>(s);
        CHECK(dst.has_value());
        CHECK(dst.value() == 42);
    }

    TEST_CASE("流式 optional 空值") {
        std::optional<int> src;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "null");

        auto dst = fromJsonStreamStr<std::optional<int>>(s);
        CHECK(!dst.has_value());
    }

    TEST_CASE("流式 optional<string>") {
        std::optional<std::string> src = "hello";
        std::string s = toJsonStreamStr(src);
        CHECK(s == "\"hello\"");

        auto dst = fromJsonStreamStr<std::optional<std::string>>(s);
        CHECK(dst.has_value());
        CHECK(dst.value() == "hello");
    }

    TEST_CASE("流式 filesystem::path") {
        std::filesystem::path src = "/usr/local/bin";
        std::string s = toJsonStreamStr(src);
        CHECK(s == "\"/usr/local/bin\"");

        auto dst = fromJsonStreamStr<std::filesystem::path>(s);
        CHECK(dst.string() == "/usr/local/bin");
    }

    TEST_CASE("流式 chrono::time_point") {
        using namespace std::chrono;
        auto now = system_clock::now();
        std::string s = toJsonStreamStr(now);
        auto dst = fromJsonStreamStr<system_clock::time_point>(s);
        auto diff = duration_cast<milliseconds>(now - dst).count();
        CHECK(std::abs(diff) < 2);
    }

    TEST_CASE("流式 chrono::duration") {
        using namespace std::chrono;
        milliseconds src(1500);
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<milliseconds>(s);
        CHECK(dst.count() == doctest::Approx(1500).epsilon(0.01));
    }

    TEST_CASE("流式 bitset") {
        std::bitset<8> src("10101010");
        std::string s = toJsonStreamStr(src);
        CHECK(s == "\"10101010\"");

        auto dst = fromJsonStreamStr<std::bitset<8>>(s);
        CHECK(dst.to_string() == "10101010");
    }

    TEST_CASE("流式 tuple") {
        std::tuple<int, std::string, f64> src = {42, "hello", 3.14};
        std::string s = toJsonStreamStr(src);
        CHECK(s.find("42") != std::string::npos);
        CHECK(s.find("\"hello\"") != std::string::npos);

        auto dst = fromJsonStreamStr<std::tuple<int, std::string, f64>>(s);
        CHECK(std::get<0>(dst) == 42);
        CHECK(std::get<1>(dst) == "hello");
        CHECK(std::get<2>(dst) == doctest::Approx(3.14));
    }

    TEST_CASE("流式 tuple 空") {
        std::tuple<> src;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "[]");
    }

    TEST_CASE("流式 variant") {
        std::variant<int, std::string> src = std::string("hello");
        std::string s = toJsonStreamStr(src);
        CHECK(s.find("\"index\":1") != std::string::npos);
        CHECK(s.find("\"value\":\"hello\"") != std::string::npos);

        auto dst = fromJsonStreamStr<std::variant<int, std::string>>(s);
        CHECK(std::holds_alternative<std::string>(dst));
        CHECK(std::get<std::string>(dst) == "hello");
    }

    TEST_CASE("流式 variant int") {
        std::variant<int, std::string, f64> src = 42;
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::variant<int, std::string, f64>>(s);
        CHECK(std::holds_alternative<int>(dst));
        CHECK(std::get<int>(dst) == 42);
    }

    TEST_CASE("流式 atomic") {
        std::atomic<int> src(100);
        std::string s = toJsonStreamStr(src);
        CHECK(s == "100");

        std::atomic<int> dst(0);
        JsonStreamReader r{s};
        spFromJsonStream(r, dst);
        CHECK(dst.load() == 100);
    }

    TEST_CASE("流式 原始指针 有值") {
        int* src = new int(42);
        std::string s = toJsonStreamStr(src);
        CHECK(s == "42");

        int* dst = nullptr;
        JsonStreamReader r{s};
        spFromJsonStream(r, dst);
        CHECK(dst != nullptr);
        CHECK(*dst == 42);
        delete dst;
        delete src;
    }

    TEST_CASE("流式 原始指针 空") {
        int* src = nullptr;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "null");

        int* dst = new int(42); // 有效的堆指针
        JsonStreamReader r{s};
        spFromJsonStream(r, dst);
        CHECK(dst == nullptr);
    }

    TEST_CASE("流式 Sptr") {
        auto src = std::make_shared<int>(99);
        std::string s = toJsonStreamStr(src);
        CHECK(s == "99");

        Sptr<int> dst;
        JsonStreamReader r{s};
        spFromJsonStream(r, dst);
        CHECK(dst != nullptr);
        CHECK(*dst == 99);
    }

    TEST_CASE("流式 Sptr 空") {
        Sptr<int> src;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "null");

        Sptr<int> dst = std::make_shared<int>(1);
        JsonStreamReader r{s};
        spFromJsonStream(r, dst);
        CHECK(dst == nullptr);
    }

    TEST_CASE("流式 Uptr") {
        auto src = std::make_unique<int>(77);
        std::string s = toJsonStreamStr(src);
        CHECK(s == "77");

        Uptr<int> dst;
        JsonStreamReader r{s};
        spFromJsonStream(r, dst);
        CHECK(dst != nullptr);
        CHECK(*dst == 77);
    }

    TEST_CASE("流式 Uptr 空") {
        Uptr<int> src;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "null");

        Uptr<int> dst = std::make_unique<int>(1);
        JsonStreamReader r{s};
        spFromJsonStream(r, dst);
        CHECK(dst == nullptr);
    }

    TEST_CASE("流式 Wptr") {
        auto shared = std::make_shared<int>(55);
        Wptr<int> src = shared;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "55");
    }

    TEST_CASE("流式 Wptr 空") {
        Wptr<int> src;
        std::string s = toJsonStreamStr(src);
        CHECK(s == "null");
    }
}

// ===================== 自定义类型测试 =====================

TEST_SUITE("JSON流式 自定义类型") {

    TEST_CASE("流式 AllBasicTypes 序列化") {
        AllBasicTypes src;
        src.b = true;
        src.i32_v = 42;
        src.f = 3.14f;
        src.c = 'X';

        std::string s = toJsonStreamStr(src);
        std::cout << "AllBasicTypes Streaming JSON: " << s << std::endl;

        CHECK(s.find("\"b\":true") != std::string::npos);
        CHECK(s.find("\"i32_v\":42") != std::string::npos);
        CHECK(s.find("\"c\":\"X\"") != std::string::npos);
    }

    TEST_CASE("流式 AllBasicTypes 往返") {
        AllBasicTypes src;
        src.b = true;
        src.i8_v = -8;
        src.u8_v = 255;
        src.i16_v = -1600;
        src.u16_v = 65535;
        src.i32_v = -42000;
        src.u32_v = 4200000;
        src.i64_v = -9999999999LL;
        src.u64_v = 9999999999ULL;
        src.f = 3.14159f;
        src.d = 2.718281828;
        src.c = 'Z';
        src.c8 = 'A';
        src.c16 = 100;
        src.c32 = 200;

        std::string s = toJsonStreamStr(src);
        std::cout << "AllBasicTypes Roundtrip JSON: " << s << std::endl;

        JsonStreamReader r{s};
        AllBasicTypes dst;
        spFromJsonStream(r, dst);

        CHECK(dst.b == src.b);
        CHECK(dst.i8_v == src.i8_v);
        CHECK(dst.u8_v == src.u8_v);
        CHECK(dst.i16_v == src.i16_v);
        CHECK(dst.u16_v == src.u16_v);
        CHECK(dst.i32_v == src.i32_v);
        CHECK(dst.u32_v == src.u32_v);
        CHECK(dst.i64_v == src.i64_v);
        CHECK(dst.u64_v == src.u64_v);
        CHECK(dst.f == doctest::Approx(src.f));
        CHECK(dst.d == doctest::Approx(src.d));
        CHECK(dst.c == src.c);
        CHECK(dst.c8 == src.c8);
        CHECK(dst.c16 == src.c16);
        CHECK(dst.c32 == src.c32);
    }

    TEST_CASE("流式 AllBasicTypes 默认值") {
        AllBasicTypes src;
        std::string s = toJsonStreamStr(src);
        std::cout << "AllBasicTypes Default JSON: " << s << std::endl;

        CHECK(s.find("\"b\":false") != std::string::npos);
        CHECK(s.find("\"i8_v\":0") != std::string::npos);
        // 浮点数检查包含 0
        CHECK(s.find("\"f\":0") != std::string::npos);
    }

    TEST_CASE("流式 Device 序列化") {
        Device src;
        src.deviceId = "dev-001";
        src.manufacturer = "ACME Corp";

        std::string s = toJsonStreamStr(src);
        std::cout << "Device Streaming JSON: " << s << std::endl;

        CHECK(s.find("\"deviceId\":\"dev-001\"") != std::string::npos);
        CHECK(s.find("\"manufacturer\":\"ACME Corp\"") != std::string::npos);
    }

    TEST_CASE("流式 Device 往返") {
        Device src;
        src.deviceId = "sensor-42";
        src.manufacturer = "TestInc";

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        Device dst;
        spFromJsonStream(r, dst);

        CHECK(dst.deviceId == "sensor-42");
        CHECK(dst.manufacturer == "TestInc");
    }

    TEST_CASE("流式 Device 空对象") {
        Device src;
        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        Device dst;
        spFromJsonStream(r, dst);

        CHECK(dst.deviceId == src.deviceId);
        CHECK(dst.manufacturer == src.manufacturer);
    }

    TEST_CASE("流式 TemplateContainer 序列化") {
        TemplateContainer src;
        src.s = "hello";
        src.vec = {1, 2, 3};
        src.intStringMap[1] = "one";
        src.intStringMap[2] = "two";

        std::string s = toJsonStreamStr(src);
        std::cout << "TemplateContainer Streaming JSON: " << s << std::endl;

        CHECK(s.find("\"s\":\"hello\"") != std::string::npos);
        CHECK(s.find("\"vec\":[1,2,3]") != std::string::npos);
    }

    TEST_CASE("流式 TemplateContainer 往返") {
        TemplateContainer src;
        src.s = "world";
        src.vec = {10, 20, 30};
        src.intStringMap[1] = "one";

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        TemplateContainer dst;
        spFromJsonStream(r, dst);

        CHECK(dst.s == "world");
        CHECK(dst.vec.size() == 3);
        CHECK(dst.vec[0] == 10);
        CHECK(dst.vec[2] == 30);
        CHECK(dst.intStringMap.size() == 1);
        CHECK(dst.intStringMap[1] == "one");
    }

    TEST_CASE("流式 Child 继承序列化") {
        Child src;
        src.b = true;
        src.i32_v = 100;
        src.child_field = 200;

        std::string s = toJsonStreamStr(src);
        std::cout << "Child Streaming JSON: " << s << std::endl;

        CHECK(s.find("\"b\":true") != std::string::npos);
        CHECK(s.find("\"i32_v\":100") != std::string::npos);
        CHECK(s.find("\"child_field\":200") != std::string::npos);
    }

    TEST_CASE("流式 Child 继承往返") {
        Child src;
        src.b = true;
        src.i32_v = 42;
        src.child_field = 999;

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        Child dst;
        spFromJsonStream(r, dst);

        CHECK(dst.b == true);
        CHECK(dst.i32_v == 42);
        CHECK(dst.child_field == 999);
    }

    TEST_CASE("流式 自定义类型通过 Base 引用") {
        AllBasicTypes src;
        src.b = true;
        src.i32_v = 77;

        std::string s = toJsonStreamStr(static_cast<Base const&>(src));
        CHECK(s.find("\"b\":true") != std::string::npos);
        CHECK(s.find("\"i32_v\":77") != std::string::npos);
    }
}

// ===================== 异常与边界测试 =====================

TEST_SUITE("JSON流式 异常与边界") {

    TEST_CASE("流式读取 非法输入应抛出异常") {
        CHECK_THROWS(fromJsonStreamStr<int>("invalid"));
        CHECK_THROWS_AS(fromJsonStreamStr<bool>("not_bool"), std::runtime_error);
    }

    TEST_CASE("流式读取 未结束的字符串") {
        CHECK_THROWS_AS(fromJsonStreamStr<std::string>("\"unterminated"), std::runtime_error);
    }

    TEST_CASE("流式读取 未结束的数组") {
        CHECK_THROWS_AS(fromJsonStreamStr<std::vector<int>>("[1,2"), std::runtime_error);
    }

    TEST_CASE("流式读取 未结束的对象") {
        using MapStrInt = std::map<std::string, int>;
        CHECK_THROWS_AS(fromJsonStreamStr<MapStrInt>("{\"a\":1"), std::runtime_error);
    }

    TEST_CASE("流式读取 未知 key 应被跳过") {
        // 构造一个有多余 key 的 JSON，验证反序列化时跳过未知 key
        AllBasicTypes dst;
        dst.b = false;
        dst.i32_v = 0;

        std::string json = R"({"b":true,"unknown_field":"should_be_skipped","i32_v":42})";
        JsonStreamReader r{json};
        spFromJsonStream(r, dst);

        CHECK(dst.b == true);
        CHECK(dst.i32_v == 42);
    }

    TEST_CASE("流式读取 对象中 key 乱序") {
        AllBasicTypes dst;
        std::string json = R"({"i32_v":99,"b":true,"c":"Y"})";
        JsonStreamReader r{json};
        spFromJsonStream(r, dst);

        CHECK(dst.i32_v == 99);
        CHECK(dst.b == true);
        CHECK(dst.c == 'Y');
    }

    TEST_CASE("流式读取 空对象") {
        // Base 默认输出 {}，读取空对象应该不改变任何值
        AllBasicTypes dst;
        dst.b = true;
        dst.i32_v = 42;

        // 直接用 Base 的 fromJsonStream 读取空对象
        JsonStreamReader r{"{}"};
        spFromJsonStream(r, static_cast<Base&>(dst));

        // 值应该保持不变
        CHECK(dst.b == true);
        CHECK(dst.i32_v == 42);
    }

    TEST_CASE("流式 i8 范围") {
        for (i8 v : {std::numeric_limits<i8>::min(), std::numeric_limits<i8>::max(), i8(0), i8(127)}) {
            std::string s = toJsonStreamStr(v);
            i8 result = fromJsonStreamStr<i8>(s);
            CHECK(result == v);
        }
    }

    TEST_CASE("流式 u8 范围") {
        for (u8 v : {std::numeric_limits<u8>::min(), std::numeric_limits<u8>::max(), u8(0), u8(255)}) {
            std::string s = toJsonStreamStr(v);
            u8 result = fromJsonStreamStr<u8>(s);
            CHECK(result == v);
        }
    }

    TEST_CASE("流式 i64 极值") {
        i64 v = std::numeric_limits<i64>::min();
        std::string s = toJsonStreamStr(v);
        i64 result = fromJsonStreamStr<i64>(s);
        CHECK(result == v);

        v = std::numeric_limits<i64>::max();
        s = toJsonStreamStr(v);
        result = fromJsonStreamStr<i64>(s);
        CHECK(result == v);
    }

    TEST_CASE("流式 u64 极大值") {
        u64 v = std::numeric_limits<u64>::max();
        std::string s = toJsonStreamStr(v);
        u64 result = fromJsonStreamStr<u64>(s);
        CHECK(result == v);
    }

    TEST_CASE("流式 string 特殊字符") {
        std::string src = "a\"b\\c/d\b\f\n\r\te";
        std::string s = toJsonStreamStr(src);
        std::string result = fromJsonStreamStr<std::string>(s);
        CHECK(result == src);
    }

    TEST_CASE("流式 map 非 string key 的往返") {
        std::map<int, std::string> src = {{1, "a"}, {2, "b"}, {3, "c"}};
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::map<int, std::string>>(s);
        CHECK(dst.size() == 3);
        CHECK(dst[1] == "a");
        CHECK(dst[2] == "b");
        CHECK(dst[3] == "c");
    }

    TEST_CASE("流式 vector<vector<vector<int>>> 嵌套") {
        std::vector<std::vector<std::vector<int>>> src = {
            {{1, 2}, {3}},
            {{4, 5, 6}},
            {}
        };
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::vector<std::vector<std::vector<int>>>>(s);
        CHECK(dst.size() == 3);
        CHECK(dst[0].size() == 2);
        CHECK(dst[0][0].size() == 2);
        CHECK(dst[0][0][0] == 1);
        CHECK(dst[2].empty());
    }

    TEST_CASE("流式 optional<vector<int>>") {
        std::optional<std::vector<int>> src = std::vector<int>{1, 2, 3};
        std::string s = toJsonStreamStr(src);
        auto dst = fromJsonStreamStr<std::optional<std::vector<int>>>(s);
        CHECK(dst.has_value());
        CHECK(dst.value().size() == 3);
        CHECK(dst.value()[0] == 1);
    }

    TEST_CASE("流式 跳过嵌套对象中的未知值") {
        // 构造包含嵌套对象的 JSON
        std::string json = R"({"b":true,"nested":{"x":1,"y":2},"i32_v":42})";
        JsonStreamReader r{json};
        AllBasicTypes dst;
        spFromJsonStream(r, dst);

        CHECK(dst.b == true);
        CHECK(dst.i32_v == 42);
    }

    TEST_CASE("流式 跳过嵌套数组中的未知值") {
        std::string json = R"({"b":true,"arr":[1,2,3],"i32_v":42})";
        JsonStreamReader r{json};
        AllBasicTypes dst;
        spFromJsonStream(r, dst);

        CHECK(dst.b == true);
        CHECK(dst.i32_v == 42);
    }
}

// ===================== DOM vs 流式 一致性测试 =====================

TEST_SUITE("JSON流式 DOM一致性") {

    TEST_CASE("DOM 与流式输出一致 - bool") {
        for (bool v : {true, false}) {
            JsonVal j;
            spToJson(v, j);
            std::string dom = j.dump();
            std::string stream = toJsonStreamStr(v);
            CHECK(dom == stream);
        }
    }

    TEST_CASE("DOM 与流式输出一致 - 整数") {
        for (i32 v : {0, 42, -100, 2147483647}) {
            JsonVal j;
            spToJson(v, j);
            std::string dom = j.dump();
            std::string stream = toJsonStreamStr(v);
            CHECK(dom == stream);
        }
    }

    TEST_CASE("DOM 与流式输出一致 - string") {
        for (std::string v : {"", "hello", "a\"b"}) {
            JsonVal j;
            spToJson(v, j);
            std::string dom = j.dump();
            std::string stream = toJsonStreamStr(v);
            CHECK(dom == stream);
        }
    }

    TEST_CASE("DOM 与流式输出一致 - vector") {
        std::vector<int> v = {1, 2, 3, 4, 5};
        JsonVal j;
        spToJson(v, j);
        std::string dom = j.dump();
        std::string stream = toJsonStreamStr(v);
        CHECK(dom == stream);
    }

    TEST_CASE("DOM 与流式输出一致 - map<string,int>") {
        std::map<std::string, int> v = {{"x", 1}, {"y", 2}};
        JsonVal j;
        spToJson(v, j);
        std::string dom = j.dump();
        std::string stream = toJsonStreamStr(v);
        CHECK(dom == stream);
    }

    TEST_CASE("DOM 与流式输出一致 - AllBasicTypes") {
        AllBasicTypes src;
        src.b = true;
        src.i32_v = 42;
        src.f = 3.14f;
        src.c = 'X';

        // DOM 序列化后反序列化
        JsonVal j;
        spToJson(src, j);
        std::string dom = j.dump();
        JsonVal jParsed = JsonVal::parse(dom);
        AllBasicTypes domDst;
        spFromJson(jParsed, domDst);

        // 流式序列化后反序列化
        std::string stream = toJsonStreamStr(src);
        JsonStreamReader r{stream};
        AllBasicTypes streamDst;
        spFromJsonStream(r, streamDst);

        // 比较反序列化后的值（JSON 对象的键顺序无关紧要）
        CHECK(domDst.b == streamDst.b);
        CHECK(domDst.i32_v == streamDst.i32_v);
        CHECK(domDst.f == doctest::Approx(streamDst.f));
        CHECK(domDst.c == streamDst.c);
    }

    TEST_CASE("DOM 与流式往返一致 - AllBasicTypes") {
        // 通过 DOM 和流式分别序列化再反序列化，结果应一致
        AllBasicTypes src;
        src.b = true;
        src.i32_v = 42;
        src.f = 3.14f;
        src.c = 'X';

        // DOM 路径
        JsonVal j;
        src.toJson(j);
        AllBasicTypes domDst;
        domDst.fromJson(j);

        // 流式路径
        std::string s = toJsonStreamStr(src);
        JsonStreamReader r{s};
        AllBasicTypes streamDst;
        spFromJsonStream(r, streamDst);

        CHECK(domDst.b == streamDst.b);
        CHECK(domDst.i32_v == streamDst.i32_v);
        CHECK(domDst.f == doctest::Approx(streamDst.f));
        CHECK(domDst.c == streamDst.c);
    }
}

// ===================== Data.hpp 全部类型测试 =====================

// ===================== JsonStreamReader::skipValue 测试 =====================

TEST_SUITE("JSON流式 skipValue") {

    TEST_CASE("skipValue — 跳过数字") {
        std::string json = "42";
        JsonStreamReader r{json};
        r.skipValue();
        // 不抛异常即为成功
    }

    TEST_CASE("skipValue — 跳过字符串") {
        std::string json = "\"hello world\"";
        JsonStreamReader r{json};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过 true") {
        JsonStreamReader r{"true"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过 false") {
        JsonStreamReader r{"false"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过 null") {
        JsonStreamReader r{"null"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过空数组") {
        JsonStreamReader r{"[]"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过简单数组") {
        JsonStreamReader r{"[1, 2, 3]"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过空对象") {
        JsonStreamReader r{"{}"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过简单对象") {
        JsonStreamReader r{R"({"a":1,"b":2})"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过嵌套数组") {
        JsonStreamReader r{"[1, [2, 3], 4]"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过嵌套对象") {
        JsonStreamReader r{R"({"a":{"b":{"c":3}},"d":4})"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过混合嵌套") {
        JsonStreamReader r{R"({"arr":[1,{"x":2},[3,4]],"nested":{"y":[5,6]}})"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过含转义字符的字符串") {
        JsonStreamReader r{R"("a\"b\\c\/d\b\f\n\r\te")"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过含 Unicode 转义的字符串") {
        JsonStreamReader r{R"("hello\u0041world")"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过负数") {
        JsonStreamReader r{"-3.14"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 跳过科学计数法") {
        JsonStreamReader r{"1.5e10"};
        r.skipValue();
    }

    TEST_CASE("skipValue — 非法输入应抛出异常") {
        CHECK_THROWS_AS(JsonStreamReader{"invalid"}.skipValue(), std::runtime_error);
        CHECK_THROWS_AS(JsonStreamReader{""}.skipValue(), std::runtime_error);
    }

    TEST_CASE("skipValue — 未结束的字符串应抛出异常") {
        CHECK_THROWS_AS(JsonStreamReader{"\"unterminated"}.skipValue(), std::runtime_error);
    }

    TEST_CASE("skipValue — 未结束的数组应抛出异常") {
        CHECK_THROWS_AS(JsonStreamReader{"[1,2"}.skipValue(), std::runtime_error);
    }

    TEST_CASE("skipValue — 未结束的对象应抛出异常") {
        CHECK_THROWS_AS(JsonStreamReader{R"({"a":1)"}.skipValue(), std::runtime_error);
    }

    TEST_CASE("skipValue — 跳过值后流位置正确") {
        // 跳过第一个值后，应能继续读取后续值
        JsonStreamReader r{R"("first" "second")"};
        r.skipValue(); // 跳过 "first"
        std::string second;
        spFromJsonStream(r, second);
        CHECK(second == "second");
    }

    TEST_CASE("skipValue — 跳过嵌套数组后读取后续值") {
        JsonStreamReader r{R"({"nested":[1,2,{"a":3}]} true)"};
        r.skipValue(); // 跳过整个对象
        bool val = false;
        spFromJsonStream(r, val);
        CHECK(val == true);
    }

    TEST_CASE("skipValue — 连续跳过多个值") {
        JsonStreamReader r{R"([1,2,3] {"a":1} "end")"};
        r.skipValue(); // 跳过数组
        r.skipValue(); // 跳过对象
        std::string end;
        spFromJsonStream(r, end);
        CHECK(end == "end");
    }
}

TEST_SUITE("JSON流式 Data.hpp类型") {

    // --- ComplexTemplateNesting ---
    TEST_CASE("流式 ComplexTemplateNesting 序列化") {
        ComplexTemplateNesting src;
        src.nestedVectors = {{{1, 2}, {3}}, {{4, 5, 6}}};
        src.arrayVectors = {{1.0f, 2.0f}, {3.0f, 4.0f, 5.0f}};
        src.mapVectors["a"] = {1, 2, 3};
        src.mapVectors["b"] = {4, 5};
        src.setVecs = {{10, 20}, {30, 40}};

        std::string s = toJsonStreamStr(src);
        std::cout << "ComplexTemplateNesting JSON: " << s << std::endl;

        CHECK(s.find("\"nestedVectors\":[[[1,2],[3]],[[4,5,6]]]") != std::string::npos);
        CHECK(s.find("\"mapVectors\"") != std::string::npos);
    }

    TEST_CASE("流式 ComplexTemplateNesting 往返") {
        ComplexTemplateNesting src;
        src.nestedVectors = {{{1, 2}, {3}}, {{4, 5, 6}}};
        src.arrayVectors = {{1.0f, 2.0f}, {3.0f, 4.0f, 5.0f}};
        src.mapVectors["x"] = {100};
        src.setVecs = {{10, 20}};

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        ComplexTemplateNesting dst;
        spFromJsonStream(r, dst);

        CHECK(dst.nestedVectors.size() == 2);
        CHECK(dst.nestedVectors[0].size() == 2);
        CHECK(dst.nestedVectors[0][0][0] == 1);
        CHECK(dst.mapVectors.size() == 1);
        CHECK(dst.mapVectors["x"].size() == 1);
        CHECK(dst.mapVectors["x"][0] == 100);
    }

    TEST_CASE("流式 ComplexTemplateNesting 默认值") {
        ComplexTemplateNesting src;
        std::string s = toJsonStreamStr(src);
        std::cout << "ComplexTemplateNesting Default JSON: " << s << std::endl;
        // 空对象应包含空容器
    }

    // --- PointerContainer ---
    TEST_CASE("流式 PointerContainer 序列化") {
        PointerContainer src;
        int* p = new int(42);
        src.raw_ptr = p;
        src.shared_ptr_int = std::make_shared<int>(100);
        src.unique_ptr_int = std::make_unique<int>(200);

        std::string s = toJsonStreamStr(src);
        std::cout << "PointerContainer JSON: " << s << std::endl;

        CHECK(s.find("\"raw_ptr\":42") != std::string::npos);
        CHECK(s.find("\"shared_ptr_int\":100") != std::string::npos);
        CHECK(s.find("\"unique_ptr_int\":200") != std::string::npos);

        delete p;
    }

    TEST_CASE("流式 PointerContainer null 指针") {
        PointerContainer src;

        std::string s = toJsonStreamStr(src);
        std::cout << "PointerContainer null JSON: " << s << std::endl;

        CHECK(s.find("\"raw_ptr\":null") != std::string::npos);
        CHECK(s.find("\"shared_ptr_int\":null") != std::string::npos);
        CHECK(s.find("\"unique_ptr_int\":null") != std::string::npos);
    }

    // --- SelfReferential ---
    TEST_CASE("流式 SelfReferential 序列化") {
        SelfReferential src;
        src.self_ptr = std::make_shared<SelfReferential>();

        std::string s = toJsonStreamStr(src);
        std::cout << "SelfReferential JSON: " << s << std::endl;

        CHECK(s.find("\"self_ptr\"") != std::string::npos);
    }

    TEST_CASE("流式 SelfReferential null") {
        SelfReferential src;
        std::string s = toJsonStreamStr(src);
        CHECK(s.find("\"self_ptr\":null") != std::string::npos);
    }

    // --- TemplateAndPointer ---
    TEST_CASE("流式 TemplateAndPointer 序列化") {
        TemplateAndPointer src;
        int a = 1, b = 2;
        src.v_raw_ptr = {&a, &b};
        src.m_str_shared_ptr["key1"] = std::make_shared<int>(10);

        std::string s = toJsonStreamStr(src);
        std::cout << "TemplateAndPointer JSON: " << s << std::endl;

        CHECK(s.find("\"v_raw_ptr\":[1,2]") != std::string::npos);
        CHECK(s.find("\"m_str_shared_ptr\"") != std::string::npos);
        CHECK(s.find("\"key1\":10") != std::string::npos);
    }

    // --- InheritanceAndSelfReference ---
    TEST_CASE("流式 InheritanceAndSelfReference 序列化") {
        InheritanceAndSelfReference src;
        src.b = true;
        src.i32_v = 42;
        src.child_field = 99;
        src.self_ptr = std::make_shared<InheritanceAndSelfReference>();

        std::string s = toJsonStreamStr(src);
        std::cout << "InheritanceAndSelfReference JSON: " << s << std::endl;

        CHECK(s.find("\"b\":true") != std::string::npos);
        CHECK(s.find("\"i32_v\":42") != std::string::npos);
        CHECK(s.find("\"child_field\":99") != std::string::npos);
        CHECK(s.find("\"self_ptr\"") != std::string::npos);
    }

    TEST_CASE("流式 InheritanceAndSelfReference 往返") {
        InheritanceAndSelfReference src;
        src.b = true;
        src.i32_v = 77;
        src.child_field = 888;
        src.self_ptr = nullptr;

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        InheritanceAndSelfReference dst;
        spFromJsonStream(r, dst);

        CHECK(dst.b == true);
        CHECK(dst.i32_v == 77);
        CHECK(dst.child_field == 888);
        CHECK(dst.self_ptr == nullptr);
    }

    // --- MegaComplexClass ---
    TEST_CASE("流式 MegaComplexClass 序列化") {
        MegaComplexClass src;
        src.b = false;
        src.i32_v = -1;
        src.child_field = 500;
        src.complex_vector = {};
        src.raw_self_ref_ptr = nullptr;
        src.self_ptr = nullptr;

        std::string s = toJsonStreamStr(src);
        std::cout << "MegaComplexClass JSON: " << s << std::endl;

        CHECK(s.find("\"b\":false") != std::string::npos);
        CHECK(s.find("\"i32_v\":-1") != std::string::npos);
        CHECK(s.find("\"child_field\":500") != std::string::npos);
    }

    TEST_CASE("流式 MegaComplexClass 往返") {
        MegaComplexClass src;
        src.b = true;
        src.i32_v = 999;
        src.child_field = 777;
        src.raw_self_ref_ptr = nullptr;
        src.self_ptr = nullptr;

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        MegaComplexClass dst;
        spFromJsonStream(r, dst);

        CHECK(dst.b == true);
        CHECK(dst.i32_v == 999);
        CHECK(dst.child_field == 777);
    }

    // --- Test ---
    TEST_CASE("流式 Test 序列化") {
        Test src;
        src.name = "test1";
        src.pwd = "secret";
        src.gateWay = "192.168.1.1";
        src.mask = "255.255.255.0";
        src.ip = "192.168.1.100";
        src.dns1 = "8.8.8.8";
        src.dns2 = "8.8.4.4";

        std::string s = toJsonStreamStr(src);
        std::cout << "Test JSON: " << s << std::endl;

        CHECK(s.find("\"name\":\"test1\"") != std::string::npos);
        CHECK(s.find("\"ip\":\"192.168.1.100\"") != std::string::npos);
    }

    TEST_CASE("流式 Test 往返") {
        Test src;
        src.name = "mytest";
        src.pwd = "pass";
        src.gateWay = "10.0.0.1";
        src.mask = "255.0.0.0";
        src.ip = "10.0.0.50";
        src.dns1 = "1.1.1.1";
        src.dns2 = "";

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        Test dst;
        spFromJsonStream(r, dst);

        CHECK(dst.name == "mytest");
        CHECK(dst.pwd == "pass");
        CHECK(dst.gateWay == "10.0.0.1");
        CHECK(dst.mask == "255.0.0.0");
        CHECK(dst.ip == "10.0.0.50");
        CHECK(dst.dns1 == "1.1.1.1");
        CHECK(dst.dns2 == "");
    }

    // --- MQTT ---
    TEST_CASE("流式 MQTT 序列化") {
        MQTT src;
        src.host = "mqtt.example.com";
        src.user = "admin";
        src.pwd = "password123";

        std::string s = toJsonStreamStr(src);
        std::cout << "MQTT JSON: " << s << std::endl;

        CHECK(s.find("\"host\":\"mqtt.example.com\"") != std::string::npos);
        CHECK(s.find("\"user\":\"admin\"") != std::string::npos);
    }

    TEST_CASE("流式 MQTT 往返") {
        MQTT src;
        src.host = "broker.local";
        src.user = "user1";
        src.pwd = "pass1";

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        MQTT dst;
        spFromJsonStream(r, dst);

        CHECK(dst.host == "broker.local");
        CHECK(dst.user == "user1");
        CHECK(dst.pwd == "pass1");
    }

    // --- PointerDemo ---
    TEST_CASE("流式 PointerDemo 序列化") {
        PointerDemo src;
        src.rawPtr = new Test();
        src.rawPtr->name = "raw";
        src.sharedPtr = std::make_shared<MQTT>();
        src.sharedPtr->host = "shared";
        src.uniquePtr = nullptr;

        std::string s = toJsonStreamStr(src);
        std::cout << "PointerDemo JSON: " << s << std::endl;

        CHECK(s.find("\"rawPtr\"") != std::string::npos);
        CHECK(s.find("\"sharedPtr\"") != std::string::npos);
        CHECK(s.find("\"uniquePtr\":null") != std::string::npos);
        CHECK(s.find("\"weakSelf\":null") != std::string::npos);

        delete src.rawPtr;
    }

    TEST_CASE("流式 PointerDemo 全null 往返") {
        PointerDemo src;
        src.rawPtr = nullptr;
        src.sharedPtr = nullptr;
        src.uniquePtr = nullptr;

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        PointerDemo dst;
        spFromJsonStream(r, dst);

        CHECK(dst.rawPtr == nullptr);
        CHECK(dst.sharedPtr == nullptr);
        CHECK(dst.uniquePtr == nullptr);
    }

    // --- NetworkSystem ---
    TEST_CASE("流式 NetworkSystem 序列化") {
        NetworkSystem src;
        src.mainContainer = nullptr;

        std::string s = toJsonStreamStr(src);
        std::cout << "NetworkSystem JSON: " << s << std::endl;

        CHECK(s.find("\"mainContainer\":null") != std::string::npos);
        CHECK(s.find("\"activeTests\":[]") != std::string::npos);
    }

    // --- NetworkDevice ---
    TEST_CASE("流式 NetworkDevice 序列化") {
        NetworkDevice src;
        src.deviceId = "nd-001";
        src.ipAddress = "192.168.1.100";
        src.macAddress = "AA:BB:CC:DD:EE:FF";
        src.port = 8080;

        std::string s = toJsonStreamStr(src);
        std::cout << "NetworkDevice JSON: " << s << std::endl;

        CHECK(s.find("\"deviceId\":\"nd-001\"") != std::string::npos);
        CHECK(s.find("\"ipAddress\":\"192.168.1.100\"") != std::string::npos);
        CHECK(s.find("\"macAddress\":\"AA:BB:CC:DD:EE:FF\"") != std::string::npos);
        CHECK(s.find("\"port\":8080") != std::string::npos);
    }

    TEST_CASE("流式 NetworkDevice 往返") {
        NetworkDevice src;
        src.deviceId = "router-01";
        src.manufacturer = "Cisco";
        src.ipAddress = "10.0.0.1";
        src.macAddress = "11:22:33:44:55:66";
        src.port = 443;

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        NetworkDevice dst;
        spFromJsonStream(r, dst);

        CHECK(dst.deviceId == "router-01");
        CHECK(dst.manufacturer == "Cisco");
        CHECK(dst.ipAddress == "10.0.0.1");
        CHECK(dst.macAddress == "11:22:33:44:55:66");
        CHECK(dst.port == 443);
    }

    // --- Sensor ---
    TEST_CASE("流式 Sensor 序列化") {
        Sensor src;
        src.deviceId = "temp-sensor-01";
        src.manufacturer = "SensorCorp";
        src.currentValue = 25.5;
        src.minValue = 0.0;
        src.maxValue = 100.0;

        std::string s = toJsonStreamStr(src);
        std::cout << "Sensor JSON: " << s << std::endl;

        CHECK(s.find("\"deviceId\":\"temp-sensor-01\"") != std::string::npos);
        CHECK(s.find("\"currentValue\"") != std::string::npos);
        CHECK(s.find("25.5") != std::string::npos);
    }

    TEST_CASE("流式 Sensor 往返") {
        Sensor src;
        src.deviceId = "humidity-01";
        src.manufacturer = "Acme";
        src.currentValue = 65.3;
        src.minValue = 0.0;
        src.maxValue = 100.0;

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        Sensor dst;
        spFromJsonStream(r, dst);

        CHECK(dst.deviceId == "humidity-01");
        CHECK(dst.manufacturer == "Acme");
        CHECK(dst.currentValue == doctest::Approx(65.3));
        CHECK(dst.minValue == doctest::Approx(0.0));
        CHECK(dst.maxValue == doctest::Approx(100.0));
    }

    // --- TemperatureSensor ---
    TEST_CASE("流式 TemperatureSensor 序列化") {
        TemperatureSensor src;
        src.deviceId = "thermostat-main";
        src.currentValue = 22.0;
        src.minValue = 0.0;
        src.maxValue = 50.0;
        src.isCelsius = true;
        src.calibrationOffset = 0.5;

        std::string s = toJsonStreamStr(src);
        std::cout << "TemperatureSensor JSON: " << s << std::endl;

        CHECK(s.find("\"deviceId\":\"thermostat-main\"") != std::string::npos);
        CHECK(s.find("\"isCelsius\":true") != std::string::npos);
        CHECK(s.find("\"calibrationOffset\"") != std::string::npos);
    }

    TEST_CASE("流式 TemperatureSensor 往返") {
        TemperatureSensor src;
        src.deviceId = "fridge-01";
        src.currentValue = 4.0;
        src.minValue = -10.0;
        src.maxValue = 10.0;
        src.isCelsius = true;
        src.calibrationOffset = -0.2;

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        TemperatureSensor dst;
        spFromJsonStream(r, dst);

        CHECK(dst.deviceId == "fridge-01");
        CHECK(dst.currentValue == doctest::Approx(4.0));
        CHECK(dst.minValue == doctest::Approx(-10.0));
        CHECK(dst.maxValue == doctest::Approx(10.0));
        CHECK(dst.isCelsius == true);
        CHECK(dst.calibrationOffset == doctest::Approx(-0.2));
    }

    // --- SmartHomeSystem ---
    TEST_CASE("流式 SmartHomeSystem 序列化") {
        SmartHomeSystem src;
        src.allDevices = {};
        src.sensors = {};
        src.mainThermostat = nullptr;
        src.network = nullptr;

        std::string s = toJsonStreamStr(src);
        std::cout << "SmartHomeSystem JSON: " << s << std::endl;

        CHECK(s.find("\"allDevices\":[]") != std::string::npos);
        CHECK(s.find("\"sensors\":{}") != std::string::npos);
        CHECK(s.find("\"mainThermostat\":null") != std::string::npos);
        CHECK(s.find("\"network\":null") != std::string::npos);
    }

    // --- SptrTest ---
    TEST_CASE("流式 SptrTest 序列化") {
        SptrTest src;
        src.test1 = nullptr;

        std::string s = toJsonStreamStr(src);
        std::cout << "SptrTest JSON: " << s << std::endl;

        CHECK(s.find("\"test1\":null") != std::string::npos);
    }

    TEST_CASE("流式 SptrTest 有值") {
        SptrTest src;
        auto vec = std::make_shared<std::vector<Sptr<Device>>>();
        vec->push_back(nullptr);
        src.test1 = vec;

        std::string s = toJsonStreamStr(src);
        std::cout << "SptrTest with value JSON: " << s << std::endl;

        CHECK(s.find("\"test1\":[null]") != std::string::npos);
    }

    // --- ContainerDemo（含 Base* 抽象指针） ---
    TEST_CASE("流式 ContainerDemo 序列化") {
        ContainerDemo src;
        src.allObjects.clear();
        // 插入一个 Device 的指针
        src.allObjects.insert(new Device{});
        auto* dev = static_cast<Device*>(*src.allObjects.begin());
        dev->deviceId = "dev-001";
        dev->manufacturer = "temperature";

        std::string s = toJsonStreamStr(src);
        std::cout << "ContainerDemo JSON: " << s << std::endl;

        // 内部 Base* 应包含 _type 标签
        CHECK(s.find("\"_type\":\"Device\"") != std::string::npos);
        CHECK(s.find("\"deviceId\":\"dev-001\"") != std::string::npos);

        // 清理
        for (auto* p : src.allObjects) delete p;
    }

    TEST_CASE("流式 ContainerDemo 往返（含 Base*）") {
        ContainerDemo src;
        src.allObjects.clear();
        // 插入一个 NetworkDevice
        src.allObjects.insert(new NetworkDevice{});
        auto* nd = static_cast<NetworkDevice*>(*src.allObjects.begin());
        nd->deviceId = "router-01";
        nd->manufacturer = "network";
        nd->ipAddress = "192.168.1.1";
        nd->port = 8080;

        std::string s = toJsonStreamStr(src);
        std::cout << "ContainerDemo JSON: " << s << std::endl;

        JsonStreamReader r{s};
        ContainerDemo dst;
        spFromJsonStream(r, dst);

        REQUIRE(!dst.allObjects.empty());
        auto* restored = *dst.allObjects.begin();
        CHECK(restored->getClassName() == std::string("NetworkDevice"));

        // 清理
        for (auto* p : src.allObjects) delete p;
        for (auto* p : dst.allObjects) delete p;
    }

    // --- MultiLevelContainer（含 Sptr<Base> 抽象指针） ---
    TEST_CASE("流式 MultiLevelContainer 序列化") {
        MultiLevelContainer src;
        src.baseObj = std::make_shared<Device>();
        auto* dev = static_cast<Device*>(src.baseObj.get());
        dev->deviceId = "device-in-container";
        dev->manufacturer = "generic";

        std::string s = toJsonStreamStr(src);
        std::cout << "MultiLevelContainer JSON: " << s << std::endl;

        // Sptr<Base> 应包含 _type 标签
        CHECK(s.find("\"_type\":\"Device\"") != std::string::npos);
        CHECK(s.find("\"deviceId\":\"device-in-container\"") != std::string::npos);
    }

    TEST_CASE("流式 MultiLevelContainer 往返（含 Sptr<Base>）") {
        MultiLevelContainer src;
        src.baseObj = std::make_shared<NetworkDevice>();
        auto* nd = static_cast<NetworkDevice*>(src.baseObj.get());
        nd->deviceId = "switch-01";
        nd->manufacturer = "switch";
        nd->ipAddress = "10.0.0.1";
        nd->port = 443;

        std::string s = toJsonStreamStr(src);
        std::cout << "MultiLevelContainer JSON: " << s << std::endl;

        JsonStreamReader r{s};
        MultiLevelContainer dst;
        spFromJsonStream(r, dst);

        REQUIRE(dst.baseObj != nullptr);
        CHECK(dst.baseObj->getClassName() == std::string("NetworkDevice"));
        auto* restored = static_cast<NetworkDevice*>(dst.baseObj.get());
        CHECK(restored->deviceId == "switch-01");
        CHECK(restored->ipAddress == "10.0.0.1");
        CHECK(restored->port == 443);
    }

    // --- MousePosition ---
    TEST_CASE("流式 MousePosition 序列化") {
        MousePosition src;
        src.x = 100;
        src.y = 200;

        std::string s = toJsonStreamStr(src);
        std::cout << "MousePosition JSON: " << s << std::endl;

        CHECK(s.find("\"x\":100") != std::string::npos);
        CHECK(s.find("\"y\":200") != std::string::npos);
    }

    TEST_CASE("流式 MousePosition 往返") {
        MousePosition src;
        src.x = 1920;
        src.y = 1080;

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        MousePosition dst;
        spFromJsonStream(r, dst);

        CHECK(dst.x == 1920);
        CHECK(dst.y == 1080);
    }

    TEST_CASE("流式 MousePosition 默认值") {
        MousePosition src;
        std::string s = toJsonStreamStr(src);
        CHECK(s.find("\"x\":0") != std::string::npos);
        CHECK(s.find("\"y\":0") != std::string::npos);
    }

    // --- ComprehensiveContainer 简单测试 ---
    TEST_CASE("流式 ComprehensiveContainer 默认值") {
        ComprehensiveContainer src;
        src.vec_sptr_all_basic = {};
        src.list_string = {};
        src.set_int = {};
        src.self_wptr.reset();
        src.self_sptr.reset();

        std::string s = toJsonStreamStr(src);
        std::cout << "ComprehensiveContainer JSON: " << s << std::endl;

        CHECK(s.find("\"vec_sptr_all_basic\":[]") != std::string::npos);
        CHECK(s.find("\"list_string\":[]") != std::string::npos);
        CHECK(s.find("\"set_int\":[]") != std::string::npos);
        CHECK(s.find("\"self_sptr\":null") != std::string::npos);
    }

    // --- SuperComplexContainer ---
    TEST_CASE("流式 SuperComplexContainer 默认值") {
        SuperComplexContainer src;

        std::string s = toJsonStreamStr(src);
        std::cout << "SuperComplexContainer Default JSON: " << s << std::endl;

        CHECK(s.find("\"bits\":\"") != std::string::npos);  // bitset 序列化为二进制字符串
        CHECK(s.find("\"opt_int\":null") != std::string::npos);
        CHECK(s.find("\"file_path\":\"\"") != std::string::npos);
        CHECK(s.find("\"atomic_placeholder\":0") != std::string::npos);
        CHECK(s.find("\"sptr_test\":null") != std::string::npos);
        CHECK(s.find("\"wptr_test\":null") != std::string::npos);
        CHECK(s.find("\"uptr_test\":null") != std::string::npos);
        CHECK(s.find("\"tuple_member\"") != std::string::npos);
        CHECK(s.find("\"map_of_umaps\":{}") != std::string::npos);
        CHECK(s.find("\"variant_member\"") != std::string::npos);
        CHECK(s.find("\"deq_list_flist\":[]") != std::string::npos);
        CHECK(s.find("\"vec_arr_str\":[]") != std::string::npos);
        CHECK(s.find("\"set_of_usets\":[]") != std::string::npos);
        CHECK(s.find("\"kitchen_sink\":{}") != std::string::npos);
    }

    TEST_CASE("流式 SuperComplexContainer 基础字段序列化") {
        SuperComplexContainer src;

        // bitset
        src.bits.set(0);
        src.bits.set(3);
        src.bits.set(7);

        // optional
        src.opt_int = 42;

        // filesystem::path
        src.file_path = "/usr/local/bin";

        // atomic placeholder
        src.atomic_placeholder = 999;

        // Sptr<Test>
        src.sptr_test = std::make_shared<Test>();
        src.sptr_test->name = "sptr-name";
        src.sptr_test->ip = "127.0.0.1";

        // Uptr<Test>
        src.uptr_test = std::make_unique<Test>();
        src.uptr_test->name = "uptr-name";

        // tuple<double, string, bool>
        src.tuple_member = {3.14, "hello", true};

        // map<string, unordered_map<int, double>>
        src.map_of_umaps["a"][1] = 1.5;
        src.map_of_umaps["a"][2] = 2.5;
        src.map_of_umaps["b"][3] = 3.5;

        // variant<int, string, Sptr<AllBasicTypes>>
        src.variant_member = std::string("variant-str");

        // deque<list<forward_list<int>>>
        src.deq_list_flist = {{{1, 2}}, {{3, 4, 5}}};

        // vector<array<string, 5>>
        src.vec_arr_str.resize(1);
        src.vec_arr_str[0][0] = "s0";

        // set<vector<string>>
        src.set_of_usets.insert({"x", "y"});

        std::string s = toJsonStreamStr(src);
        std::cout << "SuperComplexContainer Fields JSON: " << s << std::endl;

        CHECK(s.find("\"bits\":\"") != std::string::npos);  // bitset 序列化为二进制字符串
        CHECK(s.find("10001001") != std::string::npos);  // 位 0、3、7 被设置
        CHECK(s.find("\"opt_int\":42") != std::string::npos);
        CHECK(s.find("\"file_path\":\"/usr/local/bin\"") != std::string::npos);
        CHECK(s.find("\"atomic_placeholder\":999") != std::string::npos);
        CHECK(s.find("\"sptr-name\"") != std::string::npos);
        CHECK(s.find("\"uptr-name\"") != std::string::npos);
        CHECK(s.find("\"variant-str\"") != std::string::npos);
        CHECK(s.find("\"map_of_umaps\"") != std::string::npos);
        CHECK(s.find("\"deq_list_flist\"") != std::string::npos);
        CHECK(s.find("\"vec_arr_str\"") != std::string::npos);
        CHECK(s.find("\"set_of_usets\"") != std::string::npos);
    }

    TEST_CASE("流式 SuperComplexContainer kitchen_sink 简单") {
        SuperComplexContainer src;

        // kitchen_sink: map<string, vector<optional<tuple<...>>>>
        SuperComplexContainer::ComplexVector vec;
        SuperComplexContainer::OptionalTuple optTuple;
        SuperComplexContainer::ComplexTuple tup;

        // tuple: shared_ptr<SelfReferential>, unique_ptr<PointerContainer>, VariantList
        std::get<0>(tup) = std::make_shared<SelfReferential>();
        std::get<1>(tup) = std::make_unique<PointerContainer>();

        // VariantList: list<variant<ArrayType, PathSetDeque>>
        SuperComplexContainer::VariantList varList;
        SuperComplexContainer::ArrayType arr = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'};
        varList.push_back(arr);
        std::get<2>(tup) = varList;

        optTuple = std::move(tup);
        vec.push_back(std::move(optTuple));
        src.kitchen_sink["entry1"] = std::move(vec);

        std::string s = toJsonStreamStr(src);
        std::cout << "SuperComplexContainer KitchenSink JSON: " << s << std::endl;

        CHECK(s.find("\"kitchen_sink\"") != std::string::npos);
        CHECK(s.find("\"entry1\"") != std::string::npos);
        // kitchen_sink 内部包含复杂的嵌套 tuple，验证整体结构存在即可
        CHECK(s.find("\"self_ptr\":null") != std::string::npos);
    }

    TEST_CASE("流式 SuperComplexContainer 基础字段往返") {
        SuperComplexContainer src;
        src.bits.set(5);
        src.opt_int = 100;
        src.file_path = "/tmp/test";
        src.atomic_placeholder = 777;
        src.tuple_member = {2.718, "e", false};
        src.map_of_umaps["x"][10] = 0.5;
        src.variant_member = std::string("variant-val");
        src.deq_list_flist = {{{1}, {2}}, {{3}}};
        src.set_of_usets.insert({"a", "b", "c"});

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        SuperComplexContainer dst;
        spFromJsonStream(r, dst);

        CHECK(dst.bits.test(5) == true);
        CHECK(dst.opt_int.has_value());
        CHECK(dst.opt_int.value() == 100);
        CHECK(dst.file_path == "/tmp/test");
        CHECK(dst.atomic_placeholder == 777);
        CHECK(std::get<0>(dst.tuple_member) == doctest::Approx(2.718));
        CHECK(std::get<1>(dst.tuple_member) == "e");
        CHECK(std::get<2>(dst.tuple_member) == false);
        CHECK(dst.map_of_umaps.size() == 1);
        CHECK(dst.map_of_umaps["x"][10] == doctest::Approx(0.5));
        CHECK(std::holds_alternative<std::string>(dst.variant_member));
        CHECK(std::get<std::string>(dst.variant_member) == "variant-val");
        CHECK(dst.deq_list_flist.size() == 2);
        CHECK(dst.set_of_usets.size() == 1);
    }

    // --- ComprehensiveContainer 补充测试 ---
    TEST_CASE("流式 ComprehensiveContainer 有数据") {
        ComprehensiveContainer src;

        // Sptr<AllBasicTypes>
        auto basic = std::make_shared<AllBasicTypes>();
        basic->b = true;
        basic->i32_v = 42;
        basic->f = 3.14f;
        src.vec_sptr_all_basic.push_back(basic);

        // list<string>
        src.list_string = {"hello", "world"};

        // set<int>
        src.set_int = {1, 3, 5, 7};

        // map<string, Sptr<AllBasicTypes>>
        auto basic2 = std::make_shared<AllBasicTypes>();
        basic2->b = false;
        basic2->i32_v = 99;
        src.map_str_sptr_all_basic["key1"] = basic2;

        // Sptr<ComprehensiveContainer>
        src.self_sptr = std::make_shared<ComprehensiveContainer>();
        src.self_sptr->list_string = {"self-ref"};

        std::string s = toJsonStreamStr(src);
        std::cout << "ComprehensiveContainer Data JSON: " << s << std::endl;

        CHECK(s.find("\"b\":true") != std::string::npos);
        CHECK(s.find("\"i32_v\":42") != std::string::npos);
        CHECK(s.find("\"list_string\":[\"hello\",\"world\"]") != std::string::npos);
        CHECK(s.find("\"set_int\":[1,3,5,7]") != std::string::npos);
        CHECK(s.find("\"key1\"") != std::string::npos);
        CHECK(s.find("\"self-ref\"") != std::string::npos);
    }

    TEST_CASE("流式 ComprehensiveContainer 往返") {
        ComprehensiveContainer src;

        auto basic = std::make_shared<AllBasicTypes>();
        basic->b = true;
        basic->i32_v = 123;
        basic->f = 1.5f;
        src.vec_sptr_all_basic.push_back(basic);
        src.list_string = {"one", "two"};
        src.set_int = {10, 20};
        src.map_str_sptr_all_basic["mykey"] = basic;

        src.self_sptr = nullptr;
        src.self_wptr.reset();

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        ComprehensiveContainer dst;
        spFromJsonStream(r, dst);

        CHECK(dst.vec_sptr_all_basic.size() == 1);
        CHECK(dst.list_string.size() == 2);
        CHECK(dst.list_string.front() == "one");
        CHECK(dst.list_string.back() == "two");
        CHECK(dst.set_int.size() == 2);
        CHECK(dst.map_str_sptr_all_basic.size() == 1);
        CHECK(dst.self_sptr == nullptr);
    }

    // --- NetworkSystem 补充测试 ---
    TEST_CASE("流式 NetworkSystem 有数据") {
        NetworkSystem src;

        // ContainerDemo
        auto container = std::make_shared<ContainerDemo>();
        container->testPtrs = {};
        src.mainContainer = container;

        // vector<Wptr<Test>>
        auto test = std::make_shared<Test>();
        test->name = "test-1";
        test->ip = "10.0.0.1";
        src.activeTests.push_back(test);

        // list<Uptr<MQTT>>
        auto mqtt = std::make_unique<MQTT>();
        mqtt->host = "broker.local";
        mqtt->user = "admin";
        src.mqttInstances.push_back(std::move(mqtt));

        std::string s = toJsonStreamStr(src);
        std::cout << "NetworkSystem Data JSON: " << s << std::endl;

        CHECK(s.find("\"mainContainer\"") != std::string::npos);
        CHECK(s.find("\"testPtrs\"") != std::string::npos);
        CHECK(s.find("\"activeTests\"") != std::string::npos);
        CHECK(s.find("\"test-1\"") != std::string::npos);
        CHECK(s.find("\"broker.local\"") != std::string::npos);
        CHECK(s.find("\"mqttInstances\"") != std::string::npos);
    }

    // NetworkSystem 包含 Wptr<Test> 和 list<Uptr<MQTT>>，往返反序列化较为复杂
    // 此处仅验证序列化输出及基本结构
    TEST_CASE("流式 NetworkSystem 序列化验证") {
        NetworkSystem src;

        auto container = std::make_shared<ContainerDemo>();
        container->testPtrs = {};
        src.mainContainer = container;

        auto test = std::make_shared<Test>();
        test->name = "net-test";
        test->ip = "192.168.1.1";
        src.activeTests.push_back(test);

        auto mqtt = std::make_unique<MQTT>();
        mqtt->host = "mqtt.example.com";
        mqtt->user = "user1";
        src.mqttInstances.push_back(std::move(mqtt));

        std::string s = toJsonStreamStr(src);
        std::cout << "NetworkSystem Data JSON: " << s << std::endl;

        CHECK(s.find("\"net-test\"") != std::string::npos);
        CHECK(s.find("\"192.168.1.1\"") != std::string::npos);
        CHECK(s.find("\"mqtt.example.com\"") != std::string::npos);
        CHECK(s.find("\"user1\"") != std::string::npos);
    }

    // --- SmartHomeSystem 补充测试 ---
    TEST_CASE("流式 SmartHomeSystem 有数据") {
        SmartHomeSystem src;

        // Device
        auto dev = std::make_shared<Device>();
        dev->deviceId = "dev-001";
        dev->manufacturer = "SmartCorp";
        src.allDevices.push_back(dev);

        // Sensor
        auto sensor = std::make_shared<Sensor>();
        sensor->deviceId = "temp-01";
        sensor->manufacturer = "SensorCorp";
        sensor->currentValue = 25.5;
        sensor->minValue = 0.0;
        sensor->maxValue = 100.0;
        src.sensors["living-room"] = sensor;

        // TemperatureSensor
        auto thermostat = std::make_shared<TemperatureSensor>();
        thermostat->deviceId = "thermo-main";
        thermostat->currentValue = 22.0;
        thermostat->isCelsius = true;
        thermostat->calibrationOffset = 0.3;
        src.mainThermostat = thermostat;

        std::string s = toJsonStreamStr(src);
        std::cout << "SmartHomeSystem Data JSON: " << s << std::endl;

        CHECK(s.find("\"dev-001\"") != std::string::npos);
        CHECK(s.find("\"SmartCorp\"") != std::string::npos);
        CHECK(s.find("\"temp-01\"") != std::string::npos);
        CHECK(s.find("\"living-room\"") != std::string::npos);
        CHECK(s.find("\"thermo-main\"") != std::string::npos);
        CHECK(s.find("\"isCelsius\":true") != std::string::npos);
        CHECK(s.find("\"calibrationOffset\"") != std::string::npos);
    }

    TEST_CASE("流式 SmartHomeSystem 往返") {
        SmartHomeSystem src;

        auto dev = std::make_shared<Device>();
        dev->deviceId = "dev-002";
        dev->manufacturer = "Acme";
        src.allDevices.push_back(dev);

        auto sensor = std::make_shared<Sensor>();
        sensor->deviceId = "humidity-01";
        sensor->currentValue = 65.0;
        src.sensors["bedroom"] = sensor;

        auto thermostat = std::make_shared<TemperatureSensor>();
        thermostat->deviceId = "fridge";
        thermostat->currentValue = 4.0;
        thermostat->isCelsius = true;
        thermostat->calibrationOffset = -0.5;
        src.mainThermostat = thermostat;

        src.network = nullptr;

        std::string s = toJsonStreamStr(src);

        JsonStreamReader r{s};
        SmartHomeSystem dst;
        spFromJsonStream(r, dst);

        CHECK(dst.allDevices.size() == 1);
        CHECK(dst.allDevices[0]->deviceId == "dev-002");
        CHECK(dst.allDevices[0]->manufacturer == "Acme");
        CHECK(dst.sensors.size() == 1);
        CHECK(dst.sensors.count("bedroom") == 1);
        REQUIRE(dst.mainThermostat != nullptr);
        CHECK(dst.mainThermostat->deviceId == "fridge");
        CHECK(dst.mainThermostat->isCelsius == true);
        CHECK(dst.mainThermostat->calibrationOffset == doctest::Approx(-0.5));
        CHECK(dst.network == nullptr);
    }
}