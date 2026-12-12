// stream-punk_for_cpp26 — 刁钻测试：已修复缺陷的回归验证
//
// 这些用例此前会触发「编译错误 / 链接错误」，现应能正常编译并往返成功：
//   - vector<bool>        代理迭代器之前无法绑定 T&
//   - variant(monostate)  之前缺少 std::monostate 的 write/read
//   - steady_clock::time_point  之前只特化 system_clock，链接失败
//   - atomic<T>           之前 from_binary 按值返回导致拷贝构造被删除，
//                         现通过就地反序列化 from_binary(data, out) 支持
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <vector>
#include <variant>
#include <atomic>
#include <chrono>

using namespace sp26;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

void test_vector_bool() {
    std::cout << "=== vector<bool> ===\n";
    std::vector<bool> vb{true, false, true, false, true};
    auto r = from_binary<std::vector<bool>>(to_binary(vb));
    check(r == vb, "vector<bool> 往返一致");
    std::vector<bool> empty;
    check(from_binary<std::vector<bool>>(to_binary(empty)).empty(), "vector<bool> 空");
    std::cout << "\n";
}

void test_monostate() {
    std::cout << "=== variant(monostate) ===\n";
    using V = std::variant<std::monostate, int, std::string>;
    {
        V v; // 默认 index 0 = monostate
        auto r = from_binary<V>(to_binary(v));
        check(r.index() == 0 && std::holds_alternative<std::monostate>(r),
              "monostate 替代类型往返");
    }
    {
        V v = 42;
        auto r = from_binary<V>(to_binary(v));
        check(r.index() == 1 && std::get<int>(r) == 42, "index 1 整数往返");
    }
    {
        V v = std::string("hi");
        auto r = from_binary<V>(to_binary(v));
        check(r.index() == 2 && std::get<std::string>(r) == "hi", "index 2 字符串往返");
    }
    std::cout << "\n";
}

void test_steady_clock() {
    std::cout << "=== steady_clock::time_point ===\n";
    auto tp = std::chrono::steady_clock::now();
    auto r = from_binary<std::chrono::steady_clock::time_point>(to_binary(tp));
    check(r == tp, "steady_clock::time_point 往返一致");
    std::cout << "\n";
}

void test_atomic_in_place() {
    std::cout << "=== atomic<T>（就地反序列化） ===\n";
    std::atomic<int> a(42);
    auto data = to_binary(a);
    std::atomic<int> b(0);
    from_binary(data, b); // 就地反序列化，绕过按值返回
    check(b.load() == 42, "atomic<int> 就地往返");
    std::cout << "\n";
}

int main() {
    std::cout << std::unitbuf;
    std::cout << "============================================\n";
    std::cout << "  sp26 tricky: fixed-bug regression\n";
    std::cout << "============================================\n\n";

    test_vector_bool();
    test_monostate();
    test_steady_clock();
    test_atomic_in_place();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}