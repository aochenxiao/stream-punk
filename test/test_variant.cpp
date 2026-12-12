#include "test_common.hpp"
#include <cmath>
#include <variant>

TEST_SUITE("Variant") {

using TestVariant = std::variant<int, std::string, double>;

TEST_CASE("variant int type") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    TestVariant v = 42;
    out << v;

    TestVariant result;
    in >> result;

    CHECK(v.index() == result.index());
    CHECK(std::get<int>(v) == std::get<int>(result));
}

TEST_CASE("variant string type") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    TestVariant v = "variant_test";
    out << v;

    TestVariant result;
    in >> result;

    CHECK(v.index() == result.index());
    CHECK(std::get<std::string>(v) == std::get<std::string>(result));
}

TEST_CASE("variant double type") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    TestVariant v = 3.14159265;
    out << v;

    TestVariant result;
    in >> result;

    CHECK(v.index() == result.index());
    double tolerance = 0.000001;
    CHECK(std::abs(std::get<double>(v) - std::get<double>(result)) < tolerance);
}

TEST_CASE("variant invalid index") {
    std::stringstream bad_ss;
    bad_ss << "999";

    TestVariant v;
    I i(bad_ss);

    CHECK_THROWS_AS(i >> v, const std::runtime_error&);
}

TEST_CASE("variant move semantics") {
    using Var2 = std::variant<int, std::string>;

    Var2 source = "text";
    std::stringstream ss;
    O out{ ss };
    out << source;

    CHECK(source.index() == 1);

    Var2 result;
    I in{ ss };
    in >> result;

    CHECK(source.index() == result.index());
    CHECK(std::get<std::string>(source) == std::get<std::string>(result));
}

TEST_CASE("variant with bool") {
    using BoolVar = std::variant<int, bool, std::string>;
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    BoolVar v = true;
    out << v;

    BoolVar result;
    in >> result;

    CHECK(result.index() == 1);
    CHECK(std::get<bool>(result) == true);
}

TEST_CASE("variant multiple types roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    TestVariant v1 = 42;
    TestVariant v2 = std::string("hello");
    TestVariant v3 = 3.14;
    out << v1 << v2 << v3;

    TestVariant r1, r2, r3;
    in >> r1 >> r2 >> r3;

    CHECK(r1.index() == 0);
    CHECK(std::get<int>(r1) == 42);
    CHECK(r2.index() == 1);
    CHECK(std::get<std::string>(r2) == "hello");
    CHECK(r3.index() == 2);
    CHECK(std::abs(std::get<double>(r3) - 3.14) < 0.001);
}

} // TEST_SUITE("Variant")