#include "test_common.hpp"

TEST_SUITE("Strings") {

TEST_CASE("basic string serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::string hello = "Hello,World!";
    out << hello;

    std::string result;
    in >> result;

    CHECK(hello == result);
}

TEST_CASE("empty string serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::string empty = "";
    out << empty;

    std::string result = "non-empty";
    in >> result;

    CHECK(result.empty());
}

TEST_CASE("unicode string serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::string unicode = "Hello, 世界! Привет!";
    out << unicode;

    std::string result;
    in >> result;

    CHECK(unicode == result);
}

TEST_CASE("large string serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::string large(10000, 'A');
    for (size_t i = 0; i < large.size(); ++i) {
        large[i] = static_cast<char>('A' + (i % 26));
    }
    out << large;

    std::string result;
    in >> result;

    CHECK(large == result);
}

TEST_CASE("wstring serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::wstring hello = L"Hello,WideWorld!";
    out << hello;

    std::wstring result;
    in >> result;

    CHECK(hello == result);
}

TEST_CASE("u16string serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::u16string hello = u"Hello,U16!";
    out << hello;

    std::u16string result;
    in >> result;

    CHECK(hello == result);
}

TEST_CASE("u32string serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::basic_string<char32_t> hello = U"Hello,U32!";
    out << hello;

    std::basic_string<char32_t> result;
    in >> result;

    CHECK(hello == result);
}

TEST_CASE("string with null characters") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::string withNull = std::string("AB\0CD\0EF", 7);
    out << withNull;

    std::string result;
    in >> result;

    CHECK(withNull == result);
}

TEST_CASE("mixed string sizes roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::string s1 = "short";
    std::string s2 = "";
    std::string s3 = std::string(500, 'B');
    out << s1 << s2 << s3;

    std::string r1, r2, r3;
    in >> r1 >> r2 >> r3;

    CHECK(s1 == r1);
    CHECK(r2.empty());
    CHECK(s3 == r3);
}

} // TEST_SUITE("Strings")