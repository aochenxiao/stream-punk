// stream-punk_for_cpp26 — 全面刁钻测试
// 编译: g++-16 -std=c++26 -freflection
// 覆盖: 指针循环、二进制格式、错误处理、深拷贝边界、容器刁钻、字符串边界、
//        结构体嵌套、数值边界、TypeDesc边界、SP_REFLECT边界等

#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <cmath>
#include <cstring>
#include <vector>
#include <deque>
#include <list>
#include <forward_list>
#include <set>
#include <unordered_set>
#include <map>
#include <unordered_map>
#include <array>
#include <bitset>
#include <optional>
#include <tuple>
#include <variant>
#include <memory>
#include <chrono>
#include <atomic>
#include <filesystem>
#include <span>
#include <string>
#include <limits>
#include <numeric>
#include <algorithm>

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
    if (std::isnan(a) && std::isnan(b)) return true;
    return std::abs(a - b) < 0.0001;
}

// ============================================================
// 1. 数值边界值
// ============================================================

void test_boundary_values() {
    std::cout << "=== 数值边界值 ===\n";

    // 无符号整数边界
    check(sp26::from_binary<u8>(sp26::to_binary(std::numeric_limits<u8>::min())) == 0, "u8 min");
    check(sp26::from_binary<u8>(sp26::to_binary(std::numeric_limits<u8>::max())) == 255, "u8 max");
    check(sp26::from_binary<u16>(sp26::to_binary(std::numeric_limits<u16>::max())) == 65535, "u16 max");
    check(sp26::from_binary<u32>(sp26::to_binary(std::numeric_limits<u32>::max())) == 4294967295u, "u32 max");
    check(sp26::from_binary<u64>(sp26::to_binary(std::numeric_limits<u64>::max())) == 18446744073709551615ull, "u64 max");

    // 有符号整数边界
    check(sp26::from_binary<i8>(sp26::to_binary(std::numeric_limits<i8>::min())) == -128, "i8 min");
    check(sp26::from_binary<i8>(sp26::to_binary(std::numeric_limits<i8>::max())) == 127, "i8 max");
    check(sp26::from_binary<i16>(sp26::to_binary(std::numeric_limits<i16>::min())) == -32768, "i16 min");
    check(sp26::from_binary<i32>(sp26::to_binary(std::numeric_limits<i32>::min())) == std::numeric_limits<i32>::min(), "i32 min");
    check(sp26::from_binary<i64>(sp26::to_binary(std::numeric_limits<i64>::min())) == std::numeric_limits<i64>::min(), "i64 min");

    // 零值
    check(sp26::from_binary<u32>(sp26::to_binary(static_cast<u32>(0))) == 0, "u32 zero");
    check(sp26::from_binary<i32>(sp26::to_binary(static_cast<i32>(0))) == 0, "i32 zero");
    check(sp26::from_binary<f64>(sp26::to_binary(0.0)) == 0.0, "f64 zero");
    check(sp26::from_binary<f32>(sp26::to_binary(0.0f)) == 0.0f, "f32 zero");

    // 负零（浮点）
    f64 neg_zero = -0.0;
    check(sp26::from_binary<f64>(sp26::to_binary(neg_zero)) == neg_zero, "f64 negative zero");

    // 浮点特殊值
    f64 inf = std::numeric_limits<f64>::infinity();
    f64 neg_inf = -std::numeric_limits<f64>::infinity();
    f64 nan_val = std::numeric_limits<f64>::quiet_NaN();
    f64 min_denorm = std::numeric_limits<f64>::denorm_min();

    check(std::isinf(sp26::from_binary<f64>(sp26::to_binary(inf))), "f64 +inf");
    check(std::isinf(sp26::from_binary<f64>(sp26::to_binary(neg_inf))), "f64 -inf");
    check(std::isnan(sp26::from_binary<f64>(sp26::to_binary(nan_val))), "f64 NaN");
    check(sp26::from_binary<f64>(sp26::to_binary(min_denorm)) == min_denorm, "f64 denorm_min");

    std::cout << "\n";
}

// ============================================================
// 2. 字符串刁钻测试
// ============================================================

void test_string_edge_cases() {
    std::cout << "=== 字符串刁钻测试 ===\n";

    // 空字符串
    check(sp26::from_binary<std::string>(sp26::to_binary(std::string(""))).empty(), "empty string");

    // 单字符
    check(sp26::from_binary<std::string>(sp26::to_binary(std::string("X"))) == "X", "single char");

    // 内嵌 null 字符
    std::string with_null("AB\0CD\0EF", 7);
    auto data = sp26::to_binary(with_null);
    auto result = sp26::from_binary<std::string>(data);
    check(result.size() == 7, "embedded null: size");
    check(result[0] == 'A', "embedded null: [0]");
    check(result[2] == '\0', "embedded null: [2]");
    check(result[3] == 'C', "embedded null: [3]");
    check(result[5] == '\0', "embedded null: [5]");
    check(result[6] == 'E', "embedded null: [6]");

    // Unicode 中文
    std::string chinese = "你好世界！Hello, 世界!";
    check(sp26::from_binary<std::string>(sp26::to_binary(chinese)) == chinese, "Chinese Unicode");

    // Unicode 日文
    std::string japanese = "こんにちは世界";
    check(sp26::from_binary<std::string>(sp26::to_binary(japanese)) == japanese, "Japanese Unicode");

    // Emoji
    std::string emoji = "Hello 🎉🌍🚀!";
    check(sp26::from_binary<std::string>(sp26::to_binary(emoji)) == emoji, "emoji");

    // 长字符串 (10KB)
    std::string long_str(10000, 'Z');
    check(sp26::from_binary<std::string>(sp26::to_binary(long_str)) == long_str, "long string 10KB");

    // 控制字符
    std::string controls = "\x01\x02\x03\x1F\x7F";
    check(sp26::from_binary<std::string>(sp26::to_binary(controls)) == controls, "control chars");

    // wstring
    std::wstring wide = L"Wide String 宽字符串";
    check(sp26::from_binary<std::wstring>(sp26::to_binary(wide)) == wide, "wstring");

    // u16string
    std::u16string u16str = u"UTF-16 🎯";
    check(sp26::from_binary<std::u16string>(sp26::to_binary(u16str)) == u16str, "u16string");

    // u32string
    std::u32string u32str = U"UTF-32 🌟";
    check(sp26::from_binary<std::u32string>(sp26::to_binary(u32str)) == u32str, "u32string");

    // 混合大小字符串连续序列化
    {
        std::string s1 = "short";
        std::string s2 = "";
        std::string s3(500, 'B');
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, s1);
        sp26::serialize(o, s2);
        sp26::serialize(o, s3);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::string r1, r2, r3;
        sp26::deserialize(i, r1);
        sp26::deserialize(i, r2);
        sp26::deserialize(i, r3);
        check(s1 == r1, "mixed sizes: short");
        check(r2.empty(), "mixed sizes: empty");
        check(s3 == r3, "mixed sizes: long");
    }

    std::cout << "\n";
}

