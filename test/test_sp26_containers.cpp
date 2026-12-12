// stream-punk_for_cpp26 — 容器序列化测试
// 编译: g++-16 -std=c++26 -freflection
// 参照: e:\project\stream-punk\test\test_containers.cpp

#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <deque>
#include <list>
#include <set>
#include <unordered_set>
#include <forward_list>
#include <map>
#include <unordered_map>
#include <bitset>
#include <cmath>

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
// 测试用例
// ============================================================

void test_vector_basic() {
    std::cout << "=== vector 基础类型 ===\n";

    std::vector<u8> testU8 = { 10, 20, 30, 40, 50 };
    std::vector<i64> testI64 = { -100, 0, 100 };
    std::vector<std::string> testStr = { "hello", "world", "stream-punk" };

    std::stringstream ss;
    sp26::O o(ss);
    sp26::serialize(o, testU8);
    sp26::serialize(o, testI64);
    sp26::serialize(o, testStr);

    std::stringstream ss2(ss.str());
    sp26::I i(ss2);
    std::vector<u8> resU8;
    std::vector<i64> resI64;
    std::vector<std::string> resStr;
    sp26::deserialize(i, resU8);
    sp26::deserialize(i, resI64);
    sp26::deserialize(i, resStr);

    check(testU8 == resU8, "vector<u8>");
    check(testI64 == resI64, "vector<i64>");
    check(testStr == resStr, "vector<string>");

    std::cout << "\n";
}

void test_vector_empty() {
    std::cout << "=== vector 空容器 ===\n";

    std::vector<f32> emptyVec;
    auto data = sp26::to_binary(emptyVec);
    check(data.size() == 4, "empty vec size");

    std::vector<f32> resVec = { 1.0f, 2.0f, 3.0f };
    std::stringstream ss(data);
    sp26::I i(ss);
    sp26::deserialize(i, resVec);
    check(resVec.empty(), "empty vec round-trip");

    std::cout << "\n";
}

void test_deque() {
    std::cout << "=== deque 序列化 ===\n";

    // f32
    std::deque<f32> testDeque = { 1.1f, 2.2f, 3.3f };
    auto data = sp26::to_binary(testDeque);
    auto resDeque = sp26::from_binary<std::deque<f32>>(data);
    check(testDeque.size() == resDeque.size(), "deque<f32> size");
    for (size_t k = 0; k < testDeque.size(); ++k)
        check(compare_floating(testDeque[k], resDeque[k]), "deque<f32>[" + std::to_string(k) + "]");

    // string
    std::deque<std::string> testStrDeque = { "a", "bc", "def" };
    auto data2 = sp26::to_binary(testStrDeque);
    auto resStrDeque = sp26::from_binary<std::deque<std::string>>(data2);
    check(testStrDeque == resStrDeque, "deque<string>");

    std::cout << "\n";
}

void test_list() {
    std::cout << "=== list 序列化 ===\n";

    std::list<u16> testList = { 1, 2, 3, 4, 5555 };
    auto data = sp26::to_binary(testList);
    auto resList = sp26::from_binary<std::list<u16>>(data);
    check(testList == resList, "list<u16>");

    std::list<std::string> testStrList = { "one", "two", "three" };
    auto data2 = sp26::to_binary(testStrList);
    auto resStrList = sp26::from_binary<std::list<std::string>>(data2);
    check(testStrList == resStrList, "list<string>");

    std::cout << "\n";
}

void test_set() {
    std::cout << "=== set 序列化 ===\n";

    std::set<u32> testSet = { 10, 20, 30, 40 };
    auto data = sp26::to_binary(testSet);
    auto resSet = sp26::from_binary<std::set<u32>>(data);
    check(testSet == resSet, "set<u32>");

    std::set<i32> testSet2 = { -5, 0, 5 };
    auto data2 = sp26::to_binary(testSet2);
    auto resSet2 = sp26::from_binary<std::set<i32>>(data2);
    check(testSet2 == resSet2, "set<i32>");

    std::cout << "\n";
}

void test_unordered_set() {
    std::cout << "=== unordered_set 序列化 ===\n";

    std::unordered_set<u32> testUSet = { 100, 200, 300 };
    auto data = sp26::to_binary(testUSet);
    auto resUSet = sp26::from_binary<std::unordered_set<u32>>(data);
    check(testUSet == resUSet, "unordered_set<u32>");

    std::unordered_set<i16> testUSet2 = { -1, 0, 1, 2 };
    auto data2 = sp26::to_binary(testUSet2);
    auto resUSet2 = sp26::from_binary<std::unordered_set<i16>>(data2);
    check(testUSet2 == resUSet2, "unordered_set<i16>");

    std::cout << "\n";
}

