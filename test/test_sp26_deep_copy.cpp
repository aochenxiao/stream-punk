// stream-punk_for_cpp26 — 深拷贝测试
// 编译: g++-16 -std=c++26 -freflection
// 参照: e:\project\stream-punk\test\test_deep_copy.cpp

#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <cmath>
#include <vector>
#include <list>
#include <map>
#include <memory>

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

void test_deep_copy_primitives() {
    std::cout << "=== deep copy primitives ===\n";

    sp26::DeepCopier dc;

    u8 a = 10, a_copy{};
    sp26::deepCopy(dc, a_copy, a);
    check(a_copy == 10, "u8");

    f64 b = 3.14159, b_copy{};
    sp26::deepCopy(dc, b_copy, b);
    check(compare_floating(b_copy, 3.14159), "f64");

    std::cout << "\n";
}

void test_deep_copy_containers() {
    std::cout << "=== deep copy containers ===\n";

    sp26::DeepCopier dc;

    std::vector<u32> nums = { 1, 2, 3, 4 };
    std::vector<u32> nums_copy;
    sp26::deepCopy(dc, nums_copy, nums);
    check(nums_copy.size() == 4, "vector size");
    check(nums_copy[0] == 1, "vector[0]");
    check(nums_copy[3] == 4, "vector[3]");

    std::list<std::string> strings = { "one", "two" };
    std::list<std::string> strings_copy;
    sp26::deepCopy(dc, strings_copy, strings);
    check(strings_copy.size() == 2, "list size");
    check(strings_copy.front() == "one", "list front");

    std::map<std::string, u16> kv = { {"a", 1}, {"b", 2} };
    std::map<std::string, u16> kv_copy;
    sp26::deepCopy(dc, kv_copy, kv);
    check(kv_copy.size() == 2, "map size");
    check(kv_copy.at("a") == 1, "map[a]");

    std::cout << "\n";
}

void test_deep_copy_smart_pointers() {
    std::cout << "=== deep copy smart pointers ===\n";

    sp26::DeepCopier dc;

    auto sptr_orig = std::make_shared<u32>(42);
    std::shared_ptr<u32> sptr_copy;
    sp26::deepCopy(dc, sptr_copy, sptr_orig);
    check(sptr_copy != nullptr, "shared_ptr not null");
    check(*sptr_copy == 42, "shared_ptr value");

    auto uptr_orig = std::make_unique<f64>(2.718);
    std::unique_ptr<f64> uptr_copy;
    sp26::deepCopy(dc, uptr_copy, uptr_orig);
    check(uptr_copy != nullptr, "unique_ptr not null");
    check(compare_floating(*uptr_copy, 2.718), "unique_ptr value");

    std::cout << "\n";
}

void test_deep_copy_self_assignment() {
    std::cout << "=== deep copy self assignment ===\n";

    sp26::DeepCopier dc;

    auto self_ptr = std::make_shared<i32>(100);
    sp26::deepCopy(dc, self_ptr, self_ptr);
    check(*self_ptr == 100, "self ptr unchanged");

    std::cout << "\n";
}

void test_deep_copy_null_pointers() {
    std::cout << "=== deep copy null pointers ===\n";

    sp26::DeepCopier dc;

    std::shared_ptr<f64> null_sptr;
    std::shared_ptr<f64> null_copy;
    sp26::deepCopy(dc, null_copy, null_sptr);
    check(null_copy == nullptr, "null shared_ptr");

    std::vector<u8> empty_vec;
    std::vector<u8> empty_copy;
    sp26::deepCopy(dc, empty_copy, empty_vec);
    check(empty_copy.size() == 0, "empty vector");

    std::cout << "\n";
}