// ============================================================
// 3. 二进制格式验证
// ============================================================

struct Point { f64 x, y, z; };
SP_REFLECT(Point, x, y, z)

void test_binary_format() {
    std::cout << "=== 二进制格式验证 ===\n";

    // u8: 1 字节
    auto d8 = sp26::to_binary(static_cast<u8>(0xAB));
    check(d8.size() == 1, "u8 size");
    check(static_cast<u8>(d8[0]) == 0xAB, "u8 byte");

    // u16: 2 字节 (little-endian 验证)
    auto d16 = sp26::to_binary(static_cast<u16>(0xABCD));
    check(d16.size() == 2, "u16 size");

    // u32: 4 字节
    auto d32 = sp26::to_binary(static_cast<u32>(0x12345678));
    check(d32.size() == 4, "u32 size");

    // u64: 8 字节
    auto d64 = sp26::to_binary(static_cast<u64>(0x1122334455667788));
    check(d64.size() == 8, "u64 size");

    // bool: 1 字节
    check(sp26::to_binary(true).size() == 1, "bool true size");
    check(sp26::to_binary(false).size() == 1, "bool false size");

    // string: 4字节长度前缀 + 数据
    auto str_data = sp26::to_binary(std::string("ABCD"));
    // 4 字节长度 (u32) + 4 字节数据
    check(str_data.size() == 8, "string size");

    // vector: 4字节长度前缀 + N个元素
    auto vec_data = sp26::to_binary(std::vector<u32>{1, 2, 3});
    // 4 字节长度(u32) + 3*4 字节数据
    check(vec_data.size() == 16, "vector<u32,3> size");

    // 空 vector: 仅 4 字节长度(0)
    auto empty_vec = sp26::to_binary(std::vector<u32>{});
    check(empty_vec.size() == 4, "empty vector size");

    // struct 序列化大小 = 成员大小之和
    Point p{1.0, 2.0, 3.0};
    auto pt_data = sp26::to_binary(p);
    check(pt_data.size() == 24, "Point size (3*doubles)");

    // StreamPunkTime: 2*i64 = 16 字节
    sp26::StreamPunkTime t{1234567890, 987654321};
    auto t_data = sp26::to_binary(t);
    check(t_data.size() == 16, "StreamPunkTime size");

    // optional 有值: 1字节标志 + 数据
    auto opt_data = sp26::to_binary(std::optional<i32>(42));
    check(opt_data.size() == 5, "optional<i32> size (1+4)");

    // optional 空: 1字节标志
    auto opt_empty = sp26::to_binary(std::optional<i32>{});
    check(opt_empty.size() == 1, "optional empty size");

    // variant: 4字节索引 + 数据
    auto var_data = sp26::to_binary(std::variant<i32, f64>(std::in_place_index<0>, 42));
    check(var_data.size() == 4 + 4, "variant<i32> size (4+4)");

    std::cout << "\n";
}

// ============================================================
// 4. 错误处理
// ============================================================

void test_error_handling() {
    std::cout << "=== 错误处理 ===\n";

    // 空流读取
    try {
        std::stringstream empty_ss;
        sp26::I i(empty_ss);
        u32 val;
        sp26::deserialize(i, val);
        check(false, "empty stream should throw");
    } catch (const sp26::SpDataError&) {
        check(true, "empty stream throws SpDataError");
    } catch (...) {
        check(false, "wrong exception type");
    }

    // 截断的字符串（长度前缀声明10字节，实际只有3字节）
    try {
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, std::string("Hello World!")); // 12 chars
        std::string data = ss.str();
        // 截断：只保留前8字节（4字节长度+4字节数据）
        std::string truncated = data.substr(0, 8);
        std::stringstream ss2(truncated);
        sp26::I i(ss2);
        std::string result;
        sp26::deserialize(i, result);
        check(false, "truncated string should throw");
    } catch (const sp26::SpDataError&) {
        check(true, "truncated string throws SpDataError");
    } catch (...) {
        check(false, "wrong exception type for truncated string");
    }

    // 截断的容器（长度前缀声明5个元素，实际只有1个）
    try {
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, std::vector<u32>{1, 2, 3, 4, 5});
        std::string data = ss.str();
        // 截断：只保留4字节长度+4字节数据
        std::string truncated = data.substr(0, 8);
        std::stringstream ss2(truncated);
        sp26::I i(ss2);
        std::vector<u32> result;
        sp26::deserialize(i, result);
        check(false, "truncated vector should throw");
    } catch (const sp26::SpDataError&) {
        check(true, "truncated vector throws SpDataError");
    } catch (...) {
        check(false, "wrong exception type for truncated vector");
    }

    // variant 无效索引
    try {
        std::stringstream ss;
        sp26::O o(ss);
        // 写入索引 999（超出范围）
        sp26::serialize(o, static_cast<Sz>(999));
        sp26::serialize(o, static_cast<i32>(0));
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::variant<i32, f64, std::string> v;
        sp26::deserialize(i, v);
        check(false, "invalid variant index should throw");
    } catch (const sp26::SpDataError&) {
        check(true, "invalid variant index throws SpDataError");
    } catch (...) {
        check(false, "wrong exception type for invalid variant index");
    }

    // 截断的 optional（缺少标志字节）
    try {
        std::string empty;
        std::stringstream ss(empty);
        sp26::I i(ss);
        std::optional<i32> opt;
        sp26::deserialize(i, opt);
        check(false, "truncated optional should throw");
    } catch (const sp26::SpDataError&) {
        check(true, "truncated optional throws SpDataError");
    } catch (...) {
        check(false, "wrong exception type for truncated optional");
    }

    std::cout << "\n";
}

// ============================================================
// 5. 指针循环与去重
// ============================================================

// 自引用结构体
struct SelfRefNode {
    std::string name;
    std::shared_ptr<SelfRefNode> next;
    std::shared_ptr<SelfRefNode> prev;
};
SP_REFLECT(SelfRefNode, name, next, prev)

