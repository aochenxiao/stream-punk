#include "test_common.hpp"
#include <array>
#include <span>

#define std_eq(v1, v2) std::equal(v1.begin(), v1.end(), v2.begin(), v2.end())

TEST_SUITE("Tuple") {

TEST_CASE("tuple basic serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    const auto original = std::make_tuple(42, 3.14, std::string("hello"), true);

    out << original;
    std::remove_cv_t<decltype(original)> deserialized =
        std::make_tuple(0, 0.0, "", false);
    in >> deserialized;

    const auto& [orig_i, orig_d, orig_s, orig_b] = original;
    const auto& [deser_i, deser_d, deser_s, deser_b] = deserialized;

    CHECK(orig_i == deser_i);
    CHECK(compare_floating(orig_d, deser_d));
    CHECK(orig_s == deser_s);
    CHECK(orig_b == deser_b);
}

TEST_CASE("tuple empty") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    const std::tuple<> original{};
    std::tuple<> deserialized{};

    const auto initial_stream_pos = ss.tellg();
    out << original;
    const auto after_serialize_pos = ss.tellg();

    ss.clear();
    ss.seekg(0, std::ios::beg);
    in >> deserialized;
    const auto after_deserialize_pos = ss.tellg();

    CHECK(initial_stream_pos == after_serialize_pos);
    CHECK(after_deserialize_pos == 0);
    CHECK(ss.good());
    CHECK(ss.str().empty());
}

TEST_CASE("tuple nested types") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    using NestedTuple = std::tuple<std::vector<int>, std::string, double>;
    NestedTuple original = std::make_tuple(
        std::vector<int>{1, 2, 3},
        std::string{"test"},
        5.5
    );

    out << original;

    NestedTuple deserialized;
    in >> deserialized;

    CHECK(std::get<0>(original) == std::get<0>(deserialized));
    CHECK(std::get<1>(original) == std::get<1>(deserialized));
    CHECK(compare_floating(std::get<2>(original), std::get<2>(deserialized)));
}

TEST_CASE("tuple single element") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    auto original = std::make_tuple(42);
    out << original;

    std::tuple<int> deserialized{0};
    in >> deserialized;

    CHECK(std::get<0>(original) == std::get<0>(deserialized));
}

TEST_CASE("span basic serialization") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    const i32 arr[] = { 10, 20, 30, 40 };
    std::span<const i32> sp(arr);
    std::string_view sv = "TestView";

    out << sp << sv;

    std::array<i32, 4> arr_in;
    in >> arr_in;
    CHECK(std_eq(sp, arr_in));

    std::string sv_in;
    in >> sv_in;
    CHECK(sv == sv_in);
}

TEST_CASE("span empty and single") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::span<const int> empty_sp;
    std::string_view empty_sv;

    out << empty_sp << empty_sv;

    Sz size1, size2;
    in >> size1 >> size2;
    CHECK(size1 == 0);
    CHECK(size2 == 0);
}

TEST_CASE("span with wide characters") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::wstring_view wsv = L"WideView";
    std::span<const wchar_t> wspan{ wsv.data(), wsv.size() };

    out << wsv << wspan;

    std::wstring wsv_in;
    std::vector<wchar_t> wspan_in;

    in >> wsv_in >> wspan_in;

    CHECK(wsv == wsv_in);
    CHECK(std_eq(wspan, wspan_in));
}

} // TEST_SUITE("Tuple")