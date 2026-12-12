#include "test_common.hpp"
#include "stream-punk/StreamPunkJson.hpp"
#include <iostream>
#include <sstream>
#include <climits>
#include <cmath>

TEST_SUITE("JSON 基础") {

    // ==================== JsonVal 基本类型 ====================
    TEST_CASE("JsonVal 创建和序列化 - 基本类型") {
        // null
        JsonVal n;
        CHECK(n.dump() == "null");

        // bool
        JsonVal bTrue(true);
        CHECK(bTrue.dump() == "true");
        JsonVal bFalse(false);
        CHECK(bFalse.dump() == "false");

        // int
        JsonVal i(42);
        CHECK(i.dump() == "42");
        JsonVal iNeg(-10);
        CHECK(iNeg.dump() == "-10");

        // uint
        JsonVal u(100u);
        CHECK(u.dump() == "100");

        // float
        JsonVal f(3.14);
        std::string fs = f.dump();
        CHECK(fs.find("3.14") != std::string::npos);

        // string
        JsonVal s("hello");
        CHECK(s.dump() == "\"hello\"");
        JsonVal s2(std::string("world"));
        CHECK(s2.dump() == "\"world\"");
    }

    TEST_CASE("JsonVal 字符串转义") {
        JsonVal s("\"hello\nworld\t!");
        std::string d = s.dump();
        CHECK(d.find("\\\"hello\\nworld\\t!") != std::string::npos);
    }

    TEST_CASE("JsonVal Array") {
        JsonVal arr;
        arr.type = JsonVal::Array;
        arr.arrVal.push_back(JsonVal{1});
        arr.arrVal.push_back(JsonVal{2});
        arr.arrVal.push_back(JsonVal{3});
        std::string d = arr.dump();
        CHECK(d == "[1,2,3]");
    }

    TEST_CASE("JsonVal Array 空") {
        JsonVal arr;
        arr.type = JsonVal::Array;
        CHECK(arr.dump() == "[]");
    }

    TEST_CASE("JsonVal Object") {
        JsonVal obj;
        obj.type = JsonVal::Object;
        obj.objVal["name"] = JsonVal{"Alice"};
        obj.objVal["age"] = JsonVal{30};
        std::string d = obj.dump();
        CHECK(d.find("\"name\":\"Alice\"") != std::string::npos);
        CHECK(d.find("\"age\":30") != std::string::npos);
    }

    TEST_CASE("JsonVal Object 空") {
        JsonVal obj;
        obj.type = JsonVal::Object;
        CHECK(obj.dump() == "{}");
    }

    // ==================== JsonVal 解析 ====================
    TEST_CASE("JsonVal parse - null") {
        JsonVal j = JsonVal::parse("null");
        CHECK(j.type == JsonVal::Null);
    }

    TEST_CASE("JsonVal parse - bool") {
        JsonVal t = JsonVal::parse("true");
        CHECK(t.type == JsonVal::Bool);
        CHECK(t.bVal == true);

        JsonVal f = JsonVal::parse("false");
        CHECK(f.type == JsonVal::Bool);
        CHECK(f.bVal == false);
    }

    TEST_CASE("JsonVal parse - int") {
        JsonVal j = JsonVal::parse("42");
        CHECK(j.type == JsonVal::Int);
        CHECK(j.iVal == 42);
    }

    TEST_CASE("JsonVal parse - 负数") {
        JsonVal j = JsonVal::parse("-17");
        CHECK(j.type == JsonVal::Int);
        CHECK(j.iVal == -17);
    }

    TEST_CASE("JsonVal parse - float") {
        JsonVal j = JsonVal::parse("3.14");
        CHECK(j.type == JsonVal::Float);
        CHECK(j.fVal == doctest::Approx(3.14));
    }

    TEST_CASE("JsonVal parse - string") {
        JsonVal j = JsonVal::parse("\"hello\"");
        CHECK(j.type == JsonVal::String);
        CHECK(j.strVal == "hello");
    }

    TEST_CASE("JsonVal parse - 空数组") {
        JsonVal j = JsonVal::parse("[]");
        CHECK(j.type == JsonVal::Array);
        CHECK(j.arrVal.empty());
    }

    TEST_CASE("JsonVal parse - 数组") {
        JsonVal j = JsonVal::parse("[1,2,3]");
        CHECK(j.type == JsonVal::Array);
        CHECK(j.arrVal.size() == 3);
        CHECK(j.arrVal[0].iVal == 1);
        CHECK(j.arrVal[1].iVal == 2);
        CHECK(j.arrVal[2].iVal == 3);
    }

    TEST_CASE("JsonVal parse - 空对象") {
        JsonVal j = JsonVal::parse("{}");
        CHECK(j.type == JsonVal::Object);
        CHECK(j.objVal.empty());
    }

    TEST_CASE("JsonVal parse - 对象") {
        JsonVal j = JsonVal::parse("{\"name\":\"Alice\",\"age\":30}");
        CHECK(j.type == JsonVal::Object);
        CHECK(j.objVal["name"].strVal == "Alice");
        CHECK(j.objVal["age"].iVal == 30);
    }

    TEST_CASE("JsonVal parse - 嵌套") {
        JsonVal j = JsonVal::parse("{\"items\":[1,2,3],\"meta\":{\"v\":1}}");
        CHECK(j.type == JsonVal::Object);
        CHECK(j.objVal["items"].type == JsonVal::Array);
        CHECK(j.objVal["items"].arrVal.size() == 3);
        CHECK(j.objVal["meta"].type == JsonVal::Object);
        CHECK(j.objVal["meta"].objVal["v"].iVal == 1);
    }

    TEST_CASE("JsonVal parse - 字符串转义") {
        JsonVal j = JsonVal::parse("\"hello\\nworld\"");
        CHECK(j.strVal == "hello\nworld");
    }

    TEST_CASE("JsonVal parse - 非法输入应抛出异常") {
        CHECK_THROWS_AS(JsonVal::parse("invalid"), std::runtime_error);
        CHECK_THROWS_AS(JsonVal::parse("{"), std::runtime_error);
        CHECK_THROWS_AS(JsonVal::parse("[1,"), std::runtime_error);
    }

    // ==================== json_cast 辅助函数 ====================
    TEST_CASE("json_cast 基本类型转换") {
        CHECK(json_cast<bool>(JsonVal{true}) == true);
        CHECK(json_cast<bool>(JsonVal{false}) == false);
        CHECK(json_cast<bool>(JsonVal{1}) == true);         // Int -> bool
        CHECK(json_cast<bool>(JsonVal{}) == false);          // Null -> bool

        CHECK(json_cast<i32>(JsonVal{42}) == 42);
        CHECK(json_cast<i64>(JsonVal{-100}) == -100);
        CHECK(json_cast<u32>(JsonVal{100u}) == 100u);
        CHECK(json_cast<f64>(JsonVal{3.14}) == doctest::Approx(3.14));

        CHECK(json_cast<std::string>(JsonVal{"hello"}) == "hello");
    }
}