void test_pointer_cycles() {
    std::cout << "=== 指针循环与去重 ===\n";

    // 自引用（shared_ptr 指向自己）
    {
        auto node = std::make_shared<SelfRefNode>();
        node->name = "self";
        node->next = node;
        node->prev = node;
        auto data = sp26::to_binary(*node);
        auto result = sp26::from_binary<SelfRefNode>(data);
        check(result.name == "self", "self-ref: name");
        // 反序列化后，result 在栈上，next/prev 指向堆上的新对象
        // 自引用关系在堆对象内部保留
        check(result.next.get() != nullptr, "self-ref: next not null");
        check(result.next.get() == result.prev.get(), "self-ref: next==prev");
        check(result.next->name == "self", "self-ref: next->name");
        check(result.next->next.get() == result.next.get(), "self-ref: next->next is self");
        check(result.next->prev.get() == result.next.get(), "self-ref: next->prev is self");
    }

    // 双向循环（A↔B）
    {
        auto a = std::make_shared<SelfRefNode>();
        a->name = "A";
        auto b = std::make_shared<SelfRefNode>();
        b->name = "B";
        a->next = b;
        a->prev = b;
        b->next = a;
        b->prev = a;
        auto data = sp26::to_binary(*a);
        auto result = sp26::from_binary<SelfRefNode>(data);
        check(result.name == "A", "cycle: A name");
        check(result.next->name == "B", "cycle: A->next is B");
        check(result.next->next->name == "A", "cycle: B->next name is A");
        check(result.next->next.get() == result.next->prev.get(), "cycle: B->next == B->prev");
        check(result.next->next->next.get() == result.next.get(), "cycle: A->next is B heap");
    }

    std::cerr << "  test_pointer_cycles: after cycle test, before shared-same" << std::endl;

    // 多个 shared_ptr 指向同一对象
    {
        auto target = std::make_shared<u32>(42);
        std::shared_ptr<u32> a = target;
        std::shared_ptr<u32> b = target;
        std::shared_ptr<u32> c = target;
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, a);
        sp26::serialize(o, b);
        sp26::serialize(o, c);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::shared_ptr<u32> ra, rb, rc;
        sp26::deserialize(i, ra);
        sp26::deserialize(i, rb);
        sp26::deserialize(i, rc);
        check(*ra == 42, "shared same: ra value");
        check(*rb == 42, "shared same: rb value");
        check(*rc == 42, "shared same: rc value");
        // 三个指针应该指向同一对象
        check(ra.get() == rb.get(), "shared same: ra==rb");
        check(ra.get() == rc.get(), "shared same: ra==rc");
    }

    // 链式共享指针（A→B→C，每个独立序列化）
    {
        auto c_node = std::make_shared<SelfRefNode>();
        c_node->name = "C";
        auto b_node = std::make_shared<SelfRefNode>();
        b_node->name = "B";
        b_node->next = c_node;
        auto a_node = std::make_shared<SelfRefNode>();
        a_node->name = "A";
        a_node->next = b_node;
        auto data = sp26::to_binary(*a_node);
        auto result = sp26::from_binary<SelfRefNode>(data);
        check(result.name == "A", "chain: A");
        check(result.next->name == "B", "chain: B");
        check(result.next->next->name == "C", "chain: C");
        check(result.next->next->next == nullptr, "chain: C->next null");
    }

    // 同一 shared_ptr 在同一个 O 中序列化多次（去重验证）
    {
        auto shared = std::make_shared<u32>(100);
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, shared);
        sp26::serialize(o, shared);
        sp26::serialize(o, shared);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::shared_ptr<u32> r1, r2, r3;
        sp26::deserialize(i, r1);
        sp26::deserialize(i, r2);
        sp26::deserialize(i, r3);
        check(*r1 == 100, "dedup: r1");
        check(r1.get() == r2.get(), "dedup: r1==r2");
        check(r1.get() == r3.get(), "dedup: r1==r3");
    }

    std::cerr << "  test_pointer_cycles: end of function" << std::endl;
    std::cout << "\n";
}

// ============================================================
// 6. 深拷贝刁钻测试
// ============================================================

struct DeepNode {
    std::string label;
    std::shared_ptr<DeepNode> child;
    std::shared_ptr<DeepNode> sibling;
    u32* rawPtr = nullptr;
};
SP_REFLECT(DeepNode, label, child, sibling, rawPtr)

void test_deep_copy_edge_cases() {
    std::cout << "=== 深拷贝刁钻测试 ===\n";

    sp26::DeepCopier dc;

    // 自引用结构体深拷贝
    {
        auto orig = std::make_shared<DeepNode>();
        orig->label = "root";
        orig->child = orig;  // 自引用
        std::shared_ptr<DeepNode> copy;
        sp26::deepCopy(dc, copy, orig);
        check(copy->label == "root", "dc self-ref: label");
        check(copy->child.get() == copy.get(), "dc self-ref: child is self");
        check(copy.get() != orig.get(), "dc self-ref: different object");
    }

    dc.clear();

    // 循环引用深拷贝
    {
        auto a = std::make_shared<DeepNode>();
        a->label = "A";
        auto b = std::make_shared<DeepNode>();
        b->label = "B";
        a->child = b;
        b->child = a;  // A→B→A 循环
        std::shared_ptr<DeepNode> copy;
        sp26::deepCopy(dc, copy, a);
        check(copy->label == "A", "dc cycle: A");
        check(copy->child->label == "B", "dc cycle: B");
        check(copy->child->child.get() == copy.get(), "dc cycle: B->child is A");
        check(copy.get() != a.get(), "dc cycle: different from orig");
        check(copy->child.get() != b.get(), "dc cycle: child different from orig");
    }

    dc.clear();

    // 钻石依赖（Diamond dependency）
    {
        auto bottom = std::make_shared<DeepNode>();
        bottom->label = "bottom";
        auto left = std::make_shared<DeepNode>();
        left->label = "left";
        left->child = bottom;
        auto right = std::make_shared<DeepNode>();
        right->label = "right";
        right->child = bottom;
        auto top = std::make_shared<DeepNode>();
        top->label = "top";
        top->child = left;
        top->sibling = right;
        std::shared_ptr<DeepNode> copy;
        sp26::deepCopy(dc, copy, top);
        check(copy->label == "top", "dc diamond: top");
        check(copy->child->label == "left", "dc diamond: left");
        check(copy->sibling->label == "right", "dc diamond: right");
        // left 和 right 的 child 应该指向同一个 bottom 副本
        check(copy->child->child.get() == copy->sibling->child.get(), "dc diamond: shared bottom");
        check(copy->child->child->label == "bottom", "dc diamond: bottom");
    }

    dc.clear();

    // raw pointer 深拷贝
    {
        DeepNode orig;
        orig.label = "raw_test";
        orig.rawPtr = new u32(77);
        DeepNode copy;
        sp26::deepCopy(dc, copy, orig);
        check(copy.label == "raw_test", "dc raw: label");
        check(copy.rawPtr != nullptr, "dc raw: not null");
        check(copy.rawPtr != orig.rawPtr, "dc raw: different pointer");
        check(*copy.rawPtr == 77, "dc raw: value");
        delete copy.rawPtr;
        delete orig.rawPtr;
    }

    dc.clear();

    // 混合 shared_ptr 和 unique_ptr
    {
        auto sptr_orig = std::make_shared<f64>(3.14159);
        std::shared_ptr<f64> sptr_copy;
        sp26::deepCopy(dc, sptr_copy, sptr_orig);
        check(*sptr_copy == 3.14159, "dc mix: shared_ptr");

        auto uptr_orig = std::make_unique<std::string>("hello");
        std::unique_ptr<std::string> uptr_copy;
        sp26::deepCopy(dc, uptr_copy, uptr_orig);
        check(*uptr_copy == "hello", "dc mix: unique_ptr");
    }

    std::cout << "\n";
}

