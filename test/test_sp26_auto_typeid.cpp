// stream-punk_for_cpp26 — typeID 自动填号测试
//
// 目标：不再手写 `SP_TYPE_ID(T, N)`。改为集中登记：
//   SP_AUTO_TYPES(A, B, C)
// 期望：
//   - TypeID_t<A/B/C>::is_custom == true
//   - typeID 按登记顺序自动为 0,1,2…（无需手填数字）
//   - 偏序稳定：`sp26::RegisteredTypes == TypeList<A,B,C>`，由 register_types 统一注册工厂
//   - 多态指针反序列化按自动拼接的 typeID 重建，内容往返正确
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <memory>
#include <string>
#include <cstring>

using namespace sp26;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

// —— 集中登记前：普通自定义类型（无 SP_TYPE_ID）——
struct A { std::string name; i32 v = 0; };
SP_REFLECT(A, name, v)

struct B { std::string name; f64 score = 0; };
SP_REFLECT(B, name, score)

struct C { i32 tag = 0; i32 k = 0; };
SP_REFLECT(C, tag, k)

// —— 集中登记：自动填号 0,1,2 ——
SP_AUTO_TYPES(A, B, C)

void test_auto_ids() {
    std::cout << "=== 自动填号（编译期） ===\n";
    check(TypeID_t<A>::is_custom, "A 被登记");
    check(TypeID_t<B>::is_custom, "B 被登记");
    check(TypeID_t<C>::is_custom, "C 被登记");
    check(TypeID_t<A>::id == 0, "A.id == 0（自动，非手写）");
    check(TypeID_t<B>::id == 1, "B.id == 1");
    check(TypeID_t<C>::id == 2, "C.id == 2");
    // 未登记类型保持非自定义
    check(!TypeID_t<std::string>::is_custom, "std::string 未登记");
    check(!TypeID_t<i32>::is_custom, "i32 未登记");
    std::cout << "\n";
}

void test_register_all() {
    std::cout << "=== 统一注册 + 多态往返 ===\n";
    register_types(RegisteredTypes{});

    auto a = std::make_shared<A>();
    a->name = "alpha"; a->v = 7;
    auto ra = from_binary<std::shared_ptr<A>>(to_binary(a));
    check(ra && ra->name == "alpha" && ra->v == 7, "A 往返");

    auto b = std::make_shared<B>();
    b->name = "beta"; b->score = 3.5;
    auto rb = from_binary<std::shared_ptr<B>>(to_binary(b));
    check(rb && rb->name == "beta" && rb->score == 3.5, "B 往返");

    auto c = std::make_shared<C>();
    c->tag = 9; c->k = 4;
    auto rc = from_binary<std::shared_ptr<C>>(to_binary(c));
    check(rc && rc->tag == 9 && rc->k == 4, "C 往返");
    std::cout << "\n";
}

void test_binary_typeid() {
    std::cout << "=== 二进制中的 typeID 与自动序号一致 ===\n";
    auto a = std::make_shared<A>(); a->name = "x";
    auto b = std::make_shared<B>(); b->score = 1.0;
    Sz tida = 0, tidb = 0;
    std::memcpy(&tida, to_binary(a).data() + 8, 4);   // 地址(8)+typeID(4)
    std::memcpy(&tidb, to_binary(b).data() + 8, 4);
    check(tida == 0, "A 写入的 typeID == 0");
    check(tidb == 1, "B 写入的 typeID == 1");
    std::cout << "\n";
}

int main() {
    std::cout << std::unitbuf;
    std::cout << "============================================\n";
    std::cout << "  sp26 auto typeID (集中登记 + 自动填号)\n";
    std::cout << "============================================\n\n";

    test_auto_ids();
    test_register_all();
    test_binary_typeid();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}