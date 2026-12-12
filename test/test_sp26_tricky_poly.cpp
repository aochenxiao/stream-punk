// stream-punk_for_cpp26 — 多态指针 + typeID 测试
//
// 自定义类型通过 SP_TYPE_ID 登记 typeID（编译期常量），指针/智能指针序列化
// 会在对象内容前写入该 typeID，反序列化时经工厂 (creator_pfn_arr) 重建。
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <memory>
#include <string>
#include <cstring>

using namespace sp26;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

// 已注册的自定义类型
struct Monster {
    std::string name;
    i32 level = 0;
};
SP_REFLECT(Monster, name, level)
SP_TYPE_ID(Monster, 100)

// 未注册的自定义类型（用于验证工厂路径必须注册）
struct UnregBeast {
    std::string name;
};
SP_REFLECT(UnregBeast, name)
SP_TYPE_ID(UnregBeast, 200)

void test_sptr_roundtrip() {
    std::cout << "=== Sptr<自定义类型> ===\n";
    auto m = std::make_shared<Monster>();
    m->name = "Goblin";
    m->level = 5;
    auto r = from_binary<std::shared_ptr<Monster>>(to_binary(m));
    check(r != nullptr, "Sptr 非空");
    check(r->name == "Goblin" && r->level == 5, "Sptr 内容往返");
    check(r.get() != m.get(), "Sptr 是独立副本");
    std::cout << "\n";
}

void test_uptr_roundtrip() {
    std::cout << "=== Uptr<自定义类型> ===\n";
    auto m = std::make_unique<Monster>();
    m->name = "Dragon";
    m->level = 9;
    auto r = from_binary<std::unique_ptr<Monster>>(to_binary(m));
    check(r && r->name == "Dragon" && r->level == 9, "Uptr 内容往返");
    std::cout << "\n";
}

void test_typeid_layout() {
    std::cout << "=== typeID 写入格式 ===\n";
    // 自定义类型：地址(8) + typeID(4) + 内容
    auto m = std::make_shared<Monster>();
    m->name = "x";
    m->level = 1;
    std::string data = to_binary(m);
    check(data.size() >= 8 + 4 + 8, "自定义指针包含 typeID 字节段");

    // 读取 8..12 字节，应等于 typeID = 100
    Sz tid = 0;
    std::memcpy(&tid, data.data() + 8, 4);
    check(tid == 100, "写入的 typeID == 100");

    // 非自定义类型（i32）不写 typeID：仅地址(8) + 值(4)
    auto s = std::make_shared<i32>(42);
    check(to_binary(s).size() == 12, "Sptr<i32> 无 typeID（8 地址 + 4 值）");
    std::cout << "\n";
}

void test_factory_required() {
    std::cout << "=== 工厂注册必要性 ===\n";
    // UnregBeast 未调用 register_types，反序列化时应抛 SpTypeError
    auto b = std::make_shared<UnregBeast>();
    b->name = "beast";
    std::string data = to_binary(b);
    bool threw = false;
    try {
        auto r = from_binary<std::shared_ptr<UnregBeast>>(data);
        (void)r;
    } catch (SpTypeError const&) {
        threw = true;
    }
    check(threw, "未注册类型反序列化抛出 SpTypeError");
    std::cout << "\n";
}

int main() {
    std::cout << std::unitbuf;
    std::cout << "============================================\n";
    std::cout << "  sp26 poly: polymorphic pointer + typeID\n";
    std::cout << "============================================\n\n";

    // 注册 Monster 工厂（typeID=100）
    register_types(TypeList<Monster>{});

    test_sptr_roundtrip();
    test_uptr_roundtrip();
    test_typeid_layout();
    test_factory_required();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}