// ============================================================
// 7. 容器刁钻测试
// ============================================================

void test_container_edge_cases() {
    std::cout << "=== 容器刁钻测试 ===\n";

    // 大容器 (10000 元素)
    {
        std::vector<i32> large(10000);
        std::iota(large.begin(), large.end(), 0);
        auto result = sp26::from_binary<std::vector<i32>>(sp26::to_binary(large));
        check(result.size() == 10000, "large vector: size");
        check(result[0] == 0, "large vector: [0]");
        check(result[5000] == 5000, "large vector: [5000]");
        check(result[9999] == 9999, "large vector: [9999]");
    }

    // 嵌套容器 3 层
    {
        std::vector<std::vector<std::vector<i32>>> nested3d = {
            {{1, 2}, {3, 4}},
            {{5, 6}, {7, 8}}
        };
        auto result = sp26::from_binary<decltype(nested3d)>(sp26::to_binary(nested3d));
        check(result.size() == 2, "nested3d: outer size");
        check(result[0].size() == 2, "nested3d: mid size");
        check(result[0][0].size() == 2, "nested3d: inner size");
        check(result[0][0][0] == 1, "nested3d: [0][0][0]");
        check(result[1][1][1] == 8, "nested3d: [1][1][1]");
    }

    // map 大键值
    {
        std::map<i32, std::string> big_map;
        for (int i = 0; i < 100; ++i) {
            big_map[i] = "value_" + std::to_string(i);
        }
        auto result = sp26::from_binary<decltype(big_map)>(sp26::to_binary(big_map));
        check(result.size() == 100, "big map: size");
        check(result[0] == "value_0", "big map: [0]");
        check(result[50] == "value_50", "big map: [50]");
        check(result[99] == "value_99", "big map: [99]");
    }

    // map 嵌套容器值
    {
        std::map<std::string, std::vector<f64>> complex_map;
        complex_map["a"] = {1.1, 2.2};
        complex_map["b"] = {3.3, 4.4, 5.5};
        auto result = sp26::from_binary<decltype(complex_map)>(sp26::to_binary(complex_map));
        check(result.size() == 2, "map<vector>: size");
        check(result["a"].size() == 2, "map<vector>: a size");
        check(compare_floating(result["a"][0], 1.1), "map<vector>: a[0]");
        check(result["b"].size() == 3, "map<vector>: b size");
        check(compare_floating(result["b"][2], 5.5), "map<vector>: b[2]");
    }

    // array 容器
    {
        std::array<f64, 5> arr = {0.1, 0.2, 0.3, 0.4, 0.5};
        auto result = sp26::from_binary<decltype(arr)>(sp26::to_binary(arr));
        check(result.size() == 5, "array: size");
        check(compare_floating(result[0], 0.1), "array: [0]");
        check(compare_floating(result[4], 0.5), "array: [4]");
    }

    // bitset 各种大小
    {
        auto test_bitset = [](auto N) {
            std::bitset<N> bs;
            bs.set(0);
            bs.set(N-1);
            auto result = sp26::from_binary<std::bitset<N>>(sp26::to_binary(bs));
            return result[0] && result[N-1];
        };
        check(test_bitset(std::integral_constant<size_t, 1>{}), "bitset<1>");
        check(test_bitset(std::integral_constant<size_t, 7>{}), "bitset<7>");
        check(test_bitset(std::integral_constant<size_t, 31>{}), "bitset<31>");
        check(test_bitset(std::integral_constant<size_t, 64>{}), "bitset<64>");
        check(test_bitset(std::integral_constant<size_t, 255>{}), "bitset<255>");
    }

    // deque 大容器
    {
        std::deque<std::string> dq;
        for (int i = 0; i < 500; ++i) dq.push_back("item_" + std::to_string(i));
        auto result = sp26::from_binary<decltype(dq)>(sp26::to_binary(dq));
        check(result.size() == 500, "deque: size");
        check(result.front() == "item_0", "deque: front");
        check(result.back() == "item_499", "deque: back");
    }

    // set 排序验证
    {
        std::set<i32> s = {5, 3, 1, 4, 2};
        auto result = sp26::from_binary<decltype(s)>(sp26::to_binary(s));
        check(result.size() == 5, "set: size");
        i32 expected = 1;
        for (auto v : result) {
            check(v == expected, "set: " + std::to_string(v));
            ++expected;
        }
    }

    // forward_list
    {
        std::forward_list<u32> fl = {100, 200, 300};
        auto result = sp26::from_binary<decltype(fl)>(sp26::to_binary(fl));
        auto it = result.begin();
        check(*it == 100, "forward_list: [0]");
        ++it;
        check(*it == 200, "forward_list: [1]");
        ++it;
        check(*it == 300, "forward_list: [2]");
    }

    // unordered_set 元素验证
    {
        std::unordered_set<std::string> us = {"red", "green", "blue"};
        auto result = sp26::from_binary<decltype(us)>(sp26::to_binary(us));
        check(result.size() == 3, "unordered_set: size");
        check(result.count("red") == 1, "unordered_set: red");
        check(result.count("green") == 1, "unordered_set: green");
        check(result.count("blue") == 1, "unordered_set: blue");
    }

    std::cout << "\n";
}

// ============================================================
// 8. 结构体嵌套与 SP_REFLECT
// ============================================================

// 深层嵌套结构体
struct Level3 {
    f64 value = 0.0;
};
SP_REFLECT(Level3, value)

struct Level2 {
    i32 id = 0;
    Level3 child;
    std::string name;
};
SP_REFLECT(Level2, id, child, name)

struct Level1 {
    u64 timestamp = 0;
    Level2 middle;
    std::vector<Level2> siblings;
    bool active = false;
};
SP_REFLECT(Level1, timestamp, middle, siblings, active)

