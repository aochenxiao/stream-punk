// stream-punk_for_cpp26 — 刁钻测试：chrono/enum/Time/path/atomic/TypeDesc/seq/version/memberTuple/span/stress
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <cmath>
#include <limits>
#include <chrono>
#include <atomic>
#include <filesystem>
#include <span>
#include <string>
#include <vector>
#include <optional>
#include <variant>
#include <memory>
#include <tuple>
#include <map>

using sp26::u8; using sp26::u16; using sp26::u32; using sp26::u64;
using sp26::i8; using sp26::i16; using sp26::i32; using sp26::i64;
using sp26::f32; using sp26::f64; using sp26::Sz;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

template<typename T> bool cmp_float(T a, T b) {
    if (std::isnan(a) && std::isnan(b)) return true;
    return std::abs(a - b) < 0.0001;
}

enum class BigFlagEnum : u64 { NONE=0, BIT0=1ull<<0, BIT32=1ull<<32, BIT63=1ull<<63, ALL=0xFFFFFFFFFFFFFFFFull };
enum class SignedEnum : i16 { MIN=-32768, NEG=-1, ZERO=0, MAX=32767 };

struct TupleTest { i32 a=10; f64 b=20.0; std::string c="test"; bool d=true; };
SP_REFLECT(TupleTest, a, b, c, d)

// ============================================================
void test_chrono_edge_cases() {
    std::cout << "=== Chrono 刁钻 ===\n";
    auto zero = std::chrono::seconds(0);
    check(sp26::from_binary<decltype(zero)>(sp26::to_binary(zero)).count()==0, "chrono: zero");
    auto neg = std::chrono::milliseconds(-5000);
    check(sp26::from_binary<decltype(neg)>(sp26::to_binary(neg)).count()==-5000, "chrono: negative ms");
    auto big = std::chrono::nanoseconds(9223372036854775807);
    check(sp26::from_binary<decltype(big)>(sp26::to_binary(big)).count()==9223372036854775807, "chrono: near max ns");
    auto min_v = std::chrono::nanoseconds(std::numeric_limits<i64>::min()+1);
    check(sp26::from_binary<decltype(min_v)>(sp26::to_binary(min_v)).count()==std::numeric_limits<i64>::min()+1, "chrono: near min ns");
    auto epoch = std::chrono::system_clock::time_point{};
    check(sp26::from_binary<decltype(epoch)>(sp26::to_binary(epoch)).time_since_epoch().count()==0, "chrono: epoch");
    auto us = std::chrono::microseconds(1234567);
    check(sp26::from_binary<decltype(us)>(sp26::to_binary(us)).count()==1234567, "chrono: microseconds");
    std::cout << "\n";
}

void test_enum_edge_cases() {
    std::cout << "=== Enum 刁钻 ===\n";
    check(sp26::from_binary<BigFlagEnum>(sp26::to_binary(BigFlagEnum::BIT63))==BigFlagEnum::BIT63, "enum: bit63");
    check(sp26::from_binary<BigFlagEnum>(sp26::to_binary(BigFlagEnum::ALL))==BigFlagEnum::ALL, "enum: all bits");
    check(sp26::from_binary<SignedEnum>(sp26::to_binary(SignedEnum::MIN))==SignedEnum::MIN, "enum: signed min");
    check(sp26::from_binary<SignedEnum>(sp26::to_binary(SignedEnum::MAX))==SignedEnum::MAX, "enum: signed max");
    std::cout << "\n";
}

