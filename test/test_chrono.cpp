#include "test_common.hpp"
#include <chrono>

TEST_SUITE("Chrono") {

TEST_CASE("StreamPunkTime basic") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    StreamPunkTime src;
    src.set(std::chrono::seconds(1000000));
    out << src;

    StreamPunkTime dest;
    in >> dest;

    CHECK(src.sec == dest.sec);
    CHECK(src.attoSec == dest.attoSec);
}

TEST_CASE("StreamPunkTime zero") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    StreamPunkTime src;
    src.set(std::chrono::seconds(0));
    out << src;

    StreamPunkTime dest;
    in >> dest;

    CHECK(dest.sec == 0);
    CHECK(dest.attoSec == 0);
}

TEST_CASE("duration seconds roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto src = std::chrono::seconds(5);
    out << src;

    std::chrono::seconds dest{0};
    in >> dest;

    CHECK(src == dest);
}

TEST_CASE("duration milliseconds roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto src = std::chrono::milliseconds(100);
    out << src;

    std::chrono::milliseconds dest{0};
    in >> dest;

    CHECK(src == dest);
}

TEST_CASE("duration microseconds roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto src = std::chrono::microseconds(123456);
    out << src;

    std::chrono::microseconds dest{0};
    in >> dest;

    CHECK(src == dest);
}

TEST_CASE("duration nanoseconds roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto src = std::chrono::nanoseconds(999999999);
    out << src;

    std::chrono::nanoseconds dest{0};
    in >> dest;

    CHECK(src == dest);
}

TEST_CASE("time_point roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto now = std::chrono::system_clock::now();
    out << now;

    std::chrono::system_clock::time_point dest;
    in >> dest;

    auto diff = std::chrono::duration_cast<std::chrono::milliseconds>(now - dest).count();
    CHECK(std::abs(diff) < 2);
}

TEST_CASE("time_point zero") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::chrono::system_clock::time_point src{};
    out << src;

    std::chrono::system_clock::time_point dest = std::chrono::system_clock::now();
    in >> dest;

    CHECK(dest == src);
}

TEST_CASE("duration mixed types roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto sec = std::chrono::seconds(42);
    auto ms = std::chrono::milliseconds(123);
    out << sec << ms;

    std::chrono::seconds sec_dest{0};
    std::chrono::milliseconds ms_dest{0};
    in >> sec_dest >> ms_dest;

    CHECK(sec == sec_dest);
    CHECK(ms == ms_dest);
}

} // TEST_SUITE("Chrono")