#include "test_common.hpp"

using namespace detail;

TEST_SUITE("Template Reflection") {

TEST_CASE("TypeDesc basic types") {
    auto u8_desc = TypeDesc<u8>::v;
    CHECK(u8_desc.size() == 1);
    CHECK(u8_desc[0] == E_type::u8);

    auto f32_desc = TypeDesc<f32>::v;
    CHECK(f32_desc.size() == 1);
    CHECK(f32_desc[0] == E_type::f32);

    auto bl_desc = TypeDesc<bl>::v;
    CHECK(bl_desc.size() == 1);
    CHECK(bl_desc[0] == E_type::bl);

    auto string_desc = TypeDesc<std::string>::v;
    CHECK(string_desc.size() == 2);
    CHECK(string_desc[0] == E_type::string);
    CHECK(string_desc[1] == E_type::ch);
}

TEST_CASE("TypeDesc container types") {
    auto vec_desc = TypeDesc<std::vector<i32>>::v;
    CHECK(vec_desc.size() == 2);
    CHECK(vec_desc[0] == E_type::vector);
    CHECK(vec_desc[1] == E_type::i32);

    auto arr_desc = TypeDesc<std::array<f64, 10>>::v;
    CHECK(arr_desc.size() == 3);
    CHECK(arr_desc[0] == E_type::array);
    CHECK(arr_desc[1] == 10);
    CHECK(arr_desc[2] == E_type::f64);

    auto list_desc = TypeDesc<std::list<std::string>>::v;
    CHECK(list_desc.size() == 3);
    CHECK(list_desc[0] == E_type::list);
    CHECK(list_desc[1] == E_type::string);
    CHECK(list_desc[2] == E_type::ch);
}

TEST_CASE("TypeDesc smart pointer types") {
    auto sptr_desc = TypeDesc<Sptr<u64>>::v;
    CHECK(sptr_desc.size() == 2);
    CHECK(sptr_desc[0] == E_type::sptr);
    CHECK(sptr_desc[1] == E_type::u64);

    auto uptr_desc = TypeDesc<Uptr<f32>>::v;
    CHECK(uptr_desc.size() == 2);
    CHECK(uptr_desc[0] == E_type::uptr);
    CHECK(uptr_desc[1] == E_type::f32);

    auto wptr_desc = TypeDesc<Wptr<bl>>::v;
    CHECK(wptr_desc.size() == 2);
    CHECK(wptr_desc[0] == E_type::wptr);
    CHECK(wptr_desc[1] == E_type::bl);
}

TEST_CASE("TypeDesc nested types") {
    auto map_desc = TypeDesc<std::map<i32, std::vector<f64>>>::v;
    CHECK(map_desc.size() == 4);
    CHECK(map_desc[0] == E_type::map);
    CHECK(map_desc[1] == E_type::i32);
    CHECK(map_desc[2] == E_type::vector);
    CHECK(map_desc[3] == E_type::f64);

    auto vec_desc = TypeDesc<std::vector<std::map<i32, Sptr<std::string>>>>::v;
    CHECK(vec_desc.size() == 6);
    CHECK(vec_desc[0] == E_type::vector);
    CHECK(vec_desc[1] == E_type::map);
    CHECK(vec_desc[2] == E_type::i32);
    CHECK(vec_desc[3] == E_type::sptr);
    CHECK(vec_desc[4] == E_type::string);
    CHECK(vec_desc[5] == E_type::ch);
}

TEST_CASE("concat_arrays basic") {
    constexpr SpTokenArr<2> arr1 = { 1, 2 };
    constexpr SpTokenArr<3> arr2 = { 3, 4, 5 };

    constexpr auto result = concat_arrays(arr1, arr2);

    CHECK(result.size() == 5);
    CHECK(result[0] == 1);
    CHECK(result[1] == 2);
    CHECK(result[2] == 3);
    CHECK(result[3] == 4);
    CHECK(result[4] == 5);
}

TEST_CASE("concat_arrays empty") {
    constexpr SpTokenArr<0> empty1 = {};
    constexpr SpTokenArr<0> empty2 = {};
    constexpr SpTokenArr<2> data = { 10, 20 };

    constexpr auto result1 = concat_arrays(empty1, data);
    constexpr auto result2 = concat_arrays(data, empty1);
    constexpr auto result3 = concat_arrays(empty1, empty2);

    CHECK(result1.size() == 2);
    CHECK(result1[0] == 10);
    CHECK(result1[1] == 20);

    CHECK(result2.size() == 2);
    CHECK(result2[0] == 10);
    CHECK(result2[1] == 20);

    CHECK(result3.size() == 0);
}

TEST_CASE("concat_arrays mixed sizes") {
    constexpr SpTokenArr<1> arr1 = { 100 };
    constexpr SpTokenArr<0> arr2 = {};
    constexpr SpTokenArr<3> arr3 = { 200, 201, 202 };
    constexpr SpTokenArr<2> arr4 = { 300, 301 };

    constexpr auto result = concat_arrays(arr1, arr2, arr3, arr4);

    CHECK(result.size() == 6);
    CHECK(result[0] == 100);
    CHECK(result[1] == 200);
    CHECK(result[2] == 201);
    CHECK(result[3] == 202);
    CHECK(result[4] == 300);
    CHECK(result[5] == 301);
}

TEST_CASE("concat_arrays constexpr") {
    constexpr SpTokenArr<2> arr1 = { 1, 2 };
    constexpr SpTokenArr<2> arr2 = { 3, 4 };

    static_assert(concat_arrays(arr1, arr2)[0] == 1, "constexpr error");
    static_assert(concat_arrays(arr1, arr2)[1] == 2, "constexpr error");
    static_assert(concat_arrays(arr1, arr2)[2] == 3, "constexpr error");
    static_assert(concat_arrays(arr1, arr2)[3] == 4, "constexpr error");
    static_assert(concat_arrays(arr1, arr2).size() == 4, "constexpr size error");
}

TEST_CASE("concat_arrays complex combination") {
    constexpr SpTokenArr<1> a = { 10 };
    constexpr SpTokenArr<2> b = { 20, 21 };
    constexpr SpTokenArr<0> c = {};
    constexpr SpTokenArr<3> d = { 30, 31, 32 };
    constexpr SpTokenArr<1> e = { 40 };

    constexpr auto result = concat_arrays(a, b, c, d, e);
    constexpr SpTokenArr<7> expected = { 10, 20, 21, 30, 31, 32, 40 };
    CHECK(result == expected);
}

} // TEST_SUITE("Template Reflection")