void test_stream_punk_time_edge() {
    std::cout << "=== StreamPunkTime 刁钻 ===\n";
    sp26::StreamPunkTime t; t.sec=std::numeric_limits<i64>::max(); t.attoSec=std::numeric_limits<i64>::max();
    auto r = sp26::from_binary<sp26::StreamPunkTime>(sp26::to_binary(t));
    check(r.sec==std::numeric_limits<i64>::max(), "spt: max sec");
    check(r.attoSec==std::numeric_limits<i64>::max(), "spt: max attoSec");
    t.sec=std::numeric_limits<i64>::min(); t.attoSec=std::numeric_limits<i64>::min();
    r = sp26::from_binary<sp26::StreamPunkTime>(sp26::to_binary(t));
    check(r.sec==std::numeric_limits<i64>::min(), "spt: min sec");
    check(r.attoSec==std::numeric_limits<i64>::min(), "spt: min attoSec");
    t.sec=-1; t.attoSec=500000000;
    r = sp26::from_binary<sp26::StreamPunkTime>(sp26::to_binary(t));
    check(r.sec==-1, "spt: negative sec"); check(r.attoSec==500000000, "spt: attoSec");
    std::cout << "\n";
}

void test_path_edge_cases() {
    std::cout << "=== filesystem::path 刁钻 ===\n";
    check(sp26::from_binary<std::filesystem::path>(sp26::to_binary(std::filesystem::path("/"))) == "/", "path: root");
    std::filesystem::path rel = "../../foo/bar/../baz";
    check(sp26::from_binary<std::filesystem::path>(sp26::to_binary(rel)).string()==rel.string(), "path: relative");
    std::string long_path(500, 'a');
    std::filesystem::path lp = "/" + long_path + "/" + long_path;
    check(sp26::from_binary<std::filesystem::path>(sp26::to_binary(lp)).string()==lp.string(), "path: long");
    std::cout << "\n";
}

void test_atomic_edge_cases() {
    std::cout << "=== atomic 刁钻 ===\n";
    {
        std::atomic<i32> v(0);
        std::stringstream ss; sp26::O o(ss); sp26::serialize(o, v);
        std::stringstream ss2(ss.str()); sp26::I i(ss2);
        std::atomic<i32> result(0); sp26::deserialize(i, result);
        check(result.load()==0, "atomic: zero");
    }
    {
        std::atomic<i64> v(-999999999);
        std::stringstream ss; sp26::O o(ss); sp26::serialize(o, v);
        std::stringstream ss2(ss.str()); sp26::I i(ss2);
        std::atomic<i64> result(0); sp26::deserialize(i, result);
        check(result.load()==-999999999, "atomic: negative");
    }
    {
        std::atomic<u64> v(18446744073709551615ull);
        std::stringstream ss; sp26::O o(ss); sp26::serialize(o, v);
        std::stringstream ss2(ss.str()); sp26::I i(ss2);
        std::atomic<u64> result(0); sp26::deserialize(i, result);
        check(result.load()==18446744073709551615ull, "atomic: max u64");
    }
    {
        std::atomic<f64> v(3.14159);
        std::stringstream ss; sp26::O o(ss); sp26::serialize(o, v);
        std::stringstream ss2(ss.str()); sp26::I i(ss2);
        std::atomic<f64> result(0.0); sp26::deserialize(i, result);
        check(cmp_float(result.load(), 3.14159), "atomic: f64");
    }
    std::cout << "\n";
}

void test_typedesc_edge_cases() {
    std::cout << "=== TypeDesc 刁钻 ===\n";
    auto ct = [](auto desc, const char* name) { check(desc.size()>0, std::string("typedesc ")+name+" non-empty"); };
    ct(sp26::TypeDesc<u8>::v, "u8"); ct(sp26::TypeDesc<u16>::v, "u16"); ct(sp26::TypeDesc<u32>::v, "u32");
    ct(sp26::TypeDesc<u64>::v, "u64"); ct(sp26::TypeDesc<i8>::v, "i8"); ct(sp26::TypeDesc<i16>::v, "i16");
    ct(sp26::TypeDesc<i32>::v, "i32"); ct(sp26::TypeDesc<i64>::v, "i64");
    ct(sp26::TypeDesc<f32>::v, "f32"); ct(sp26::TypeDesc<f64>::v, "f64");
    ct(sp26::TypeDesc<bool>::v, "bool"); ct(sp26::TypeDesc<char>::v, "char");

    using T = std::map<std::string, std::vector<std::optional<std::variant<i32, f64, std::string>>>>;
    check(sp26::TypeDesc<T>::v.size()>5, "deep nested TypeDesc non-empty");

    check(sp26::TypeDesc<sp26::Sptr<std::string>>::v[0]==sp26::E_type::sptr, "typedesc sptr");
    check(sp26::TypeDesc<sp26::Uptr<f64>>::v[0]==sp26::E_type::uptr, "typedesc uptr");
    check(sp26::TypeDesc<sp26::Wptr<i32>>::v[0]==sp26::E_type::wptr, "typedesc wptr");
    std::cout << "\n";
}

