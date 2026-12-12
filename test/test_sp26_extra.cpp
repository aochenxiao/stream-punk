// stream-punk_for_cpp26 — 额外类型测试
// 编译: g++-16 -std=c++26 -freflection
// 参照: e:\project\stream-punk\test\test_template_reflection.cpp,
//        test_basic_types.cpp (StreamPunkTime section),
//        test_json.cpp (path, atomic, span sections)

#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <cmath>
#include <chrono>
#include <atomic>
#include <filesystem>
#include <span>
#include <vector>
#include <map>
#include <list>
#include <memory>
#include <string>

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
using sp26::Sz;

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
// StreamPunkTime
// ============================================================

void test_stream_punk_time() {
    std::cout << "=== StreamPunkTime ===\n";

    sp26::StreamPunkTime src;
    src.sec = 1234567890;
    src.attoSec = 999888777;
    auto data = sp26::to_binary(src);
    check(data.size() == 16, "size"); // 2 x i64
    auto dest = sp26::from_binary<sp26::StreamPunkTime>(data);
    check(dest.sec == src.sec, "sec");
    check(dest.attoSec == src.attoSec, "attoSec");

    sp26::StreamPunkTime zero;
    auto data2 = sp26::to_binary(zero);
    auto zero2 = sp26::from_binary<sp26::StreamPunkTime>(data2);
    check(zero2.sec == 0, "zero sec");
    check(zero2.attoSec == 0, "zero attoSec");

    std::cout << "\n";
}

// ============================================================
// makeVersion
// ============================================================

void test_make_version() {
    std::cout << "=== makeVersion ===\n";

    check(sp26::StreamPunkVer == sp26::makeVersion(0, 9, 0), "StreamPunkVer");
    check(sp26::makeVersion(1, 2, 3, 4) != 0, "makeVersion non-zero");
    check(sp26::getVerMajor(sp26::makeVersion(1, 2, 3, 4)) == 1, "getVerMajor");
    check(sp26::getVerMinor(sp26::makeVersion(1, 2, 3, 4)) == 2, "getVerMinor");
    check(sp26::getVerPatch(sp26::makeVersion(1, 2, 3, 4)) == 3, "getVerPatch");
    check(sp26::getVerCustom(sp26::makeVersion(1, 2, 3, 4)) == 4, "getVerCustom");

    std::cout << "\n";
}

// ============================================================
// atomic
// ============================================================

void test_atomic() {
    std::cout << "=== atomic ===\n";

    std::atomic<i32> src(42);
    auto data = sp26::to_binary(src);
    check(data.size() == 4, "size");
    std::atomic<i32> dest(0);
    std::stringstream ss(data);
    sp26::I i(ss);
    sp26::deserialize(i, dest);
    check(dest.load() == 42, "value");

    std::atomic<f64> src_f64(3.14159);
    auto data2 = sp26::to_binary(src_f64);
    std::atomic<f64> dest_f64(0.0);
    std::stringstream ss2(data2);
    sp26::I i2(ss2);
    sp26::deserialize(i2, dest_f64);
    check(compare_floating(dest_f64.load(), 3.14159), "f64");

    std::cout << "\n";
}

// ============================================================
// filesystem::path
// ============================================================

void test_filesystem_path() {
    std::cout << "=== filesystem::path ===\n";

    std::filesystem::path src = "/usr/local/bin";
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<std::filesystem::path>(data);
    check(dest.string() == "/usr/local/bin", "unix path");

    std::filesystem::path src2 = "C:\\Windows\\System32";
    auto data2 = sp26::to_binary(src2);
    auto dest2 = sp26::from_binary<std::filesystem::path>(data2);
    check(dest2.string() == src2.string(), "windows path");

    std::filesystem::path empty;
    auto data3 = sp26::to_binary(empty);
    auto dest3 = sp26::from_binary<std::filesystem::path>(data3);
    check(dest3.empty(), "empty path");

    std::cout << "\n";
}

// ============================================================
// span (write only)
// ============================================================

void test_span() {
    std::cout << "=== span (write only) ===\n";

    std::vector<i32> vec = {1, 2, 3, 4, 5};
    std::span<const i32> s(vec);
    std::stringstream ss;
    sp26::O o(ss);
    sp26::serialize(o, s);

    // span 序列化后应能在接收端反序列化为 vector
    std::stringstream ss2(ss.str());
    sp26::I i(ss2);
    std::vector<i32> result;
    sp26::deserialize(i, result);
    check(result == vec, "span→vector round-trip");

    std::cout << "\n";
}

// ============================================================
// initializer_list (write only)
// ============================================================