TEST_SUITE("JSON 基本类型序列化") {

    TEST_CASE("spToJson / spFromJson bool") {
        JsonVal j;
        spToJson(true, j);
        CHECK(j.dump() == "true");
        bool v = false;
        spFromJson(j, v);
        CHECK(v == true);
    }

    TEST_CASE("spToJson / spFromJson 整数") {
        JsonVal j;
        spToJson(i32(42), j);
        CHECK(j.iVal == 42);

        i32 v = 0;
        spFromJson(j, v);
        CHECK(v == 42);
    }

    TEST_CASE("spToJson / spFromJson 浮点数") {
        JsonVal j;
        spToJson(3.14, j);
        CHECK(j.type == JsonVal::Float);
        CHECK(j.fVal == doctest::Approx(3.14));

        f64 v = 0.0;
        spFromJson(j, v);
        CHECK(v == doctest::Approx(3.14));
    }

    TEST_CASE("spToJson / spFromJson string") {
        JsonVal j;
        spToJson(std::string("hello"), j);
        CHECK(j.strVal == "hello");

        std::string v;
        spFromJson(j, v);
        CHECK(v == "hello");
    }

    TEST_CASE("spToJson / spFromJson char") {
        JsonVal j;
        spToJson('A', j);
        CHECK(j.type == JsonVal::String);
        CHECK(j.strVal == "A");

        ch v = '\0';
        spFromJson(j, v);
        CHECK(v == 'A');
    }

    TEST_CASE("spToJson / spFromJson enum") {
        enum class Color { Red = 0, Green = 1, Blue = 2 };
        JsonVal j;
        spToJson(Color::Green, j);
        CHECK(j.iVal == 1);

        Color v = Color::Red;
        spFromJson(j, v);
        CHECK(v == Color::Green);
    }
}