// 多成员结构体
struct ManyMembers {
    u8  f1  = 0;
    u16 f2  = 0;
    u32 f3  = 0;
    u64 f4  = 0;
    i8  f5  = 0;
    i16 f6  = 0;
    i32 f7  = 0;
    i64 f8  = 0;
    f32 f9  = 0;
    f64 f10 = 0;
    bool f11 = false;
    char f12 = 0;
    std::string f13;
    std::string f14;
};
SP_REFLECT(ManyMembers, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14)

// 全指针类型结构体
struct PointerBundle {
    std::shared_ptr<u32> sptr;
    std::unique_ptr<f64> uptr;
    i32* rawPtr = nullptr;
};
SP_REFLECT(PointerBundle, sptr, uptr, rawPtr)

void test_struct_edge_cases() {
    std::cout << "=== 结构体嵌套与 SP_REFLECT ===\n";

    // 深层嵌套 3 层
    {
        Level1 l1;
        l1.timestamp = 1234567890123;
        l1.middle.id = 42;
        l1.middle.child.value = 3.14159;
        l1.middle.name = "middle";
        l1.siblings = {
            Level2{1, Level3{1.1}, "sib1"},
            Level2{2, Level3{2.2}, "sib2"}
        };
        l1.active = true;
        auto data = sp26::to_binary(l1);
        auto result = sp26::from_binary<Level1>(data);
        check(result.timestamp == 1234567890123, "nest3: timestamp");
        check(result.middle.id == 42, "nest3: middle.id");
        check(compare_floating(result.middle.child.value, 3.14159), "nest3: child.value");
        check(result.middle.name == "middle", "nest3: middle.name");
        check(result.siblings.size() == 2, "nest3: siblings size");
        check(result.siblings[1].name == "sib2", "nest3: siblings[1].name");
        check(result.active == true, "nest3: active");
    }

    // 多成员结构体 (14 个字段)
    {
        ManyMembers m;
        m.f1 = 255;
        m.f2 = 65535;
        m.f3 = 4294967295u;
        m.f4 = 18446744073709551615ull;
        m.f5 = -128;
        m.f6 = -32768;
        m.f7 = -2147483648;
        m.f8 = std::numeric_limits<i64>::min();
        m.f9 = 3.14f;
        m.f10 = 2.718281828;
        m.f11 = true;
        m.f12 = 'Z';
        m.f13 = "Hello";
        m.f14 = "World";
        auto result = sp26::from_binary<ManyMembers>(sp26::to_binary(m));
        check(result.f1 == 255, "many: f1");
        check(result.f2 == 65535, "many: f2");
        check(result.f3 == 4294967295u, "many: f3");
        check(result.f4 == 18446744073709551615ull, "many: f4");
        check(result.f5 == -128, "many: f5");
        check(result.f6 == -32768, "many: f6");
        check(result.f7 == -2147483648, "many: f7");
        check(result.f8 == std::numeric_limits<i64>::min(), "many: f8");
        check(compare_floating(result.f9, 3.14f), "many: f9");
        check(compare_floating(result.f10, 2.718281828), "many: f10");
        check(result.f11 == true, "many: f11");
        check(result.f12 == 'Z', "many: f12");
        check(result.f13 == "Hello", "many: f13");
        check(result.f14 == "World", "many: f14");
    }

    // 全指针类型结构体
    {
        PointerBundle pb;
        pb.sptr = std::make_shared<u32>(42);
        pb.uptr = std::make_unique<f64>(3.14159);
        pb.rawPtr = new i32(-100);
        auto data = sp26::to_binary(pb);
        auto result = sp26::from_binary<PointerBundle>(data);
        check(result.sptr != nullptr, "ptr bundle: sptr not null");
        check(*result.sptr == 42, "ptr bundle: sptr value");
        check(result.uptr != nullptr, "ptr bundle: uptr not null");
        check(compare_floating(*result.uptr, 3.14159), "ptr bundle: uptr value");
        check(result.rawPtr != nullptr, "ptr bundle: rawPtr not null");
        check(*result.rawPtr == -100, "ptr bundle: rawPtr value");
        delete pb.rawPtr;
    }

    std::cout << "\n";
}

// ============================================================
// 9. Optional / Tuple / Variant 刁钻
// ============================================================

void test_optional_tuple_variant_edge() {
    std::cout << "=== Optional/Tuple/Variant 刁钻 ===\n";

    // optional<optional<T>>
    {
        std::optional<std::optional<i32>> nested_opt = std::optional<i32>(42);
        auto result = sp26::from_binary<decltype(nested_opt)>(sp26::to_binary(nested_opt));
        check(result.has_value(), "nested optional: outer has_value");
        check(result->has_value(), "nested optional: inner has_value");
        check(**result == 42, "nested optional: value");
    }

    // optional<optional<T>> 内层为空
    {
        std::optional<std::optional<i32>> nested_opt = std::optional<i32>{};
        auto result = sp26::from_binary<decltype(nested_opt)>(sp26::to_binary(nested_opt));
        check(result.has_value(), "nested opt empty inner: outer has_value");
        check(!result->has_value(), "nested opt empty inner: inner empty");
    }

    // optional<optional<T>> 外层为空
    {
        std::optional<std::optional<i32>> empty_outer;
        auto result = sp26::from_binary<decltype(empty_outer)>(sp26::to_binary(empty_outer));
        check(!result.has_value(), "nested opt empty outer: outer empty");
    }

    // optional<vector<T>>
    {
        std::optional<std::vector<i32>> opt_vec = std::vector<i32>{1, 2, 3};
        auto result = sp26::from_binary<decltype(opt_vec)>(sp26::to_binary(opt_vec));
        check(result.has_value(), "optional<vector>: has_value");
        check(result->size() == 3, "optional<vector>: size");
        check((*result)[0] == 1, "optional<vector>: [0]");
    }

    // tuple 多类型
    {
        auto t = std::make_tuple(i32(42), f64(3.14), std::string("hello"), true, u8(255));
        auto result = sp26::from_binary<decltype(t)>(sp26::to_binary(t));
        check(std::get<0>(result) == 42, "tuple: i32");
        check(compare_floating(std::get<1>(result), 3.14), "tuple: f64");
        check(std::get<2>(result) == "hello", "tuple: string");
        check(std::get<3>(result) == true, "tuple: bool");
        check(std::get<4>(result) == 255, "tuple: u8");
    }

    // variant 大类型集
    {
        std::variant<i32, f64, std::string, bool, u8> v = std::string("variant test");
        auto result = sp26::from_binary<decltype(v)>(sp26::to_binary(v));
        check(result.index() == 2, "variant: index");
        check(std::get<std::string>(result) == "variant test", "variant: value");
    }

    // variant 切换不同类型
    {
        using V = std::variant<i32, f64, std::string>;
        {
            V v1 = 42;
            auto r1 = sp26::from_binary<V>(sp26::to_binary(v1));
            check(r1.index() == 0, "variant switch: i32 idx");
            check(std::get<0>(r1) == 42, "variant switch: i32 val");
        }
        {
            V v2 = 3.14159;
            auto r2 = sp26::from_binary<V>(sp26::to_binary(v2));
            check(r2.index() == 1, "variant switch: f64 idx");
            check(compare_floating(std::get<1>(r2), 3.14159), "variant switch: f64 val");
        }
        {
            V v3 = std::string("variant");
            auto r3 = sp26::from_binary<V>(sp26::to_binary(v3));
            check(r3.index() == 2, "variant switch: string idx");
            check(std::get<2>(r3) == "variant", "variant switch: string val");
        }
    }

    std::cout << "\n";
}

