#include "test_common.hpp"

using namespace std;

TEST_SUITE("Deep Copy") {

TEST_CASE("deep copy primitives") {
    DeepCopier dc;

    u8 a = 10, a_copy;
    deepCopy(dc, a_copy, a);
    CHECK(a_copy == 10);

    f64 b = 3.14159, b_copy;
    deepCopy(dc, b_copy, b);
    CHECK(compare_floating(b_copy, 3.14159));
}

TEST_CASE("deep copy containers") {
    DeepCopier dc;

    vector<u32> nums = { 1, 2, 3, 4 };
    vector<u32> nums_copy;
    deepCopy(dc, nums_copy, nums);
    CHECK(nums_copy.size() == 4);
    CHECK(nums_copy[0] == 1);
    CHECK(nums_copy[3] == 4);

    list<string> strings = { "one", "two" };
    list<string> strings_copy;
    deepCopy(dc, strings_copy, strings);
    CHECK(strings_copy.size() == 2);
    CHECK(strings_copy.front() == "one");

    map<string, u16> kv = { {"a", 1}, {"b", 2} };
    map<string, u16> kv_copy;
    deepCopy(dc, kv_copy, kv);
    CHECK(kv_copy.size() == 2);
    CHECK(kv_copy.at("a") == 1);
}

TEST_CASE("deep copy smart pointers") {
    DeepCopier dc;

    auto sptr_orig = make_shared<u32>(42);
    shared_ptr<u32> sptr_copy;
    deepCopy(dc, sptr_copy, sptr_orig);
    CHECK(sptr_copy != nullptr);
    CHECK(*sptr_copy == 42);

    auto uptr_orig = make_unique<f64>(2.718);
    unique_ptr<f64> uptr_copy;
    deepCopy(dc, uptr_copy, uptr_orig);
    CHECK(uptr_copy != nullptr);
    CHECK(compare_floating(*uptr_copy, 2.718));
}

TEST_CASE("deep copy self assignment") {
    DeepCopier dc;

    auto self_ptr = make_shared<i32>(100);
    deepCopy(dc, self_ptr, self_ptr);
    CHECK(*self_ptr == 100);
}

TEST_CASE("deep copy null pointers") {
    DeepCopier dc;

    shared_ptr<f64> null_sptr;
    shared_ptr<f64> null_copy;
    deepCopy(dc, null_copy, null_sptr);
    CHECK(null_copy == nullptr);

    vector<u8> empty_vec;
    vector<u8> empty_copy;
    deepCopy(dc, empty_copy, empty_vec);
    CHECK(empty_copy.size() == 0);
}

TEST_CASE("deep copier state") {
    DeepCopier dc;

    auto ptr1 = make_shared<u32>(10);
    auto ptr2 = make_shared<u32>(20);

    shared_ptr<u32> copy1;
    deepCopy(dc, copy1, ptr1);
    CHECK(*copy1 == 10);

    shared_ptr<u32> copy1a;
    deepCopy(dc, copy1a, ptr1);
    CHECK(copy1.get() == copy1a.get());

    shared_ptr<u32> copy2;
    deepCopy(dc, copy2, ptr2);
    CHECK(*copy2 == 20);
    CHECK(copy1.get() != copy2.get());

    dc.clear();
    shared_ptr<u32> copy1b;
    deepCopy(dc, copy1b, ptr1);
    CHECK(copy1.get() != copy1b.get());
}

TEST_CASE("deep copy basic types comprehensive") {
    DeepCopier dc;

    u8 srcU8 = 42;
    i32 srcI32 = -123;
    f64 srcF64 = 3.14159;
    std::string srcStr = "Hello, DeepCopy!";
    bl srcBool = true;

    u8 dstU8;
    i32 dstI32;
    f64 dstF64;
    std::string dstStr;
    bl dstBool;

    deepCopy(dc, dstU8, srcU8);
    deepCopy(dc, dstI32, srcI32);
    deepCopy(dc, dstF64, srcF64);
    deepCopy(dc, dstStr, srcStr);
    deepCopy(dc, dstBool, srcBool);

    CHECK(srcU8 == dstU8);
    CHECK(srcI32 == dstI32);
    CHECK(dstF64 == srcF64);
    CHECK(srcStr == dstStr);
    CHECK(dstBool);
}

TEST_CASE("deep copy containers comprehensive") {
    DeepCopier dc;

    std::vector<int> srcVec = { 1, 2, 3, 4, 5 };
    std::list<std::string> srcList = { "apple", "banana", "cherry" };
    std::map<int, std::string> srcMap = { {1, "one"}, {2, "two"}, {3, "three"} };

    std::vector<int> dstVec;
    std::list<std::string> dstList;
    std::map<int, std::string> dstMap;

    deepCopy(dc, dstVec, srcVec);
    deepCopy(dc, dstList, srcList);
    deepCopy(dc, dstMap, srcMap);

    CHECK(srcVec.size() == dstVec.size());
    for (size_t i = 0; i < srcVec.size(); ++i) {
        CHECK(srcVec[i] == dstVec[i]);
    }

    CHECK(srcList.size() == dstList.size());
    auto srcIt = srcList.begin();
    auto dstIt = dstList.begin();
    while (srcIt != srcList.end()) {
        CHECK(*srcIt == *dstIt);
        ++srcIt;
        ++dstIt;
    }

    CHECK(srcMap.size() == dstMap.size());
}

} // TEST_SUITE("Deep Copy")