TEST_SUITE("JSON 容器序列化") {

    TEST_CASE("spToJson / spFromJson std::vector<int>") {
        std::vector<int> src = {1, 2, 3, 4, 5};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::Array);
        CHECK(j.arrVal.size() == 5);

        std::vector<int> dst;
        spFromJson(j, dst);
        CHECK(dst.size() == 5);
        CHECK(dst[0] == 1);
        CHECK(dst[4] == 5);
    }

    TEST_CASE("spToJson / spFromJson std::vector<std::string>") {
        std::vector<std::string> src = {"a", "bb", "ccc"};
        JsonVal j;
        spToJson(src, j);
        std::string d = j.dump();
        CHECK(d.find("\"a\"") != std::string::npos);
        CHECK(d.find("\"bb\"") != std::string::npos);

        std::vector<std::string> dst;
        spFromJson(j, dst);
        CHECK(dst.size() == 3);
        CHECK(dst[0] == "a");
        CHECK(dst[2] == "ccc");
    }

    TEST_CASE("spToJson / spFromJson std::deque") {
        std::deque<f64> src = {1.1, 2.2, 3.3};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.arrVal.size() == 3);

        std::deque<f64> dst;
        spFromJson(j, dst);
        CHECK(dst.size() == 3);
        CHECK(dst[0] == doctest::Approx(1.1));
    }

    TEST_CASE("spToJson / spFromJson std::list") {
        std::list<int> src = {10, 20, 30};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.arrVal.size() == 3);

        std::list<int> dst;
        spFromJson(j, dst);
        CHECK(dst.size() == 3);
        auto it = dst.begin();
        CHECK(*it++ == 10);
        CHECK(*it++ == 20);
        CHECK(*it++ == 30);
    }

    TEST_CASE("spToJson / spFromJson std::set") {
        std::set<int> src = {3, 1, 2};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.arrVal.size() == 3);

        std::set<int> dst;
        spFromJson(j, dst);
        CHECK(dst.size() == 3);
        CHECK(dst.count(1) == 1);
        CHECK(dst.count(2) == 1);
        CHECK(dst.count(3) == 1);
    }

    TEST_CASE("spToJson / spFromJson std::unordered_set") {
        std::unordered_set<std::string> src = {"x", "y"};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.arrVal.size() == 2);

        std::unordered_set<std::string> dst;
        spFromJson(j, dst);
        CHECK(dst.size() == 2);
        CHECK(dst.count("x") == 1);
        CHECK(dst.count("y") == 1);
    }

    TEST_CASE("spToJson / spFromJson std::map<string, int>") {
        std::map<std::string, int> src = {{"a", 1}, {"b", 2}};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::Object);
        CHECK(j.objVal["a"].iVal == 1);
        CHECK(j.objVal["b"].iVal == 2);

        std::map<std::string, int> dst;
        spFromJson(j, dst);
        CHECK(dst.size() == 2);
        CHECK(dst["a"] == 1);
        CHECK(dst["b"] == 2);
    }

    TEST_CASE("spToJson / spFromJson std::map<int, string> (非string key)") {
        std::map<int, std::string> src = {{1, "one"}, {2, "two"}};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::Array);
        CHECK(j.arrVal.size() == 2);

        std::map<int, std::string> dst;
        spFromJson(j, dst);
        CHECK(dst.size() == 2);
        CHECK(dst[1] == "one");
        CHECK(dst[2] == "two");
    }

    TEST_CASE("spToJson / spFromJson std::unordered_map") {
        std::unordered_map<std::string, f64> src = {{"pi", 3.14}, {"e", 2.71}};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::Object);

        std::unordered_map<std::string, f64> dst;
        spFromJson(j, dst);
        CHECK(dst.size() == 2);
    }

    TEST_CASE("spToJson / spFromJson std::array") {
        std::array<int, 3> src = {10, 20, 30};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.arrVal.size() == 3);

        std::array<int, 3> dst = {};
        spFromJson(j, dst);
        CHECK(dst[0] == 10);
        CHECK(dst[1] == 20);
        CHECK(dst[2] == 30);
    }

    TEST_CASE("spToJson / spFromJson std::forward_list") {
        std::forward_list<int> src = {1, 2, 3};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.arrVal.size() == 3);

        std::forward_list<int> dst;
        spFromJson(j, dst);
        auto it = dst.begin();
        CHECK(*it++ == 1);
        CHECK(*it++ == 2);
        CHECK(*it++ == 3);
    }

    TEST_CASE("spToJson / spFromJson 空容器") {
        std::vector<int> empty;
        JsonVal j;
        spToJson(empty, j);
        CHECK(j.dump() == "[]");

        std::vector<int> dst;
        spFromJson(j, dst);
        CHECK(dst.empty());
    }
}