// ============================================================
// 10. Chrono 刁钻
// ============================================================

void test_chrono_edge_cases() {
    std::cout << "=== Chrono 刁钻 ===\n";

    // 零 duration
    {
        auto zero = std::chrono::seconds(0);
        auto result = sp26::from_binary<decltype(zero)>(sp26::to_binary(zero));
        check(result.count() == 0, "chrono: zero seconds");
    }

    // 负 duration
    {
        auto neg = std::chrono::milliseconds(-5000);
        auto result = sp26::from_binary<decltype(neg)>(sp26::to_binary(neg));
        check(result.count() == -5000, "chrono: negative ms");
    }

    // 大 duration (接近 i64 边界)
    {
        auto big = std::chrono::nanoseconds(9223372036854775807);
        auto result = sp26::from_binary<decltype(big)>(sp26::to_binary(big));
        check(result.count() == 9223372036854775807, "chrono: near max ns");
    }

    // 最小 duration
    {
        auto min_val = std::chrono::nanoseconds(std::numeric_limits<i64>::min() + 1);
        auto result = sp26::from_binary<decltype(min_val)>(sp26::to_binary(min_val));
        check(result.count() == std::numeric_limits<i64>::min() + 1, "chrono: near min ns");
    }

    // time_point epoch
    {
        auto epoch = std::chrono::system_clock::time_point{};
        auto result = sp26::from_binary<decltype(epoch)>(sp26::to_binary(epoch));
        check(result.time_since_epoch().count() == 0, "chrono: epoch");
    }

    // 微秒精度
    {
        auto us = std::chrono::microseconds(1234567);
        auto result = sp26::from_binary<decltype(us)>(sp26::to_binary(us));
        check(result.count() == 1234567, "chrono: microseconds");
    }

    std::cout << "\n";
}

// ============================================================
// 11. Enum 刁钻
// ============================================================

enum class BigFlagEnum : u64 {
    NONE   = 0,
    BIT0   = 1ull << 0,
    BIT32  = 1ull << 32,
    BIT63  = 1ull << 63,
    ALL    = 0xFFFFFFFFFFFFFFFFull
};

enum class SignedEnum : i16 {
    MIN = -32768,
    NEG = -1,
    ZERO = 0,
    MAX = 32767
};

void test_enum_edge_cases() {
    std::cout << "=== Enum 刁钻 ===\n";

    // 大位标志枚举
    {
        auto v = BigFlagEnum::BIT63;
        auto result = sp26::from_binary<BigFlagEnum>(sp26::to_binary(v));
        check(result == BigFlagEnum::BIT63, "enum: bit63");
    }
    {
        auto v = BigFlagEnum::ALL;
        auto result = sp26::from_binary<BigFlagEnum>(sp26::to_binary(v));
        check(result == BigFlagEnum::ALL, "enum: all bits");
    }

    // 有符号枚举边界
    {
        auto v = SignedEnum::MIN;
        auto result = sp26::from_binary<SignedEnum>(sp26::to_binary(v));
        check(result == SignedEnum::MIN, "enum: signed min");
    }
    {
        auto v = SignedEnum::MAX;
        auto result = sp26::from_binary<SignedEnum>(sp26::to_binary(v));
        check(result == SignedEnum::MAX, "enum: signed max");
    }

    std::cout << "\n";
}

// ============================================================
// 12. StreamPunkTime 刁钻
// ============================================================

void test_stream_punk_time_edge() {
    std::cout << "=== StreamPunkTime 刁钻 ===\n";

    // 最大值
    {
        sp26::StreamPunkTime t;
        t.sec = std::numeric_limits<i64>::max();
        t.attoSec = std::numeric_limits<i64>::max();
        auto result = sp26::from_binary<sp26::StreamPunkTime>(sp26::to_binary(t));
        check(result.sec == std::numeric_limits<i64>::max(), "spt: max sec");
        check(result.attoSec == std::numeric_limits<i64>::max(), "spt: max attoSec");
    }

    // 最小值
    {
        sp26::StreamPunkTime t;
        t.sec = std::numeric_limits<i64>::min();
        t.attoSec = std::numeric_limits<i64>::min();
        auto result = sp26::from_binary<sp26::StreamPunkTime>(sp26::to_binary(t));
        check(result.sec == std::numeric_limits<i64>::min(), "spt: min sec");
        check(result.attoSec == std::numeric_limits<i64>::min(), "spt: min attoSec");
    }

    // 负秒
    {
        sp26::StreamPunkTime t;
        t.sec = -1;
        t.attoSec = 500000000;
        auto result = sp26::from_binary<sp26::StreamPunkTime>(sp26::to_binary(t));
        check(result.sec == -1, "spt: negative sec");
        check(result.attoSec == 500000000, "spt: attoSec");
    }

    std::cout << "\n";
}

// ============================================================
// 13. filesystem::path 刁钻
// ============================================================

void test_path_edge_cases() {
    std::cout << "=== filesystem::path 刁钻 ===\n";

    // 根路径
    {
        std::filesystem::path root = "/";
        auto result = sp26::from_binary<std::filesystem::path>(sp26::to_binary(root));
        check(result == "/", "path: root");
    }

    // 相对路径
    {
        std::filesystem::path rel = "../../foo/bar/../baz";
        auto result = sp26::from_binary<std::filesystem::path>(sp26::to_binary(rel));
        check(result.string() == rel.string(), "path: relative");
    }

    // 包含 Unicode 的路径
    {
        std::filesystem::path uni = "/home/user/文档/图片";
        auto result = sp26::from_binary<std::filesystem::path>(sp26::to_binary(uni));
        check(result.string() == uni.string(), "path: unicode");
    }

    // 长路径
    {
        std::string long_path(500, 'a');
        std::filesystem::path lp = "/" + long_path + "/" + long_path;
        auto result = sp26::from_binary<std::filesystem::path>(sp26::to_binary(lp));
        check(result.string() == lp.string(), "path: long");
    }

    std::cout << "\n";
}