void test_deep_copier_state() {
    std::cout << "=== deep copier state ===\n";

    sp26::DeepCopier dc;

    auto ptr1 = std::make_shared<u32>(10);
    auto ptr2 = std::make_shared<u32>(20);

    std::shared_ptr<u32> copy1;
    sp26::deepCopy(dc, copy1, ptr1);
    check(*copy1 == 10, "copy1 value");

    std::shared_ptr<u32> copy1a;
    sp26::deepCopy(dc, copy1a, ptr1);
    check(copy1.get() == copy1a.get(), "same source → same copy");

    std::shared_ptr<u32> copy2;
    sp26::deepCopy(dc, copy2, ptr2);
    check(*copy2 == 20, "copy2 value");
    check(copy1.get() != copy2.get(), "different source → different copy");

    dc.clear();
    std::shared_ptr<u32> copy1b;
    sp26::deepCopy(dc, copy1b, ptr1);
    check(copy1.get() != copy1b.get(), "after clear → new copy");

    std::cout << "\n";
}

void test_deep_copy_basic_types_comprehensive() {
    std::cout << "=== deep copy basic types comprehensive ===\n";

    sp26::DeepCopier dc;

    u8 srcU8 = 42;
    i32 srcI32 = -123;
    f64 srcF64 = 3.14159;
    std::string srcStr = "Hello, DeepCopy!";
    bool srcBool = true;

    u8 dstU8{};
    i32 dstI32{};
    f64 dstF64{};
    std::string dstStr;
    bool dstBool{};

    sp26::deepCopy(dc, dstU8, srcU8);
    sp26::deepCopy(dc, dstI32, srcI32);
    sp26::deepCopy(dc, dstF64, srcF64);
    sp26::deepCopy(dc, dstStr, srcStr);
    sp26::deepCopy(dc, dstBool, srcBool);

    check(srcU8 == dstU8, "u8");
    check(srcI32 == dstI32, "i32");
    check(dstF64 == srcF64, "f64");
    check(srcStr == dstStr, "string");
    check(dstBool, "bool");

    std::cout << "\n";
}

void test_deep_copy_containers_comprehensive() {
    std::cout << "=== deep copy containers comprehensive ===\n";

    sp26::DeepCopier dc;

    std::vector<int> srcVec = { 1, 2, 3, 4, 5 };
    std::list<std::string> srcList = { "apple", "banana", "cherry" };
    std::map<int, std::string> srcMap = { {1, "one"}, {2, "two"}, {3, "three"} };

    std::vector<int> dstVec;
    std::list<std::string> dstList;
    std::map<int, std::string> dstMap;

    sp26::deepCopy(dc, dstVec, srcVec);
    sp26::deepCopy(dc, dstList, srcList);
    sp26::deepCopy(dc, dstMap, srcMap);

    check(srcVec.size() == dstVec.size(), "vector size");
    for (size_t i = 0; i < srcVec.size(); ++i) {
        check(srcVec[i] == dstVec[i], "vector[" + std::to_string(i) + "]");
    }

    check(srcList.size() == dstList.size(), "list size");
    auto srcIt = srcList.begin();
    auto dstIt = dstList.begin();
    while (srcIt != srcList.end()) {
        check(*srcIt == *dstIt, "list element");
        ++srcIt;
        ++dstIt;
    }

    check(srcMap.size() == dstMap.size(), "map size");
    for (const auto& [k, v] : srcMap) {
        check(dstMap.count(k) == 1, "map key " + std::to_string(k));
        check(dstMap[k] == v, "map value " + std::to_string(k));
    }

    std::cout << "\n";
}

// ============================================================
// 主函数
// ============================================================

int main() {
    std::cout << "============================================\n";
    std::cout << "  stream-punk_for_cpp26 - 深拷贝测试\n";
    std::cout << "============================================\n\n";

    test_deep_copy_primitives();
    test_deep_copy_containers();
    test_deep_copy_smart_pointers();
    test_deep_copy_self_assignment();
    test_deep_copy_null_pointers();
    test_deep_copier_state();
    test_deep_copy_basic_types_comprehensive();
    test_deep_copy_containers_comprehensive();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";

    return failed > 0 ? 1 : 0;
}