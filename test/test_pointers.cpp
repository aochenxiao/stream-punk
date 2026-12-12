#include "test_common.hpp"

using namespace std;

TEST_SUITE("Pointers") {

TEST_CASE("shared_ptr basic") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto sptr1 = make_shared<u32>(42);
    out << sptr1;

    shared_ptr<u32> sptr1_in;
    in >> sptr1_in;

    CHECK(sptr1_in != nullptr);
    CHECK(*sptr1_in == 42);

    ss.str("");
    ss.clear();

    auto sptr2 = make_shared<f64>(3.14159);
    out << sptr2;

    shared_ptr<f64> sptr2_in;
    in >> sptr2_in;

    CHECK(sptr2_in != nullptr);
    CHECK(compare_floating(*sptr2_in, 3.14159));
}

TEST_CASE("shared_ptr null") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    shared_ptr<i32> nullSptr;
    out << nullSptr;

    shared_ptr<i32> resSptr = make_shared<i32>(10);
    in >> resSptr;

    CHECK(resSptr == nullptr);
}

TEST_CASE("shared_ptr vector") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto sptrVec = make_shared<vector<i32>>(vector<i32>{1, 2, 3, 4, 5});
    out << sptrVec;

    shared_ptr<vector<i32>> resSptrVec;
    in >> resSptrVec;

    CHECK(resSptrVec != nullptr);
    CHECK(*sptrVec == *resSptrVec);
}

TEST_CASE("unique_ptr basic") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto uptr1 = make_unique<u64>(999);
    out << uptr1;

    unique_ptr<u64> uptr1_in;
    in >> uptr1_in;

    CHECK(uptr1_in != nullptr);
    CHECK(*uptr1_in == 999);

    ss.str("");
    ss.clear();

    auto uptr2 = make_unique<f32>(2.5f);
    out << uptr2;

    unique_ptr<f32> uptr2_in;
    in >> uptr2_in;

    CHECK(uptr2_in != nullptr);
    CHECK(compare_floating(*uptr2_in, 2.5f));
}

TEST_CASE("unique_ptr null") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    unique_ptr<i32> nullUptr;
    out << nullUptr;

    unique_ptr<i32> resUptr = make_unique<i32>(10);
    in >> resUptr;

    CHECK(resUptr == nullptr);
}

TEST_CASE("unique_ptr string") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto uptrStr = make_unique<string>("unique_ptr test");
    out << uptrStr;

    unique_ptr<string> resUptrStr;
    in >> resUptrStr;

    CHECK(resUptrStr != nullptr);
    CHECK(*uptrStr == *resUptrStr);
}

TEST_CASE("weak_ptr basic") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto sptr = make_shared<u32>(77);
    weak_ptr<u32> wptr = sptr;
    out << wptr;

    weak_ptr<u32> wptr_in;
    in >> wptr_in;

    CHECK(!wptr_in.expired());
    auto lock_in = wptr_in.lock();
    CHECK(lock_in != nullptr);
    CHECK(*lock_in == 77);
}

TEST_CASE("raw pointer serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    u32 rawVal = 12345;
    u32* rawPtr = &rawVal;
    out << rawPtr;

    u32* resPtr = nullptr;
    in >> resPtr;

    CHECK(resPtr != nullptr);
    CHECK(*resPtr == rawVal);
}

TEST_CASE("shared_ptr shared ownership roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto sptr1 = make_shared<u32>(100);
    auto sptr2 = sptr1;
    out << sptr1 << sptr2;

    shared_ptr<u32> sptr1_in, sptr2_in;
    in >> sptr1_in >> sptr2_in;

    CHECK(sptr1_in != nullptr);
    CHECK(sptr2_in != nullptr);
    CHECK(*sptr1_in == 100);
    CHECK(*sptr2_in == 100);
}

TEST_CASE("shared_ptr with string content") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto sptrStr = make_shared<string>("shared string");
    out << sptrStr;

    shared_ptr<string> resSptrStr;
    in >> resSptrStr;

    CHECK(resSptrStr != nullptr);
    CHECK(*resSptrStr == "shared string");
}

TEST_CASE("null pointer consistency") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    shared_ptr<i32> nullSptr;
    unique_ptr<f64> nullUptr;
    weak_ptr<bl> nullWptr;

    out << nullSptr << nullUptr << nullWptr;

    shared_ptr<i32> resNullSptr = make_shared<i32>(1);
    unique_ptr<f64> resNullUptr = make_unique<f64>(3.14);
    weak_ptr<bl> resNullWptr;
    {
        auto tmp = make_shared<bl>(true);
        resNullWptr = tmp;
    }

    in >> resNullSptr >> resNullUptr >> resNullWptr;

    CHECK(resNullSptr == nullptr);
    CHECK(resNullUptr == nullptr);
    CHECK(resNullWptr.expired());
}

} // TEST_SUITE("Pointers")