void test_sequential_serialization() {
    std::cout << "=== 连续序列化/反序列化 ===\n";
    {
        std::stringstream ss; sp26::O o(ss);
        sp26::serialize(o, static_cast<u8>(255));
        sp26::serialize(o, static_cast<i32>(-42));
        sp26::serialize(o, std::string("Hello"));
        sp26::serialize(o, static_cast<f64>(3.14159));
        sp26::serialize(o, true);
        sp26::serialize(o, std::vector<i32>{1,2,3});
        std::stringstream ss2(ss.str()); sp26::I i(ss2);
        u8 a; i32 b; std::string c; f64 d; bool e; std::vector<i32> f;
        sp26::deserialize(i, a); sp26::deserialize(i, b); sp26::deserialize(i, c);
        sp26::deserialize(i, d); sp26::deserialize(i, e); sp26::deserialize(i, f);
        check(a==255, "seq: u8"); check(b==-42, "seq: i32"); check(c=="Hello", "seq: string");
        check(cmp_float(d, 3.14159), "seq: f64"); check(e==true, "seq: bool");
        check(f.size()==3 && f[2]==3, "seq: vector");
    }
    std::cout << "\n";
}

void test_version_edge_cases() {
    std::cout << "=== 版本号刁钻 ===\n";
    check(sp26::makeVersion(0,0,0)==0, "version: all zero");
    check(sp26::makeVersion(255,255,255,255)!=0, "version: max components");
    auto v = sp26::makeVersion(1,2,3,4);
    check(sp26::getVerMajor(v)==1, "version: get major");
    check(sp26::getVerMinor(v)==2, "version: get minor");
    check(sp26::getVerPatch(v)==3, "version: get patch");
    check(sp26::getVerCustom(v)==4, "version: get custom");
    check(sp26::StreamPunkVer!=0, "version: StreamPunkVer non-zero");
    std::cout << "\n";
}

void test_member_tuple_edge() {
    std::cout << "=== memberTuple 刁钻 ===\n";
    TupleTest tt{42, 3.14, "hello", false};
    auto t = memberTuple(tt);
    check(std::get<0>(t)==42, "memberTuple: a");
    check(cmp_float(std::get<1>(t), 3.14), "memberTuple: b");
    check(std::get<2>(t)=="hello", "memberTuple: c");
    check(std::get<3>(t)==false, "memberTuple: d");
    std::get<0>(t) = 100;
    check(tt.a==100, "memberTuple: modify through tuple");
    std::cout << "\n";
}

void test_span_edge_cases() {
    std::cout << "=== span / string_view 刁钻 ===\n";
    {
        std::vector<i32> empty;
        std::span<const i32> s(empty);
        std::stringstream ss; sp26::O o(ss); sp26::serialize(o, s);
        std::stringstream ss2(ss.str()); sp26::I i(ss2);
        std::vector<i32> result; sp26::deserialize(i, result);
        check(result.empty(), "span: empty");
    }
    {
        std::string_view sv = "Hello, string_view!";
        std::stringstream ss; sp26::O o(ss); sp26::serialize(o, sv);
        std::stringstream ss2(ss.str()); sp26::I i(ss2);
        std::string result; sp26::deserialize(i, result);
        check(result=="Hello, string_view!", "string_view: round-trip");
    }
    std::cout << "\n";
}

