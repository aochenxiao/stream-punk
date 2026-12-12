#include "test_common.hpp"
#include <deque>
#include <list>
#include <set>
#include <unordered_set>
#include <forward_list>
#include <map>
#include <unordered_map>
#include <bitset>

TEST_SUITE("Containers") {

TEST_CASE("vector 基础类型") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::vector<u8> testU8 = { 10, 20, 30, 40, 50 };
    std::vector<i64> testI64 = { -100, 0, 100 };
    std::vector<std::string> testStr = { "hello", "world", "stream-punk" };

    out << testU8 << testI64 << testStr;

    std::vector<u8> resU8;
    std::vector<i64> resI64;
    std::vector<std::string> resStr;
    in >> resU8 >> resI64 >> resStr;

    CHECK(testU8 == resU8);
    CHECK(testI64 == resI64);
    CHECK(testStr == resStr);
}

TEST_CASE("vector 空容器") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::vector<f32> emptyVec;
    out << emptyVec;

    std::vector<f32> resVec = { 1.0f, 2.0f, 3.0f };
    in >> resVec;

    CHECK(resVec.empty());
}

TEST_CASE("deque 序列化") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::deque<f32> testDeque = { 1.1f, 2.2f, 3.3f };
    out << testDeque;

    std::deque<f32> resDeque;
    in >> resDeque;

    REQUIRE(testDeque.size() == resDeque.size());
    for (size_t k = 0; k < testDeque.size(); ++k) {
        CHECK(compare_floating(testDeque[k], resDeque[k]));
    }

    ss.str("");
    ss.clear();

    std::deque<std::string> testStrDeque = { "a", "bc", "def" };
    out << testStrDeque;

    std::deque<std::string> resStrDeque;
    in >> resStrDeque;

    CHECK(testStrDeque == resStrDeque);
}

TEST_CASE("list 序列化") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::list<u16> testList = { 1, 2, 3, 4, 5555 };
    out << testList;

    std::list<u16> resList;
    in >> resList;

    CHECK(testList == resList);

    ss.str("");
    ss.clear();

    std::list<std::string> testStrList = { "one", "two", "three" };
    out << testStrList;

    std::list<std::string> resStrList;
    in >> resStrList;

    CHECK(testStrList == resStrList);
}

TEST_CASE("set 序列化") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::set<u32> testSet = { 10, 20, 30, 40 };
    out << testSet;

    std::set<u32> resSet;
    in >> resSet;

    CHECK(testSet == resSet);

    ss.str("");
    ss.clear();

    std::set<i32> testSet2 = { -5, 0, 5 };
    out << testSet2;

    std::set<i32> resSet2;
    in >> resSet2;

    CHECK(testSet2 == resSet2);
}

TEST_CASE("unordered_set 序列化") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::unordered_set<u32> testUSet = { 100, 200, 300 };
    out << testUSet;

    std::unordered_set<u32> resUSet;
    in >> resUSet;

    CHECK(testUSet == resUSet);

    ss.str("");
    ss.clear();

    std::unordered_set<i16> testUSet2 = { -1, 0, 1, 2 };
    out << testUSet2;

    std::unordered_set<i16> resUSet2;
    in >> resUSet2;

    CHECK(testUSet2 == resUSet2);
}

TEST_CASE("forward_list 序列化") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::forward_list<f64> testFList = { 1.5, 2.5, 3.5 };
    out << testFList;

    std::forward_list<f64> resFList;
    in >> resFList;

    auto fit1 = testFList.begin();
    auto fit2 = resFList.begin();
    for (; fit1 != testFList.end() && fit2 != resFList.end(); ++fit1, ++fit2) {
        CHECK(compare_floating(*fit1, *fit2));
    }

    ss.str("");
    ss.clear();

    std::forward_list<u8> testU8FList = { 'x', 'y', 'z' };
    out << testU8FList;

    std::forward_list<u8> resU8FList;
    in >> resU8FList;

    auto u8it1 = testU8FList.begin();
    auto u8it2 = resU8FList.begin();
    for (; u8it1 != testU8FList.end() && u8it2 != resU8FList.end(); ++u8it1, ++u8it2) {
        CHECK(*u8it1 == *u8it2);
    }
}

TEST_CASE("map 序列化") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::map<i32, std::string> testMap = {
        {1, "one"}, {2, "two"}, {3, "three"}
    };
    out << testMap;

    std::map<i32, std::string> resMap;
    in >> resMap;

    CHECK(testMap == resMap);

    ss.str("");
    ss.clear();

    std::map<std::string, f64> testMap2 = {
        {"pi", 3.14159}, {"e", 2.71828}
    };
    out << testMap2;

    std::map<std::string, f64> resMap2;
    in >> resMap2;

    for (const auto& [k, v] : testMap2) {
        REQUIRE(resMap2.count(k) == 1);
        CHECK(compare_floating(v, resMap2[k]));
    }
}

TEST_CASE("unordered_map 序列化") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::unordered_map<u32, bl> testUMap = {
        {1, true}, {2, false}, {3, true}
    };
    out << testUMap;

    std::unordered_map<u32, bl> resUMap;
    in >> resUMap;

    CHECK(testUMap == resUMap);

    ss.str("");
    ss.clear();

    std::unordered_map<i32, i32> testUMap2 = {
        {10, 100}, {20, 200}, {30, 300}
    };
    out << testUMap2;

    std::unordered_map<i32, i32> resUMap2;
    in >> resUMap2;

    CHECK(testUMap2 == resUMap2);
}