void test_forward_list() {
    std::cout << "=== forward_list 序列化 ===\n";

    std::forward_list<f64> testFList = { 1.5, 2.5, 3.5 };
    auto data = sp26::to_binary(testFList);
    auto resFList = sp26::from_binary<std::forward_list<f64>>(data);

    auto fit1 = testFList.begin();
    auto fit2 = resFList.begin();
    int i = 0;
    for (; fit1 != testFList.end() && fit2 != resFList.end(); ++fit1, ++fit2, ++i) {
        check(compare_floating(*fit1, *fit2), "forward_list<f64>[" + std::to_string(i) + "]");
    }

    std::forward_list<u8> testU8FList = { 'x', 'y', 'z' };
    auto data2 = sp26::to_binary(testU8FList);
    auto resU8FList = sp26::from_binary<std::forward_list<u8>>(data2);

    auto u8it1 = testU8FList.begin();
    auto u8it2 = resU8FList.begin();
    i = 0;
    for (; u8it1 != testU8FList.end() && u8it2 != resU8FList.end(); ++u8it1, ++u8it2, ++i) {
        check(*u8it1 == *u8it2, "forward_list<u8>[" + std::to_string(i) + "]");
    }

    std::cout << "\n";
}

void test_map() {
    std::cout << "=== map 序列化 ===\n";

    std::map<i32, std::string> testMap = {
        {1, "one"}, {2, "two"}, {3, "three"}
    };
    auto data = sp26::to_binary(testMap);
    auto resMap = sp26::from_binary<std::map<i32, std::string>>(data);
    check(testMap == resMap, "map<i32,string>");

    std::map<std::string, f64> testMap2 = {
        {"pi", 3.14159}, {"e", 2.71828}
    };
    auto data2 = sp26::to_binary(testMap2);
    auto resMap2 = sp26::from_binary<std::map<std::string, f64>>(data2);
    for (const auto& [k, v] : testMap2) {
        check(resMap2.count(k) == 1, "map<string,f64> key " + k);
        check(compare_floating(v, resMap2[k]), "map<string,f64> value " + k);
    }

    std::cout << "\n";
}

void test_unordered_map() {
    std::cout << "=== unordered_map 序列化 ===\n";

    std::unordered_map<u32, bool> testUMap = {
        {1, true}, {2, false}, {3, true}
    };
    auto data = sp26::to_binary(testUMap);
    auto resUMap = sp26::from_binary<std::unordered_map<u32, bool>>(data);
    check(testUMap == resUMap, "unordered_map<u32,bool>");

    std::unordered_map<i32, i32> testUMap2 = {
        {10, 100}, {20, 200}, {30, 300}
    };
    auto data2 = sp26::to_binary(testUMap2);
    auto resUMap2 = sp26::from_binary<std::unordered_map<i32, i32>>(data2);
    check(testUMap2 == resUMap2, "unordered_map<i32,i32>");

    std::cout << "\n";
}