TEST_SUITE("JSON 特殊类型序列化") {

    TEST_CASE("spToJson / spFromJson std::optional 有值") {
        std::optional<int> src = 42;
        JsonVal j;
        spToJson(src, j);
        CHECK(j.iVal == 42);

        std::optional<int> dst;
        spFromJson(j, dst);
        CHECK(dst.has_value());
        CHECK(dst.value() == 42);
    }

    TEST_CASE("spToJson / spFromJson std::optional 空值") {
        std::optional<int> src;
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::Null);

        std::optional<int> dst = 99;
        spFromJson(j, dst);
        CHECK(!dst.has_value());
    }

    TEST_CASE("spToJson / spFromJson std::filesystem::path") {
        std::filesystem::path src = "/usr/local/bin";
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::String);

        std::filesystem::path dst;
        spFromJson(j, dst);
        CHECK(dst.string() == "/usr/local/bin");
    }

    TEST_CASE("spToJson / spFromJson std::chrono::time_point") {
        using namespace std::chrono;
        auto now = system_clock::now();
        JsonVal j;
        spToJson(now, j);
        CHECK(j.type == JsonVal::Int);

        system_clock::time_point dst;
        spFromJson(j, dst);
        auto diff = duration_cast<milliseconds>(now - dst).count();
        // 精度在毫秒级
        CHECK(std::abs(diff) < 2);
    }

    TEST_CASE("spToJson / spFromJson std::chrono::duration") {
        using namespace std::chrono;
        milliseconds src(1500);
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::Int);

        milliseconds dst(0);
        spFromJson(j, dst);
        CHECK(dst.count() == doctest::Approx(1500).epsilon(0.01));
    }

    TEST_CASE("spToJson / spFromJson std::tuple") {
        std::tuple<int, std::string, f64> src = {42, "hello", 3.14};
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::Array);
        CHECK(j.arrVal.size() == 3);
        CHECK(j.arrVal[0].iVal == 42);
        CHECK(j.arrVal[1].strVal == "hello");

        std::tuple<int, std::string, f64> dst;
        spFromJson(j, dst);
        CHECK(std::get<0>(dst) == 42);
        CHECK(std::get<1>(dst) == "hello");
        CHECK(std::get<2>(dst) == doctest::Approx(3.14));
    }

    TEST_CASE("spToJson / spFromJson std::variant") {
        std::variant<int, std::string> src = std::string("hello");
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::Object);
        CHECK(j.has_key("index"));
        CHECK(j.has_key("value"));
        CHECK(j["index"].iVal == 1);
        CHECK(j["value"].strVal == "hello");

        std::variant<int, std::string> dst;
        spFromJson(j, dst);
        CHECK(std::holds_alternative<std::string>(dst));
        CHECK(std::get<std::string>(dst) == "hello");
    }

    TEST_CASE("spToJson / spFromJson 指针") {
        int* src = new int(42);
        JsonVal j;
        spToJson(src, j);
        CHECK(j.iVal == 42);

        int* dst = nullptr;
        spFromJson(j, dst);
        CHECK(dst != nullptr);
        CHECK(*dst == 42);
        delete dst;
        delete src;
    }

    TEST_CASE("spToJson / spFromJson 空指针") {
        int* src = nullptr;
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::Null);

        int* dst = nullptr;
        spFromJson(j, dst);
        CHECK(dst == nullptr);
    }

    TEST_CASE("spToJson / spFromJson Sptr") {
        auto src = std::make_shared<int>(99);
        JsonVal j;
        spToJson(src, j);
        CHECK(j.iVal == 99);

        Sptr<int> dst;
        spFromJson(j, dst);
        CHECK(dst != nullptr);
        CHECK(*dst == 99);
    }

    TEST_CASE("spToJson / spFromJson Uptr") {
        auto src = std::make_unique<int>(77);
        JsonVal j;
        spToJson(src, j);
        CHECK(j.iVal == 77);

        Uptr<int> dst;
        spFromJson(j, dst);
        CHECK(dst != nullptr);
        CHECK(*dst == 77);
    }

    TEST_CASE("spToJson / spFromJson std::bitset") {
        std::bitset<8> src("10101010");
        JsonVal j;
        spToJson(src, j);
        CHECK(j.type == JsonVal::String);

        std::bitset<8> dst;
        spFromJson(j, dst);
        CHECK(dst.to_string() == "10101010");
    }
}