void test_initializer_list() {
    std::cout << "=== initializer_list (write only) ===\n";

    std::initializer_list<f64> il = {1.1, 2.2, 3.3};
    std::stringstream ss;
    sp26::O o(ss);
    sp26::serialize(o, il);

    std::stringstream ss2(ss.str());
    sp26::I i(ss2);
    std::vector<f64> result;
    sp26::deserialize(i, result);
    check(result.size() == 3, "size");
    check(compare_floating(result[0], 1.1), "[0]");
    check(compare_floating(result[1], 2.2), "[1]");
    check(compare_floating(result[2], 3.3), "[2]");

    std::cout << "\n";
}

// ============================================================
// TypeDesc 基础类型
// ============================================================

void test_typedesc_basic_types() {
    std::cout << "=== TypeDesc basic types ===\n";

    auto u8_desc = sp26::TypeDesc<u8>::v;
    check(u8_desc.size() == 1, "u8 size");
    check(u8_desc[0] == sp26::E_type::u8_, "u8 token");

    auto f32_desc = sp26::TypeDesc<f32>::v;
    check(f32_desc.size() == 1, "f32 size");
    check(f32_desc[0] == sp26::E_type::f32_, "f32 token");

    auto bl_desc = sp26::TypeDesc<bool>::v;
    check(bl_desc.size() == 1, "bool size");
    check(bl_desc[0] == sp26::E_type::bl_, "bool token");

    auto string_desc = sp26::TypeDesc<std::string>::v;
    check(string_desc.size() == 2, "string size");
    check(string_desc[0] == sp26::E_type::string, "string[0]");
    check(string_desc[1] == sp26::E_type::ch_, "string[1]");

    std::cout << "\n";
}

void test_typedesc_container_types() {
    std::cout << "=== TypeDesc container types ===\n";

    auto vec_desc = sp26::TypeDesc<std::vector<i32>>::v;
    check(vec_desc.size() == 2, "vector<i32> size");
    check(vec_desc[0] == sp26::E_type::vector, "vector[0]");
    check(vec_desc[1] == sp26::E_type::i32_, "vector[1]");

    auto arr_desc = sp26::TypeDesc<std::array<f64, 10>>::v;
    check(arr_desc.size() == 3, "array<f64,10> size");
    check(arr_desc[0] == sp26::E_type::array, "array[0]");
    check(arr_desc[1] == static_cast<Sz>(10), "array[1] (N)");
    check(arr_desc[2] == sp26::E_type::f64_, "array[2]");

    auto list_desc = sp26::TypeDesc<std::list<std::string>>::v;
    check(list_desc.size() == 3, "list<string> size");
    check(list_desc[0] == sp26::E_type::list, "list[0]");
    check(list_desc[1] == sp26::E_type::string, "list[1]");
    check(list_desc[2] == sp26::E_type::ch_, "list[2]");

    std::cout << "\n";
}

void test_typedesc_smart_pointer_types() {
    std::cout << "=== TypeDesc smart pointer types ===\n";

    auto sptr_desc = sp26::TypeDesc<sp26::Sptr<u64>>::v;
    check(sptr_desc.size() == 2, "Sptr<u64> size");
    check(sptr_desc[0] == sp26::E_type::sptr, "sptr[0]");
    check(sptr_desc[1] == sp26::E_type::u64_, "sptr[1]");

    auto uptr_desc = sp26::TypeDesc<sp26::Uptr<f32>>::v;
    check(uptr_desc.size() == 2, "Uptr<f32> size");
    check(uptr_desc[0] == sp26::E_type::uptr, "uptr[0]");
    check(uptr_desc[1] == sp26::E_type::f32_, "uptr[1]");

    auto wptr_desc = sp26::TypeDesc<sp26::Wptr<bool>>::v;
    check(wptr_desc.size() == 2, "Wptr<bool> size");
    check(wptr_desc[0] == sp26::E_type::wptr, "wptr[0]");
    check(wptr_desc[1] == sp26::E_type::bl_, "wptr[1]");

    std::cout << "\n";
}

void test_typedesc_nested_types() {
    std::cout << "=== TypeDesc nested types ===\n";

    auto map_desc = sp26::TypeDesc<std::map<i32, std::vector<f64>>>::v;
    check(map_desc.size() == 4, "map<i32,vector<f64>> size");
    check(map_desc[0] == sp26::E_type::map, "map[0]");
    check(map_desc[1] == sp26::E_type::i32_, "map[1]");
    check(map_desc[2] == sp26::E_type::vector, "map[2]");
    check(map_desc[3] == sp26::E_type::f64_, "map[3]");

    auto vec_desc = sp26::TypeDesc<std::vector<std::map<i32, sp26::Sptr<std::string>>>>::v;
    check(vec_desc.size() == 6, "vector<map<i32,Sptr<string>>> size");
    check(vec_desc[0] == sp26::E_type::vector, "vec[0]");
    check(vec_desc[1] == sp26::E_type::map, "vec[1]");
    check(vec_desc[2] == sp26::E_type::i32_, "vec[2]");
    check(vec_desc[3] == sp26::E_type::sptr, "vec[3]");
    check(vec_desc[4] == sp26::E_type::string, "vec[4]");
    check(vec_desc[5] == sp26::E_type::ch_, "vec[5]");

    std::cout << "\n";
}

