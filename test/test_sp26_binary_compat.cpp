// stream-punk_for_cpp26 — 二进制格式兼容交叉测试
//
// 同时引入参考版 (sp) 与反射版 (sp26)，对同一批类型分别序列化，
// 断言两版产出【完全一致】的字节，并做双向交叉读取，保证 wire format 兼容。
// 这是计划 Phase 1「序列化格式兼容」的验证测试。
#include "stream-punk/StreamPunk.hpp"          // 参考版 sp
#undef INIT_StreamPunk                          // 避免与反射版宏重定义冲突
#include "stream-punk-reflection/StreamPunkReflection.hpp"  // 反射版 sp26

#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <optional>
#include <variant>
#include <chrono>

using namespace sp26;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

// 对某个值：参考版与反射版分别序列化，断言字节一致 + 交叉读取结果一致。
template<typename T>
void cross_verify(std::string const& name, T const& value) {
    // 参考版序列化
    std::stringstream rs;
    { sp::O o(rs); o << value; }
    std::string rbytes = rs.str();

    // 反射版序列化
    std::string fbytes = sp26::to_binary(value);

    check(rbytes == fbytes,
          name + " 字节一致 (size=" + std::to_string(rbytes.size()) + ")");

    // 参考版读反射版字节
    T via_ref{};
    { std::stringstream s(fbytes); sp::I i(s); i >> via_ref; }
    // 反射版读参考版字节
    T via_refl = sp26::from_binary<T>(rbytes);

    check(via_ref == via_refl, name + " 交叉读取结果一致");
}

int main() {
    std::cout << std::unitbuf;
    std::cout << "============================================\n";
    std::cout << "  sp26 binary-compat: ref(sp) vs refl(sp26)\n";
    std::cout << "============================================\n\n";

    cross_verify<i32>("i32", -12345);
    cross_verify<std::string>("string", std::string("hello world"));
    cross_verify<std::vector<i32>>("vector<i32>", std::vector<i32>{1, 2, 3, 4, 5});
    cross_verify<std::chrono::milliseconds>("milliseconds", std::chrono::milliseconds(1234));
    cross_verify<std::chrono::microseconds>("microseconds", std::chrono::microseconds(1234567));
    cross_verify<std::chrono::nanoseconds>("nanoseconds", std::chrono::nanoseconds(9223372036854775807));
    cross_verify<std::chrono::duration<double, std::milli>>("duration<double,milli>", std::chrono::duration<double, std::milli>(1234.5678));
    cross_verify<std::chrono::system_clock::time_point>("system_clock::time_point",
        std::chrono::system_clock::time_point(std::chrono::seconds(12345)));
    cross_verify<std::optional<i32>>("optional<i32>", std::optional<i32>(42));
    cross_verify<std::variant<i32, std::string>>("variant<i32,string>", std::variant<i32, std::string>(std::string("variant")));

    std::cout << "\n============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}