TEST_SUITE("JSON 自定义类型序列化") {

    TEST_CASE("AllBasicTypes toJson / fromJson") {
        AllBasicTypes src;
        src.b = true;
        src.i32_v = 42;
        src.f = 3.14f;
        src.c = 'X';

        JsonVal j;
        src.toJson(j);
        std::string jsonStr = j.dump(2);
        std::cout << "AllBasicTypes JSON:\n" << jsonStr << std::endl;

        CHECK(j.type == JsonVal::Object);
        CHECK(j.has_key("b"));
        CHECK(j.has_key("i32_v"));
        CHECK(j.has_key("f"));
        CHECK(j.has_key("c"));
        CHECK(j["b"].bVal == true);
        CHECK(j["i32_v"].iVal == 42);
        CHECK(j["f"].fVal == doctest::Approx(3.14f));
        CHECK(j["c"].strVal == "X");

        AllBasicTypes dst;
        dst.fromJson(j);
        CHECK(dst.b == true);
        CHECK(dst.i32_v == 42);
        CHECK(dst.f == doctest::Approx(3.14f));
        CHECK(dst.c == 'X');
    }

    TEST_CASE("AllBasicTypes toJson 默认值") {
        AllBasicTypes src;
        JsonVal j;
        src.toJson(j);

        CHECK(j["b"].bVal == false);
        CHECK(j["i8_v"].iVal == 0);
        CHECK(j["f"].fVal == doctest::Approx(0.0));
    }

    TEST_CASE("Device toJson / fromJson") {
        Device src;
        src.deviceId = "dev-001";
        src.manufacturer = "ACME Corp";

        JsonVal j;
        src.toJson(j);
        std::string jsonStr = j.dump(2);
        std::cout << "Device JSON:\n" << jsonStr << std::endl;

        CHECK(j["deviceId"].strVal == "dev-001");
        CHECK(j["manufacturer"].strVal == "ACME Corp");

        Device dst;
        dst.fromJson(j);
        CHECK(dst.deviceId == "dev-001");
        CHECK(dst.manufacturer == "ACME Corp");
    }

    TEST_CASE("TemplateContainer toJson / fromJson") {
        TemplateContainer src;
        src.s = "hello";
        src.vec = {1, 2, 3};
        src.intStringMap[1] = "one";
        src.intStringMap[2] = "two";

        JsonVal j;
        src.toJson(j);
        std::string jsonStr = j.dump(2);
        std::cout << "TemplateContainer JSON:\n" << jsonStr << std::endl;

        CHECK(j["s"].strVal == "hello");
        CHECK(j["vec"].type == JsonVal::Array);
        CHECK(j["vec"].arrVal.size() == 3);

        TemplateContainer dst;
        dst.fromJson(j);
        CHECK(dst.s == "hello");
        CHECK(dst.vec.size() == 3);
        CHECK(dst.vec[0] == 1);
        CHECK(dst.vec[2] == 3);
        CHECK(dst.intStringMap.size() == 2);
        CHECK(dst.intStringMap[1] == "one");
        CHECK(dst.intStringMap[2] == "two");
    }

    TEST_CASE("Child 继承 toJson / fromJson") {
        Child src;
        src.b = true;
        src.i32_v = 100;
        src.child_field = 200;

        JsonVal j;
        src.toJson(j);
        std::string jsonStr = j.dump(2);
        std::cout << "Child JSON:\n" << jsonStr << std::endl;

        CHECK(j["b"].bVal == true);
        CHECK(j["i32_v"].iVal == 100);
        CHECK(j["child_field"].iVal == 200);

        Child dst;
        dst.fromJson(j);
        CHECK(dst.b == true);
        CHECK(dst.i32_v == 100);
        CHECK(dst.child_field == 200);
    }

    TEST_CASE("AllBasicTypes JSON 往返守恒") {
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

        JsonVal j;
        src.toJson(j);

        AllBasicTypes dst;
        dst.fromJson(j);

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

    TEST_CASE("Device 空对象 JSON 往返") {
        Device src;
        JsonVal j;
        src.toJson(j);

        std::string jsonStr = j.dump();
        std::cout << "Empty Device JSON: " << jsonStr << std::endl;

        Device dst;
        dst.fromJson(j);
        CHECK(dst.deviceId == src.deviceId);
        CHECK(dst.manufacturer == src.manufacturer);
    }
}

TEST_SUITE("JSON 异常与边界") {

    TEST_CASE("fromJson 缺失 key 应保持默认值") {
        // 构造一个只包含部分 key 的 JSON
        AllBasicTypes dst;
        dst.b = true;
        dst.i32_v = 999;
        dst.f = 99.9f;

        JsonVal partial;
        partial.type = JsonVal::Object;
        partial["i32_v"] = JsonVal{42};  // 只设置 i32_v

        dst.fromJson(partial);
        CHECK(dst.i32_v == 42);       // 被更新
        CHECK(dst.b == true);         // 保持原值
        CHECK(dst.f == doctest::Approx(99.9f));  // 保持原值
    }

    TEST_CASE("spToJson 浮点数特殊值") {
        JsonVal j;
        spToJson(std::numeric_limits<f64>::quiet_NaN(), j);
        CHECK(j.dump() == "null");

        spToJson(std::numeric_limits<f64>::infinity(), j);
        CHECK(j.dump() == "1e999");

        spToJson(-std::numeric_limits<f64>::infinity(), j);
        CHECK(j.dump() == "-1e999");
    }

    TEST_CASE("JSON 解析：嵌套过深抛异常") {
        std::string deep;
        deep.reserve(1200);
        for (int i = 0; i < 600; ++i) deep += '[';
        deep += "1";
        for (int i = 0; i < 600; ++i) deep += ']';
        CHECK_THROWS_AS(JsonVal::parse(deep), SpDataError);
    }

    TEST_CASE("JSON 解析：合理嵌套可正常解析") {
        std::string ok;
        ok.reserve(220);
        for (int i = 0; i < 100; ++i) ok += '[';
        ok += "1";
        for (int i = 0; i < 100; ++i) ok += ']';
        CHECK_NOTHROW(JsonVal::parse(ok));
    }
}