// ============================================================
// 14. atomic 刁钻
// ============================================================

void test_atomic_edge_cases() {
    std::cout << "=== atomic 刁钻 ===\n";

    // 零值
    {
        std::atomic<i32> v(0);
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, v);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::atomic<i32> result(0);
        sp26::deserialize(i, result);
        check(result.load() == 0, "atomic: zero");
    }

    // 负值
    {
        std::atomic<i64> v(-999999999);
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, v);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::atomic<i64> result(0);
        sp26::deserialize(i, result);
        check(result.load() == -999999999, "atomic: negative");
    }

    // 大值
    {
        std::atomic<u64> v(18446744073709551615ull);
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, v);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::atomic<u64> result(0);
        sp26::deserialize(i, result);
        check(result.load() == 18446744073709551615ull, "atomic: max u64");
    }

    std::cout << "\n";
}

// ============================================================
// 15. TypeDesc 刁钻
// ============================================================

void test_typedesc_edge_cases() {
    std::cout << "=== TypeDesc 刁钻 ===\n";

    // 所有基本类型
    auto check_type = [](auto desc, const char* name) {
        check(desc.size() > 0, std::string("typedesc ") + name + " non-empty");
    };
    check_type(sp26::TypeDesc<u8>::v, "u8");
    check_type(sp26::TypeDesc<u16>::v, "u16");
    check_type(sp26::TypeDesc<u32>::v, "u32");
    check_type(sp26::TypeDesc<u64>::v, "u64");
    check_type(sp26::TypeDesc<i8>::v, "i8");
    check_type(sp26::TypeDesc<i16>::v, "i16");
    check_type(sp26::TypeDesc<i32>::v, "i32");
    check_type(sp26::TypeDesc<i64>::v, "i64");
    check_type(sp26::TypeDesc<f32>::v, "f32");
    check_type(sp26::TypeDesc<f64>::v, "f64");
    check_type(sp26::TypeDesc<bool>::v, "bool");
    check_type(sp26::TypeDesc<char>::v, "char");

    // 深层嵌套 TypeDesc
    {
        using T = std::map<std::string, std::vector<std::optional<std::variant<i32, f64, std::string>>>>;
        auto desc = sp26::TypeDesc<T>::v;
        check(desc.size() > 5, "deep nested TypeDesc non-empty");
    }

    // TypeDesc for shared_ptr, unique_ptr, weak_ptr
    {
        auto sptr_desc = sp26::TypeDesc<sp26::Sptr<std::string>>::v;
        check(sptr_desc[0] == sp26::E_type::sptr, "typedesc sptr");
        auto uptr_desc = sp26::TypeDesc<sp26::Uptr<f64>>::v;
        check(uptr_desc[0] == sp26::E_type::uptr, "typedesc uptr");
        auto wptr_desc = sp26::TypeDesc<sp26::Wptr<i32>>::v;
        check(wptr_desc[0] == sp26::E_type::wptr, "typedesc wptr");
    }

    std::cout << "\n";
}

// ============================================================
// 16. 连续序列化/反序列化
// ============================================================

void test_sequential_serialization() {
    std::cout << "=== 连续序列化/反序列化 ===\n";

    // 混合类型连续序列化
    {
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, static_cast<u8>(255));
        sp26::serialize(o, static_cast<i32>(-42));
        sp26::serialize(o, std::string("Hello"));
        sp26::serialize(o, static_cast<f64>(3.14159));
        sp26::serialize(o, true);
        sp26::serialize(o, std::vector<i32>{1, 2, 3});

        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        u8 a; i32 b; std::string c; f64 d; bool e; std::vector<i32> f;
        sp26::deserialize(i, a);
        sp26::deserialize(i, b);
        sp26::deserialize(i, c);
        sp26::deserialize(i, d);
        sp26::deserialize(i, e);
        sp26::deserialize(i, f);

        check(a == 255, "seq: u8");
        check(b == -42, "seq: i32");
        check(c == "Hello", "seq: string");
        check(compare_floating(d, 3.14159), "seq: f64");
        check(e == true, "seq: bool");
        check(f.size() == 3, "seq: vector size");
        check(f[2] == 3, "seq: vector[2]");
    }

    // 同一 O 对象复用（clear 后重新用）
    {
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, static_cast<u32>(1));
        sp26::serialize(o, static_cast<u32>(2));
        o.clear();
        auto pos1 = ss.str().size();
        sp26::serialize(o, static_cast<u32>(3));
        sp26::serialize(o, static_cast<u32>(4));
        auto pos2 = ss.str().size();
        check(pos2 > pos1, "O reuse: more data written");
    }

    std::cout << "\n";
}

// ============================================================
// 17. 版本号刁钻
// ============================================================

void test_version_edge_cases() {
    std::cout << "=== 版本号刁钻 ===\n";

    // 零版本
    check(sp26::makeVersion(0, 0, 0) == 0, "version: all zero");
    check(sp26::makeVersion(0, 0, 0, 0) == 0, "version: all zero custom");

    // 大版本号
    check(sp26::makeVersion(255, 255, 255, 255) != 0, "version: max components");

    // 提取验证
    auto v = sp26::makeVersion(1, 2, 3, 4);
    check(sp26::getVerMajor(v) == 1, "version: get major");
    check(sp26::getVerMinor(v) == 2, "version: get minor");
    check(sp26::getVerPatch(v) == 3, "version: get patch");
    check(sp26::getVerCustom(v) == 4, "version: get custom");

    // StreamPunkVer 非零
    check(sp26::StreamPunkVer != 0, "version: StreamPunkVer non-zero");

    std::cout << "\n";
}

// ============================================================
// 18. memberTuple 刁钻
// ============================================================

struct TupleTest {
    i32 a = 10;
    f64 b = 20.0;
    std::string c = "test";
    bool d = true;
};
SP_REFLECT(TupleTest, a, b, c, d)

void test_member_tuple_edge() {
    std::cout << "=== memberTuple 刁钻 ===\n";

    TupleTest tt{42, 3.14, "hello", false};
    auto t = memberTuple(tt);
    check(std::get<0>(t) == 42, "memberTuple: a");
    check(compare_floating(std::get<1>(t), 3.14), "memberTuple: b");
    check(std::get<2>(t) == "hello", "memberTuple: c");
    check(std::get<3>(t) == false, "memberTuple: d");

    // 修改通过 tuple 引用
    std::get<0>(t) = 100;
    check(tt.a == 100, "memberTuple: modify through tuple");

    std::cout << "\n";
}

// ============================================================
// 19. span / string_view 刁钻
// ============================================================

