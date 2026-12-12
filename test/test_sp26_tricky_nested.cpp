// stream-punk_for_cpp26 — 刁钻测试：optional/tuple/variant 内嵌自定义反射类型
// 目标：暴露 write()/read() 内部直接递归 write()/read()（而非 serialize/deserialize）
//       导致嵌套自定义类型无法编译的问题。
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <string>
#include <optional>
#include <tuple>
#include <variant>

using namespace sp26;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

struct Inner {
    i32 a = 0;
    std::string b;
};
SP_REFLECT(Inner, a, b)

// ============================================================
// 自定义类型嵌在 optional / tuple / variant 中
// ============================================================
void test_custom_in_optional() {
    std::cout << "=== optional<自定义类型> ===\n";
    std::optional<Inner> opt = Inner{42, "answer"};
    auto r = from_binary<std::optional<Inner>>(to_binary(opt));
    check(r.has_value(), "optional<Inner> 有值");
    check(r->a == 42, "optional<Inner>::a == 42");
    check(r->b == "answer", "optional<Inner>::b == answer");
    std::cout << "\n";
}

void test_custom_in_tuple() {
    std::cout << "=== tuple<自定义类型, ...> ===\n";
    auto t = std::make_tuple(Inner{1, "one"}, 2.5, std::string("tail"));
    auto r = from_binary<decltype(t)>(to_binary(t));
    check(std::get<0>(r).a == 1, "tuple::get<0>.a == 1");
    check(std::get<0>(r).b == "one", "tuple::get<0>.b == one");
    check(std::get<1>(r) == 2.5, "tuple::get<1> == 2.5");
    check(std::get<2>(r) == "tail", "tuple::get<2> == tail");
    std::cout << "\n";
}

void test_custom_in_variant() {
    std::cout << "=== variant<自定义类型, ...> ===\n";
    using V = std::variant<Inner, i32, std::string>;
    V v = Inner{7, "seven"};
    auto r = from_binary<V>(to_binary(v));
    check(r.index() == 0, "variant index == 0");
    check(std::get<Inner>(r).a == 7, "variant::Inner.a == 7");
    check(std::get<Inner>(r).b == "seven", "variant::Inner.b == seven");
    std::cout << "\n";
}

int main() {
    std::cout << std::unitbuf;
    std::cout << "============================================\n";
    std::cout << "  sp26 tricky: custom types in opt/tuple/variant\n";
    std::cout << "============================================\n\n";

    test_custom_in_optional();
    test_custom_in_tuple();
    test_custom_in_variant();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}