void test_bitset() {
    std::cout << "=== bitset 序列化 ===\n";

    // bitset<16>
    {
        std::bitset<16> testBits(0xAA55);
        auto data = sp26::to_binary(testBits);
        check(data.size() == (16 + 7) / 8, "bitset<16> size");
        auto resBits = sp26::from_binary<std::bitset<16>>(data);
        check(testBits == resBits, "bitset<16>");
    }

    // bitset<8>
    {
        std::bitset<8> testBits(0x42);
        auto data = sp26::to_binary(testBits);
        check(data.size() == (8 + 7) / 8, "bitset<8> size");
        auto resBits = sp26::from_binary<std::bitset<8>>(data);
        check(testBits == resBits, "bitset<8>");
    }

    // bitset<63>
    {
        std::bitset<63> testBits;
        testBits.set(0);
        testBits.set(62);
        auto data = sp26::to_binary(testBits);
        check(data.size() == (63 + 7) / 8, "bitset<63> size");
        auto resBits = sp26::from_binary<std::bitset<63>>(data);
        check(testBits == resBits, "bitset<63>");
    }

    // bitset<31>
    {
        std::bitset<31> testBits;
        testBits.set(0);
        testBits.set(30);
        auto data = sp26::to_binary(testBits);
        check(data.size() == (31 + 7) / 8, "bitset<31> size");
        auto resBits = sp26::from_binary<std::bitset<31>>(data);
        check(testBits == resBits, "bitset<31>");
    }

    // bitset<21>
    {
        std::bitset<21> testBits;
        testBits.set(0);
        testBits.set(20);
        auto data = sp26::to_binary(testBits);
        check(data.size() == (21 + 7) / 8, "bitset<21> size");
        auto resBits = sp26::from_binary<std::bitset<21>>(data);
        check(testBits == resBits, "bitset<21>");
    }

    // bitset<64>
    {
        std::bitset<64> testBits(0xDEADBEEFCAFEBABEULL);
        auto data = sp26::to_binary(testBits);
        check(data.size() == (64 + 7) / 8, "bitset<64> size");
        auto resBits = sp26::from_binary<std::bitset<64>>(data);
        check(testBits == resBits, "bitset<64>");
    }

    // bitset<1>
    {
        std::bitset<1> testBits;
        testBits.set(0);
        auto data = sp26::to_binary(testBits);
        check(data.size() == (1 + 7) / 8, "bitset<1> size");
        auto resBits = sp26::from_binary<std::bitset<1>>(data);
        check(testBits == resBits, "bitset<1>");
    }

    // bitset<256>
    {
        std::bitset<256> testBits;
        testBits.set(0);
        testBits.set(255);
        auto data = sp26::to_binary(testBits);
        check(data.size() == (256 + 7) / 8, "bitset<256> size");
        auto resBits = sp26::from_binary<std::bitset<256>>(data);
        check(testBits == resBits, "bitset<256>");
    }

    std::cout << "\n";
}

void test_empty_containers() {
    std::cout << "=== 空容器一次性往返 ===\n";

    std::stringstream ss;
    sp26::O o(ss);

    std::vector<u8> emptyVec;
    std::deque<i32> emptyDeque;
    std::list<f64> emptyList;
    std::set<std::string> emptySet;
    std::unordered_set<u16> emptyUSet;
    std::forward_list<char> emptyFList;
    std::map<i32, bool> emptyMap;
    std::unordered_map<std::string, f32> emptyUMap;

    sp26::serialize(o, emptyVec);
    sp26::serialize(o, emptyDeque);
    sp26::serialize(o, emptyList);
    sp26::serialize(o, emptySet);
    sp26::serialize(o, emptyUSet);
    sp26::serialize(o, emptyFList);
    sp26::serialize(o, emptyMap);
    sp26::serialize(o, emptyUMap);

    std::stringstream ss2(ss.str());
    sp26::I i(ss2);

    std::vector<u8> rVec; std::deque<i32> rDeque; std::list<f64> rList;
    std::set<std::string> rSet; std::unordered_set<u16> rUSet;
    std::forward_list<char> rFList; std::map<i32, bool> rMap;
    std::unordered_map<std::string, f32> rUMap;

    sp26::deserialize(i, rVec);
    sp26::deserialize(i, rDeque);
    sp26::deserialize(i, rList);
    sp26::deserialize(i, rSet);
    sp26::deserialize(i, rUSet);
    sp26::deserialize(i, rFList);
    sp26::deserialize(i, rMap);
    sp26::deserialize(i, rUMap);

    check(rVec.empty(), "empty vector");
    check(rDeque.empty(), "empty deque");
    check(rList.empty(), "empty list");
    check(rSet.empty(), "empty set");
    check(rUSet.empty(), "empty unordered_set");
    check(rMap.empty(), "empty map");
    check(rUMap.empty(), "empty unordered_map");

    std::cout << "\n";
}

void test_nested_vector() {
    std::cout << "=== 嵌套 vector 容器 ===\n";

    std::vector<std::vector<i32>> nestedVec = {
        {1, 2, 3}, {4, 5}, {6, 7, 8, 9}, {}
    };
    auto data = sp26::to_binary(nestedVec);
    auto resNestedVec = sp26::from_binary<std::vector<std::vector<i32>>>(data);
    check(nestedVec == resNestedVec, "nested vector<vector<i32>>");

    std::cout << "\n";
}

// ============================================================
// 主函数
// ============================================================

int main() {
    std::cout << "============================================\n";
    std::cout << "  stream-punk_for_cpp26 - 容器测试\n";
    std::cout << "============================================\n\n";

    test_vector_basic();
    test_vector_empty();
    test_deque();
    test_list();
    test_set();
    test_unordered_set();
    test_forward_list();
    test_map();
    test_unordered_map();
    test_bitset();
    test_empty_containers();
    test_nested_vector();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";

    return failed > 0 ? 1 : 0;
}