void test_mixed_stress() {
    std::cout << "=== 多类型混合 stress ===\n";
    {
        std::stringstream ss; sp26::O o(ss);
        sp26::serialize(o, static_cast<u8>(1));
        sp26::serialize(o, static_cast<u16>(2));
        sp26::serialize(o, static_cast<u32>(3));
        sp26::serialize(o, static_cast<u64>(4));
        sp26::serialize(o, static_cast<i8>(-5));
        sp26::serialize(o, static_cast<i16>(-6));
        sp26::serialize(o, static_cast<i32>(-7));
        sp26::serialize(o, static_cast<i64>(-8));
        sp26::serialize(o, static_cast<f32>(1.5f));
        sp26::serialize(o, static_cast<f64>(2.5));
        sp26::serialize(o, true);
        sp26::serialize(o, 'X');
        sp26::serialize(o, std::string("mixed"));
        sp26::serialize(o, std::vector<i32>{10,20,30});
        sp26::serialize(o, std::optional<i32>(99));
        sp26::serialize(o, std::optional<i32>{});
        sp26::serialize(o, std::chrono::seconds(3600));
        sp26::serialize(o, std::filesystem::path("/tmp/test"));
        sp26::serialize(o, BigFlagEnum::BIT32);
        sp26::serialize(o, std::make_shared<u32>(777));

        std::stringstream ss2(ss.str()); sp26::I i(ss2);
        u8 v1; u16 v2; u32 v3; u64 v4; i8 v5; i16 v6; i32 v7; i64 v8;
        f32 v9; f64 v10; bool v11; char v12; std::string v13;
        std::vector<i32> v14; std::optional<i32> v15; std::optional<i32> v16;
        std::chrono::seconds v17; std::filesystem::path v18;
        BigFlagEnum v19; std::shared_ptr<u32> v20;

        sp26::deserialize(i, v1); sp26::deserialize(i, v2); sp26::deserialize(i, v3); sp26::deserialize(i, v4);
        sp26::deserialize(i, v5); sp26::deserialize(i, v6); sp26::deserialize(i, v7); sp26::deserialize(i, v8);
        sp26::deserialize(i, v9); sp26::deserialize(i, v10); sp26::deserialize(i, v11); sp26::deserialize(i, v12);
        sp26::deserialize(i, v13); sp26::deserialize(i, v14); sp26::deserialize(i, v15); sp26::deserialize(i, v16);
        sp26::deserialize(i, v17); sp26::deserialize(i, v18); sp26::deserialize(i, v19); sp26::deserialize(i, v20);

        check(v1==1, "mix20: u8"); check(v3==3, "mix20: u32"); check(v8==-8, "mix20: i64");
        check(cmp_float(v10, 2.5), "mix20: f64"); check(v11==true, "mix20: bool");
        check(v13=="mixed", "mix20: string"); check(v14.size()==3, "mix20: vector");
        check(v15.has_value()&&*v15==99, "mix20: optional has");
        check(!v16.has_value(), "mix20: optional empty");
        check(v17.count()==3600, "mix20: chrono"); check(v18=="/tmp/test", "mix20: path");
        check(v19==BigFlagEnum::BIT32, "mix20: enum");
        check(v20!=nullptr&&*v20==777, "mix20: shared_ptr");
    }
    std::cout << "\n";
}

int main() {
    std::cout << "============================================\n";
    std::cout << "  sp26 edge: chrono/enum/time/path/atomic/etc\n";
    std::cout << "============================================\n\n";

    test_chrono_edge_cases();
    test_enum_edge_cases();
    test_stream_punk_time_edge();
    test_path_edge_cases();
    test_atomic_edge_cases();
    test_typedesc_edge_cases();
    test_sequential_serialization();
    test_version_edge_cases();
    test_member_tuple_edge();
    test_span_edge_cases();
    test_mixed_stress();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}