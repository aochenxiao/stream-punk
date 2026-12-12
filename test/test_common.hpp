#pragma once

#include <doctest/doctest.h>
#include "test_temp_dir.hpp"
#if !defined(_MSC_VER)
#include <cxxabi.h>
#endif
// StreamPunk.hpp 需要这些 STL 头文件在它之前被包含
#include <span>
#include <bitset>
#include <deque>
#include <forward_list>
#include <list>
#include <set>
#include <optional>
#include <chrono>
#include <atomic>
#include <filesystem>
#include "stream-punk/StreamPunk.hpp"
#include "00-demo-types/Data.hpp"
#include "test_data_types.hpp"
#include "test_version_types.hpp"
#ifdef SP_ENABLE_ORM_TYPES
#include "test_orm_data.hpp"
#endif
using namespace sp;
#include <sstream>
#include <iostream>
#include <climits>
#include <cmath>
#include <limits>
#include <cctype>
#include <cstring>
#include <typeinfo>
#include <memory>
#include <fstream>
#include <string>
#include <vector>

// ===================== 通用工具函数 =====================

inline std::string demangle(const char* mangled) {
#ifdef _MSC_VER
    return mangled;
#else
    int status;
    char* name = abi::__cxa_demangle(mangled, nullptr, nullptr, &status);
    std::string result(status == 0 ? name : mangled);
    free(name);
    return result;
#endif
}

template <typename T>
inline void printType() {
    std::cout << demangle(typeid(T).name()) << std::endl;
}

template <typename T>
bool compare_floating(T a, T b) {
    if (std::isnan(a) && std::isnan(b)) return true;
    if (std::isinf(a) && std::isinf(b) && std::signbit(a) == std::signbit(b)) return true;
    T tolerance = std::numeric_limits<T>::epsilon() * 10;
    return std::abs(a - b) <= tolerance;
}

// ===================== 测试数据工厂 =====================

// 创建一个填充了所有基本类型的 AllBasicTypes 实例
inline AllBasicTypes makeAllBasicTypesFilled() {
    AllBasicTypes abt;
    abt.b = true;
    abt.i8_v = -128;
    abt.u8_v = 255;
    abt.i16_v = -32768;
    abt.u16_v = 0x1234;
    abt.i32_v = -2147483648;
    abt.u32_v = 0x12345678;
    abt.i64_v = -9223372036854775807LL;
    abt.u64_v = 0x1234567812345678ULL;
    abt.f = 3.14f;
    abt.d = 3.14159265358979;
    abt.c = 'A';
    abt.c8 = u8'B';
    abt.c16 = u'中';
    abt.c32 = U'世';
    return abt;
}

// 创建一个填充了典型值的 MQTT 实例
inline MQTT makeMQTT(std::string const& host = "test.example.com",
                     std::string const& user = "admin",
                     std::string const& pwd = "secret123") {
    MQTT mqtt;
    mqtt.host = host;
    mqtt.user = user;
    mqtt.pwd = pwd;
    return mqtt;
}

// 创建一个填充了容器数据的 TemplateContainer 实例
inline TemplateContainer makeTemplateContainerFilled() {
    TemplateContainer tc;
    tc.s = "Hello Template";
    tc.u8s = u8"UTF-8 \u4F60\u597D";
    tc.vec = {-5, 0, 42, 100};
    tc.deq = {1.1, 2.2, 3.3};
    tc.lst = {"alpha", "beta", "gamma"};
    tc.shortForwardList = {10, 20, 30};
    tc.uintSet = {100, 200, 300};
    tc.stringHashSet = {"red", "green", "blue"};
    tc.intStringMap = {{1, "one"}, {2, "two"}, {3, "three"}};
    tc.stringFloatHashMap = {{"pi", 3.14f}, {"e", 2.72f}};
    return tc;
}

// 创建一个填充了继承数据的 Child 实例
inline Child makeChildFilled() {
    Child child;
    child.b = true;
    child.i8_v = -100;
    child.u8_v = 200;
    child.i16_v = -30000;
    child.u16_v = 60000;
    child.i32_v = 123456789;
    child.u32_v = 987654321u;
    child.i64_v = 7777777777LL;
    child.u64_v = 66666666666ULL;
    child.f = 1.5f;
    child.d = 2.5;
    child.c = 'Z';
    child.c8 = u8'X';
    child.c16 = u'中';
    child.c32 = U'世';
    return child;
}

// ===================== 二进制文件读写辅助 =====================

// 将对象序列化为二进制文件
template<typename T>
inline std::string serializeToBinFile(T const& obj, std::filesystem::path const& dir, std::string const& filename) {
    auto filePath = dir / filename;
    {
        std::ofstream of(filePath, std::ios::binary);
        if (!of.is_open()) throw std::runtime_error("Cannot open file: " + filePath.string());
        O o(of);
        o << obj;
    }
    return filePath.string();
}

// 从二进制文件反序列化对象
template<typename T>
inline T deserializeFromBinFile(std::filesystem::path const& filePath) {
    std::ifstream inf(filePath, std::ios::binary);
    if (!inf.is_open()) throw std::runtime_error("Cannot open file: " + filePath.string());
    I i(inf);
    T obj{};
    i >> obj;
    return obj;
}

// ===================== 测试夹具基类 =====================

// 临时目录夹具：创建临时目录，析构时自动清理
struct TempDirFixture {
    std::filesystem::path dir;

    TempDirFixture(std::string const& name) {
        dir = sp_test::temp_root() / ("stream-punk-test-" + name);
        std::filesystem::create_directories(dir);
    }

    ~TempDirFixture() {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }

    TempDirFixture(TempDirFixture const&) = delete;
    TempDirFixture& operator=(TempDirFixture const&) = delete;
};

// ===================== 类型注册验证辅助 =====================

// 验证 customData.hpp 中所有类型都在 Xt_CustomType 中注册
// 通过检查每个类型是否有 TypeDesc 特化来验证
template<typename T>
inline constexpr bool hasTypeDesc() {
    return TypeDesc<T>::v.size() > 0;
}