void test_typedesc_special_types() {
    std::cout << "=== TypeDesc special types ===\n";

    // optional
    auto opt_desc = sp26::TypeDesc<std::optional<i32>>::v;
    check(opt_desc.size() == 2, "optional<i32> size");
    check(opt_desc[0] == sp26::E_type::opt, "opt[0]");
    check(opt_desc[1] == sp26::E_type::i32_, "opt[1]");

    // variant
    auto var_desc = sp26::TypeDesc<std::variant<i32, std::string>>::v;
    check(var_desc.size() == 5, "variant<i32,string> size");
    check(var_desc[0] == sp26::E_type::variant, "var[0]");
    check(var_desc[1] == sp26::E_type::i32_, "var[1]");
    check(var_desc[2] == sp26::E_type::string, "var[2]");
    check(var_desc[3] == sp26::E_type::ch_, "var[3]");
    check(var_desc[4] == sp26::E_type::ed, "var[4] (ed)");

    // tuple
    auto tup_desc = sp26::TypeDesc<std::tuple<i32, f64>>::v;
    check(tup_desc.size() == 4, "tuple<i32,f64> size");
    check(tup_desc[0] == sp26::E_type::tuple, "tup[0]");
    check(tup_desc[1] == sp26::E_type::i32_, "tup[1]");
    check(tup_desc[2] == sp26::E_type::f64_, "tup[2]");
    check(tup_desc[3] == sp26::E_type::ed, "tup[3] (ed)");

    // path
    auto path_desc = sp26::TypeDesc<std::filesystem::path>::v;
    check(path_desc.size() == 1, "path size");
    check(path_desc[0] == sp26::E_type::path, "path token");

    // atomic
    auto atom_desc = sp26::TypeDesc<std::atomic<u32>>::v;
    check(atom_desc.size() == 2, "atomic<u32> size");
    check(atom_desc[0] == sp26::E_type::atomic, "atom[0]");
    check(atom_desc[1] == sp26::E_type::u32_, "atom[1]");

    // bitset
    auto bitset_desc = sp26::TypeDesc<std::bitset<16>>::v;
    check(bitset_desc.size() == 2, "bitset<16> size");
    check(bitset_desc[0] == sp26::E_type::bitset, "bitset[0]");
    check(bitset_desc[1] == static_cast<Sz>(16), "bitset[1] (N)");

    std::cout << "\n";
}

// ============================================================
// concat_arrays
// ============================================================

void test_concat_arrays_basic() {
    std::cout << "=== concat_arrays basic ===\n";

    constexpr sp26::SpTokenArr<2> arr1 = { 1, 2 };
    constexpr sp26::SpTokenArr<3> arr2 = { 3, 4, 5 };

    constexpr auto result = sp26::detail::concat_arrays(arr1, arr2);

    check(result.size() == 5, "size");
    check(result[0] == 1, "[0]");
    check(result[1] == 2, "[1]");
    check(result[2] == 3, "[2]");
    check(result[3] == 4, "[3]");
    check(result[4] == 5, "[4]");

    std::cout << "\n";
}

void test_concat_arrays_empty() {
    std::cout << "=== concat_arrays empty ===\n";

    constexpr sp26::SpTokenArr<0> empty1 = {};
    constexpr sp26::SpTokenArr<0> empty2 = {};
    constexpr sp26::SpTokenArr<2> data = { 10, 20 };

    constexpr auto result1 = sp26::detail::concat_arrays(empty1, data);
    constexpr auto result2 = sp26::detail::concat_arrays(data, empty1);
    constexpr auto result3 = sp26::detail::concat_arrays(empty1, empty2);

    check(result1.size() == 2, "empty+data size");
    check(result1[0] == 10, "empty+data[0]");
    check(result1[1] == 20, "empty+data[1]");

    check(result2.size() == 2, "data+empty size");
    check(result2[0] == 10, "data+empty[0]");
    check(result2[1] == 20, "data+empty[1]");

    check(result3.size() == 0, "empty+empty size");

    // constexpr verification
    constexpr sp26::SpTokenArr<2> ca1 = { 1, 2 };
    constexpr sp26::SpTokenArr<2> ca2 = { 3, 4 };
    static_assert(sp26::detail::concat_arrays(ca1, ca2)[0] == 1);
    static_assert(sp26::detail::concat_arrays(ca1, ca2).size() == 4);

    std::cout << "\n";
}

