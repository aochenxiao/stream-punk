// stream-punk_for_cpp26 — 刁钻测试：指针序列化所有权/内容/别名
// 覆盖 shared_ptr / unique_ptr / weak_ptr，重点是 weak_ptr 的语义：
//   - weak_ptr 必须与 owning 的 Sptr 成对出现才有效（无论谁先声明）
//   - 独立 weak_ptr（流中没有 Sptr）反序列化后应过期（无法作为唯一所有者）
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <string>
#include <memory>

using namespace sp26;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

// Sptr 声明在前（序列化顺序 = 成员声明顺序）
struct SptrWptrPair {
    Sptr<u32> owner = nullptr;
    Wptr<u32> weak;
};
SP_REFLECT(SptrWptrPair, owner, weak)

// Wptr 声明在前
struct WptrSptrPair {
    Wptr<u32> weak;
    Sptr<u32> owner = nullptr;
};
SP_REFLECT(WptrSptrPair, weak, owner)

// ============================================================
// 1. shared_ptr 单对象内容往返
// ============================================================
void test_shared_ptr_value_roundtrip() {
    std::cout << "=== shared_ptr 内容往返 ===\n";
    auto src = std::make_shared<u32>(42);
    try {
        auto data = to_binary(src);
        check(data.size() >= 12, "shared_ptr<u32> data 至少包含地址(8)+值(4)");
        auto r = from_binary<std::shared_ptr<u32>>(data);
        check(r != nullptr, "shared_ptr 非空");
        check(*r == 42, "shared_ptr 内容 == 42（不应丢失）");
        check(r.get() != src.get(), "shared_ptr 是独立副本而非别名");
    } catch (std::exception const& e) {
        check(false, std::string("shared_ptr 往返抛出异常: ") + e.what());
    }
    std::cout << "\n";
}

// ============================================================
// 2. unique_ptr 独立副本 / 双重释放检测
// ============================================================
void test_unique_ptr_ownership() {
    std::cout << "=== unique_ptr 所有权 ===\n";
    auto src = std::make_unique<f64>(3.14159);
    try {
        auto data = to_binary(src);
        auto r = from_binary<std::unique_ptr<f64>>(data);
        check(r != nullptr, "unique_ptr 非空");
        check(r.get() != src.get(), "unique_ptr 与源指针不同（否则双重释放）");
        check(*r == 3.14159, "unique_ptr 内容 == 3.14159");
    } catch (std::exception const& e) {
        check(false, std::string("unique_ptr 往返抛出异常: ") + e.what());
    }
    std::cout << "\n";
}

// ============================================================
// 3. weak_ptr 语义
// ============================================================
void test_weak_ptr_alias() {
    std::cout << "=== weak_ptr 与 owning Sptr 成对 ===\n";
    // Sptr 声明在前，weak 反序列化时直接别名到已就绪的 Sptr
    {
        SptrWptrPair src;
        src.owner = std::make_shared<u32>(123);
        src.weak  = src.owner;
        auto r = from_binary<SptrWptrPair>(to_binary(src));
        check(r.owner && *r.owner == 123, "Sptr 在前：owner 内容 == 123");
        check(!r.weak.expired(), "Sptr 在前：weak 未过期");
        check(r.weak.lock() == r.owner, "Sptr 在前：weak 别名到 owner");
    }
    // Wptr 声明在前，weak 先反序列化，对象由 I::sptrSet 暂持，待 Sptr 接管
    {
        WptrSptrPair src;
        src.owner = std::make_shared<u32>(7);
        src.weak  = src.owner;
        auto r = from_binary<WptrSptrPair>(to_binary(src));
        check(r.owner && *r.owner == 7, "Wptr 在前：owner 内容 == 7");
        check(!r.weak.expired(), "Wptr 在前：weak 未过期");
        check(r.weak.lock() == r.owner, "Wptr 在前：weak 别名到 owner");
    }
    std::cout << "\n";
}

void test_weak_ptr_standalone() {
    std::cout << "=== 独立 weak_ptr（无 owning Sptr） ===\n";
    // 独立 weak_ptr 反序列化后，对象只被 I::sptrSet 暂持，
    // I 析构后无人持有 -> 必然过期（这是设计语义，不是内容丢失）。
    {
        auto s = std::make_shared<u32>(99);
        std::weak_ptr<u32> w = s;
        auto r = from_binary<std::weak_ptr<u32>>(to_binary(w));
        check(r.expired(), "独立 weak_ptr 无 Sptr 时过期");
    }
    // 源已过期，反序列化后同样保持过期
    {
        std::weak_ptr<u32> w;
        {
            auto s = std::make_shared<u32>(1);
            w = s;
        }
        auto r = from_binary<std::weak_ptr<u32>>(to_binary(w));
        check(r.expired(), "源已过期 weak_ptr 保持过期");
    }
    std::cout << "\n";
}

int main() {
    std::cout << std::unitbuf;
    std::cout << "============================================\n";
    std::cout << "  sp26 tricky: pointer ownership / content\n";
    std::cout << "============================================\n\n";

    test_shared_ptr_value_roundtrip();
    test_unique_ptr_ownership();
    test_weak_ptr_alias();
    test_weak_ptr_standalone();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}