void test_span_edge_cases() {
    std::cout << "=== span / string_view 刁钻 ===\n";

    // 空 span
    {
        std::vector<i32> empty;
        std::span<const i32> s(empty);
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, s);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::vector<i32> result;
        sp26::deserialize(i, result);
        check(result.empty(), "span: empty");
    }

    // string_view
    {
        std::string_view sv = "Hello, string_view!";
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, sv);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::string result;
        sp26::deserialize(i, result);
        check(result == "Hello, string_view!", "string_view: round-trip");
    }

    std::cout << "\n";
}

// ============================================================
// 20. 空指针与空容器
// ============================================================

void test_null_and_empty() {
    std::cout << "=== 空指针与空容器 ===\n";

    // null shared_ptr
    {
        std::shared_ptr<i32> null_sptr;
        auto data = sp26::to_binary(null_sptr);
        auto result = sp26::from_binary<std::shared_ptr<i32>>(data);
        check(result == nullptr, "null shared_ptr");
    }

    // null unique_ptr
    {
        std::unique_ptr<f64> null_uptr;
        auto data = sp26::to_binary(null_uptr);
        auto result = sp26::from_binary<std::unique_ptr<f64>>(data);
        check(result == nullptr, "null unique_ptr");
    }

    // null raw pointer
    {
        i32* null_raw = nullptr;
        auto data = sp26::to_binary(null_raw);
        auto result = sp26::from_binary<i32*>(data);
        check(result == nullptr, "null raw ptr");
    }

    // 空容器连续序列化
    {
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, std::vector<u8>{});
        sp26::serialize(o, std::deque<i32>{});
        sp26::serialize(o, std::list<std::string>{});
        sp26::serialize(o, std::set<f64>{});
        sp26::serialize(o, std::map<i32, bool>{});
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::vector<u8> rv; std::deque<i32> rd; std::list<std::string> rl;
        std::set<f64> rs; std::map<i32, bool> rm;
        sp26::deserialize(i, rv);
        sp26::deserialize(i, rd);
        sp26::deserialize(i, rl);
        sp26::deserialize(i, rs);
        sp26::deserialize(i, rm);
        check(rv.empty(), "empty: vector");
        check(rd.empty(), "empty: deque");
        check(rl.empty(), "empty: list");
        check(rs.empty(), "empty: set");
        check(rm.empty(), "empty: map");
    }

    std::cout << "\n";
}

// ============================================================
// 21. 多类型混合 stress
// ============================================================

void test_mixed_stress() {
    std::cout << "=== 多类型混合 stress ===\n";

    // 一次性序列化 20 种不同类型
    {
        std::stringstream ss;
        sp26::O o(ss);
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
        sp26::serialize(o, std::vector<i32>{10, 20, 30});
        sp26::serialize(o, std::optional<i32>(99));
        sp26::serialize(o, std::optional<i32>{});
        sp26::serialize(o, std::chrono::seconds(3600));
        sp26::serialize(o, std::filesystem::path("/tmp/test"));
        sp26::serialize(o, BigFlagEnum::BIT32);
        sp26::serialize(o, std::make_shared<u32>(777));

        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        u8 v1; u16 v2; u32 v3; u64 v4; i8 v5; i16 v6; i32 v7; i64 v8;
        f32 v9; f64 v10; bool v11; char v12; std::string v13;
        std::vector<i32> v14; std::optional<i32> v15; std::optional<i32> v16;
        std::chrono::seconds v17; std::filesystem::path v18;
        BigFlagEnum v19; std::shared_ptr<u32> v20;

        sp26::deserialize(i, v1); sp26::deserialize(i, v2);
        sp26::deserialize(i, v3); sp26::deserialize(i, v4);
        sp26::deserialize(i, v5); sp26::deserialize(i, v6);
        sp26::deserialize(i, v7); sp26::deserialize(i, v8);
        sp26::deserialize(i, v9); sp26::deserialize(i, v10);
        sp26::deserialize(i, v11); sp26::deserialize(i, v12);
        sp26::deserialize(i, v13); sp26::deserialize(i, v14);
        sp26::deserialize(i, v15); sp26::deserialize(i, v16);
        sp26::deserialize(i, v17); sp26::deserialize(i, v18);
        sp26::deserialize(i, v19); sp26::deserialize(i, v20);

        check(v1 == 1, "mix20: u8");
        check(v3 == 3, "mix20: u32");
        check(v8 == -8, "mix20: i64");
        check(compare_floating(v10, 2.5), "mix20: f64");
        check(v11 == true, "mix20: bool");
        check(v13 == "mixed", "mix20: string");
        check(v14.size() == 3, "mix20: vector");
        check(v15.has_value() && *v15 == 99, "mix20: optional has");
        check(!v16.has_value(), "mix20: optional empty");
        check(v17.count() == 3600, "mix20: chrono");
        check(v18 == "/tmp/test", "mix20: path");
        check(v19 == BigFlagEnum::BIT32, "mix20: enum");
        check(v20 != nullptr && *v20 == 777, "mix20: shared_ptr");
    }

    std::cout << "\n";
}

// ============================================================
// 主函数
// ============================================================

int main() {
    std::cerr << "main() entered" << std::endl;
    std::cout << "============================================\n";
    std::cout << "  stream-punk_for_cpp26 - 全面刁钻测试\n";
    std::cout << "============================================\n\n";
    std::cerr << "header printed" << std::endl;

    test_boundary_values(); std::cout << std::flush;
    test_string_edge_cases(); std::cout << std::flush;
    test_binary_format(); std::cout << std::flush;
    test_error_handling(); std::cout << std::flush;
    test_pointer_cycles(); std::cout << std::flush;
    std::cerr << "=== test_pointer_cycles done ===" << std::endl;
    test_deep_copy_edge_cases(); std::cout << std::flush;
    test_container_edge_cases(); std::cout << std::flush;
    test_struct_edge_cases(); std::cout << std::flush;
    test_optional_tuple_variant_edge(); std::cout << std::flush;
    test_chrono_edge_cases(); std::cout << std::flush;
    test_enum_edge_cases(); std::cout << std::flush;
    test_stream_punk_time_edge(); std::cout << std::flush;
    test_path_edge_cases(); std::cout << std::flush;
    test_atomic_edge_cases(); std::cout << std::flush;
    test_typedesc_edge_cases(); std::cout << std::flush;
    test_sequential_serialization(); std::cout << std::flush;
    test_version_edge_cases(); std::cout << std::flush;
    test_member_tuple_edge(); std::cout << std::flush;
    test_span_edge_cases(); std::cout << std::flush;
    test_null_and_empty(); std::cout << std::flush;
    test_mixed_stress(); std::cout << std::flush;

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";

    return failed > 0 ? 1 : 0;
}