TEST_CASE("bitset 序列化") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    // bitset<16> → (16+7)/8 = 2 字节
    std::bitset<16> testBits(0xAA55);
    out << testBits;

    CHECK(ss.str().size() == (16 + 7) / 8);

    std::bitset<16> resBits;
    in >> resBits;

    CHECK(testBits == resBits);

    ss.str("");
    ss.clear();

    // bitset<8> → (8+7)/8 = 1 字节
    std::bitset<8> testBits2(0x42);
    out << testBits2;

    CHECK(ss.str().size() == (8 + 7) / 8);

    std::bitset<8> resBits2;
    in >> resBits2;

    CHECK(testBits2 == resBits2);

    ss.str("");
    ss.clear();

    // bitset<63> → (63+7)/8 = 8 字节
    std::bitset<63> testBits3;
    testBits3.set(0);
    testBits3.set(62);
    out << testBits3;

    CHECK(ss.str().size() == (63 + 7) / 8);

    std::bitset<63> resBits3;
    in >> resBits3;

    CHECK(testBits3 == resBits3);

    ss.str("");
    ss.clear();

    // bitset<31> → (31+7)/8 = 4 字节
    std::bitset<31> testBits4;
    testBits4.set(0);
    testBits4.set(30);
    out << testBits4;

    CHECK(ss.str().size() == (31 + 7) / 8);

    std::bitset<31> resBits4;
    in >> resBits4;

    CHECK(testBits4 == resBits4);

    ss.str("");
    ss.clear();

    // bitset<21> → (21+7)/8 = 3 字节
    std::bitset<21> testBits5;
    testBits5.set(0);
    testBits5.set(20);
    out << testBits5;

    CHECK(ss.str().size() == (21 + 7) / 8);

    std::bitset<21> resBits5;
    in >> resBits5;

    CHECK(testBits5 == resBits5);
}

TEST_CASE("空容器一次性往返") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::vector<u8> emptyVec;
    std::deque<i32> emptyDeque;
    std::list<f64> emptyList;
    std::set<std::string> emptySet;
    std::unordered_set<u16> emptyUSet;
    std::forward_list<char> emptyFList;
    std::map<i32, bl> emptyMap;
    std::unordered_map<std::string, f32> emptyUMap;

    out << emptyVec << emptyDeque << emptyList << emptySet
        << emptyUSet << emptyFList << emptyMap << emptyUMap;

    std::vector<u8> rVec; std::deque<i32> rDeque; std::list<f64> rList;
    std::set<std::string> rSet; std::unordered_set<u16> rUSet;
    std::forward_list<char> rFList; std::map<i32, bl> rMap;
    std::unordered_map<std::string, f32> rUMap;

    in >> rVec >> rDeque >> rList >> rSet >> rUSet >> rFList >> rMap >> rUMap;

    CHECK(rVec.empty());
    CHECK(rDeque.empty());
    CHECK(rList.empty());
    CHECK(rSet.empty());
    CHECK(rUSet.empty());
    CHECK(rMap.empty());
    CHECK(rUMap.empty());
}

TEST_CASE("嵌套 vector 容器") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::vector<std::vector<i32>> nestedVec = {
        {1, 2, 3}, {4, 5}, {6, 7, 8, 9}, {}
    };
    out << nestedVec;

    std::vector<std::vector<i32>> resNestedVec;
    in >> resNestedVec;

    CHECK(nestedVec == resNestedVec);
}

// ============================================================
// 反序列化边界：长度校验
// ============================================================

TEST_CASE("反序列化边界：std::array 长度不匹配抛异常") {
    std::stringstream ss;
    O out{ ss };
    std::vector<u32> src(4, 7u);   // 流里写 4 个元素
    out << src;

    std::array<u32, 3> dst{};
    I in{ ss };
    CHECK_THROWS_AS(in >> dst, SpDataError);
}

TEST_CASE("反序列化边界：std::array 长度匹配可正常读取") {
    std::stringstream ss;
    O out{ ss };
    std::array<u32, 4> src{1u, 2u, 3u, 4u};
    out << src;

    std::array<u32, 4> dst{};
    I in{ ss };
    in >> dst;
    CHECK(dst == src);
}

TEST_CASE("反序列化边界：vector 长度超限抛异常") {
    std::stringstream ss;
    O out{ ss };
    out << static_cast<Sz>(1000);   // 伪造一个超大长度

    I in{ ss };
    in.maxContainerBytes = 100;     // 只允许 100 字节（u32 最多 25 个）
    std::vector<u32> dst;
    CHECK_THROWS_AS(in >> dst, SpDataError);
}

TEST_CASE("反序列化边界：string 长度超限抛异常") {
    std::stringstream ss;
    O out{ ss };
    out << std::string(200, 'a');

    I in{ ss };
    in.maxContainerBytes = 100;
    std::string dst;
    CHECK_THROWS_AS(in >> dst, SpDataError);
}

TEST_CASE("反序列化边界：deque/map 长度超限抛异常") {
    {
        std::stringstream ss;
        O out{ ss };
        out << static_cast<Sz>(1000);
        I in{ ss };
        in.maxContainerBytes = 100;
        std::deque<u32> dst;
        CHECK_THROWS_AS(in >> dst, SpDataError);
    }
    {
        std::stringstream ss;
        O out{ ss };
        out << static_cast<Sz>(1000);
        I in{ ss };
        in.maxContainerBytes = 100;
        std::map<u32, u32> dst;
        CHECK_THROWS_AS(in >> dst, SpDataError);
    }
}

TEST_CASE("反序列化边界：默认上限不影响正常数据") {
    std::stringstream ss;
    O out{ ss };
    std::vector<u32> src(10000, 42u);
    out << src;

    I in{ ss };
    std::vector<u32> dst;
    in >> dst;
    CHECK(dst == src);
}

} // TEST_SUITE("Containers")