void test_concat_arrays_mixed() {
    std::cout << "=== concat_arrays mixed sizes ===\n";

    constexpr sp26::SpTokenArr<1> arr1 = { 100 };
    constexpr sp26::SpTokenArr<0> arr2 = {};
    constexpr sp26::SpTokenArr<3> arr3 = { 200, 201, 202 };
    constexpr sp26::SpTokenArr<2> arr4 = { 300, 301 };

    constexpr auto result = sp26::detail::concat_arrays(arr1, arr2, arr3, arr4);

    check(result.size() == 6, "size");
    check(result[0] == 100, "[0]");
    check(result[1] == 200, "[1]");
    check(result[2] == 201, "[2]");
    check(result[3] == 202, "[3]");
    check(result[4] == 300, "[4]");
    check(result[5] == 301, "[5]");

    std::cout << "\n";
}

// ============================================================
// type_name 反射
// ============================================================

struct Foo { int x = 0; };
struct BarBaz { double y = 0.0; };

void test_type_name() {
    std::cout << "=== type_name ===\n";

    check(sp26::type_name<u8>() == "unsigned char", "u8");
    check(sp26::type_name<i32>() == "int", "i32");
    check(sp26::type_name<f64>() == "double", "f64");
    check(!sp26::type_name<std::string>().empty(), "string non-empty");
    check(sp26::type_name<Foo>() == "Foo", "Foo");
    check(sp26::type_name<BarBaz>() == "BarBaz", "BarBaz");

    std::cout << "\n";
}

// ============================================================
// SP_REFLECT 生成的 memberTuple
// ============================================================

struct Point2D {
    f64 x = 0.0;
    f64 y = 0.0;
};

SP_REFLECT(Point2D, x, y)

void test_member_tuple() {
    std::cout << "=== memberTuple ===\n";

    Point2D p{3.0, 4.0};
    auto t = memberTuple(p);
    check(compare_floating(std::get<0>(t), 3.0), "x");
    check(compare_floating(std::get<1>(t), 4.0), "y");

    std::cout << "\n";
}

// ============================================================
// SpRegistry
// ============================================================

void test_sp_registry() {
    std::cout << "=== SpRegistry ===\n";

    // 默认注册表指针为 nullptr
    auto* saved = sp26::_sp_registry_ptr();
    sp26::_sp_registry_ptr() = nullptr;
    INIT_StreamPunk();
    check(sp26::_sp_registry_ptr() == nullptr, "nullptr after no-arg init");

    // 外部注册表
    sp26::SpRegistry reg;
    INIT_StreamPunk(&reg);
    check(sp26::_sp_registry_ptr() == &reg, "external registry set");

    // 恢复
    sp26::_sp_registry_ptr() = saved;
    std::cout << "\n";
}

// ============================================================
// 序列化大小验证
// ============================================================

void test_size_verification() {
    std::cout << "=== size verification ===\n";

    check(sp26::to_binary(static_cast<u8>(0)).size() == 1, "u8");
    check(sp26::to_binary(static_cast<u16>(0)).size() == 2, "u16");
    check(sp26::to_binary(static_cast<u32>(0)).size() == 4, "u32");
    check(sp26::to_binary(static_cast<u64>(0)).size() == 8, "u64");
    check(sp26::to_binary(static_cast<i8>(0)).size() == 1, "i8");
    check(sp26::to_binary(static_cast<i16>(0)).size() == 2, "i16");
    check(sp26::to_binary(static_cast<i32>(0)).size() == 4, "i32");
    check(sp26::to_binary(static_cast<i64>(0)).size() == 8, "i64");
    check(sp26::to_binary(static_cast<f32>(0)).size() == 4, "f32");
    check(sp26::to_binary(static_cast<f64>(0)).size() == 8, "f64");
    check(sp26::to_binary(false).size() == 1, "bool");
    check(sp26::to_binary('A').size() == 1, "char");

    std::cout << "\n";
}

// ============================================================
// 主函数
// ============================================================

int main() {
    std::cout << "============================================\n";
    std::cout << "  stream-punk_for_cpp26 - 额外类型测试\n";
    std::cout << "============================================\n\n";

    test_stream_punk_time();
    test_make_version();
    test_atomic();
    test_filesystem_path();
    test_span();
    test_initializer_list();

    test_typedesc_basic_types();
    test_typedesc_container_types();
    test_typedesc_smart_pointer_types();
    test_typedesc_nested_types();
    test_typedesc_special_types();

    test_concat_arrays_basic();
    test_concat_arrays_empty();
    test_concat_arrays_mixed();

    test_type_name();
    test_member_tuple();
    test_sp_registry();
    test_size_verification();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";

    return failed > 0 ? 1 : 0;
}