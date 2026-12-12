// stream-punk_for_cpp26 — 刁钻测试：指针循环、深拷贝边界
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>
#include <string>
#include <memory>

using sp26::u32; using sp26::i32; using sp26::f64;

int passed = 0, failed = 0;
void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

// ============================================================
// 自引用 / 循环引用 结构体
// ============================================================
struct SelfRefNode {
    std::string name;
    std::shared_ptr<SelfRefNode> next;
    std::shared_ptr<SelfRefNode> prev;
};
SP_REFLECT(SelfRefNode, name, next, prev)

struct DeepNode {
    std::string label;
    std::shared_ptr<DeepNode> child;
    std::shared_ptr<DeepNode> sibling;
    u32* rawPtr = nullptr;
};
SP_REFLECT(DeepNode, label, child, sibling, rawPtr)

// ============================================================
// 1. 指针循环与去重
// ============================================================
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
        a->next = b; a->prev = b;
        b->next = a; b->prev = a;
        auto data = sp26::to_binary(*a);
        auto result = sp26::from_binary<SelfRefNode>(data);
        check(result.name == "A", "cycle: A name");
        check(result.next->name == "B", "cycle: A->next is B");
        check(result.next->next->name == "A", "cycle: B->next name is A");
        // result.next = heap_b, result.next->next = heap_a, result.prev = heap_b
        // result.next->next 和 result.next->prev 都是 heap_a (B->next 和 B->prev 都指向 A)
        check(result.next->next->name == "A", "cycle: B->next->name is A");
        check(result.next->next.get() == result.next->prev.get(), "cycle: B->next == B->prev");
        // heap_a->next == heap_b == result.next
        check(result.next->next->next.get() == result.next.get(), "cycle: A->next is B heap");
    }

    // 多个 shared_ptr 指向同一对象
    {
        auto target = std::make_shared<u32>(42);
        std::shared_ptr<u32> a = target, b = target, c = target;
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, a); sp26::serialize(o, b); sp26::serialize(o, c);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::shared_ptr<u32> ra, rb, rc;
        sp26::deserialize(i, ra); sp26::deserialize(i, rb); sp26::deserialize(i, rc);
        check(*ra == 42, "shared same: ra value");
        check(*rb == 42, "shared same: rb value");
        check(*rc == 42, "shared same: rc value");
        check(ra.get() == rb.get(), "shared same: ra==rb");
        check(ra.get() == rc.get(), "shared same: ra==rc");
    }

    // 链式共享指针（A→B→C）
    {
        auto c_node = std::make_shared<SelfRefNode>();
        c_node->name = "C";
        auto b_node = std::make_shared<SelfRefNode>();
        b_node->name = "B"; b_node->next = c_node;
        auto a_node = std::make_shared<SelfRefNode>();
        a_node->name = "A"; a_node->next = b_node;
        auto data = sp26::to_binary(*a_node);
        auto result = sp26::from_binary<SelfRefNode>(data);
        check(result.name == "A", "chain: A");
        check(result.next->name == "B", "chain: B");
        check(result.next->next->name == "C", "chain: C");
        check(result.next->next->next == nullptr, "chain: C->next null");
    }

    // 去重验证
    {
        auto shared = std::make_shared<u32>(100);
        std::stringstream ss;
        sp26::O o(ss);
        sp26::serialize(o, shared); sp26::serialize(o, shared); sp26::serialize(o, shared);
        std::stringstream ss2(ss.str());
        sp26::I i(ss2);
        std::shared_ptr<u32> r1, r2, r3;
        sp26::deserialize(i, r1); sp26::deserialize(i, r2); sp26::deserialize(i, r3);
        check(*r1 == 100, "dedup: r1");
        check(r1.get() == r2.get(), "dedup: r1==r2");
        check(r1.get() == r3.get(), "dedup: r1==r3");
    }
    std::cout << "\n";
}

// ============================================================
// 2. 深拷贝刁钻测试
// ============================================================
void test_deep_copy_edge_cases() {
    std::cout << "=== 深拷贝刁钻测试 ===\n";

    sp26::DeepCopier dc;

    // 自引用结构体深拷贝
    {
        auto orig = std::make_shared<DeepNode>();
        orig->label = "root";
        orig->child = orig;
        std::shared_ptr<DeepNode> copy;
        sp26::deepCopy(dc, copy, orig);
        check(copy->label == "root", "dc self-ref: label");
        check(copy.get() != orig.get(), "dc self-ref: different object");
        check(copy->child.get() == copy.get(), "dc self-ref: child is self");
    }
    dc.clear();

    // 循环引用深拷贝
    {
        auto a = std::make_shared<DeepNode>();
        a->label = "A";
        auto b = std::make_shared<DeepNode>();
        b->label = "B";
        a->child = b; b->child = a;
        std::shared_ptr<DeepNode> copy;
        sp26::deepCopy(dc, copy, a);
        check(copy->label == "A", "dc cycle: A");
        check(copy->child->label == "B", "dc cycle: B");
        check(copy.get() != a.get(), "dc cycle: different from orig");
        check(copy->child->child.get() == copy.get(), "dc cycle: B->child is A");
    }
    dc.clear();

    // 钻石依赖
    {
        auto bottom = std::make_shared<DeepNode>();
        bottom->label = "bottom";
        auto left = std::make_shared<DeepNode>();
        left->label = "left"; left->child = bottom;
        auto right = std::make_shared<DeepNode>();
        right->label = "right"; right->child = bottom;
        auto top = std::make_shared<DeepNode>();
        top->label = "top"; top->child = left; top->sibling = right;
        std::shared_ptr<DeepNode> copy;
        sp26::deepCopy(dc, copy, top);
        check(copy->label == "top", "dc diamond: top");
        check(copy->child->label == "left", "dc diamond: left");
        check(copy->sibling->label == "right", "dc diamond: right");
        check(copy->child->child->label == "bottom", "dc diamond: bottom");
        check(copy->child->child.get() == copy->sibling->child.get(), "dc diamond: shared bottom");
        check(copy->child->child.get() != bottom.get(), "dc diamond: independent copy");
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
        delete copy.rawPtr; delete orig.rawPtr;
    }
    dc.clear();

    // 混合 shared_ptr 和 unique_ptr — 基本类型直接深拷贝
    {
        auto sptr_orig = std::make_shared<f64>(3.14159);
        std::shared_ptr<f64> sptr_copy;
        sp26::deepCopy(dc, sptr_copy, sptr_orig);
        check(*sptr_copy == 3.14159, "dc mix: shared_ptr value");
        check(sptr_copy.get() != sptr_orig.get(), "dc mix: shared_ptr different");

        auto uptr_orig = std::make_unique<std::string>("hello");
        std::unique_ptr<std::string> uptr_copy;
        sp26::deepCopy(dc, uptr_copy, uptr_orig);
        check(*uptr_copy == "hello", "dc mix: unique_ptr value");
        check(uptr_copy.get() != uptr_orig.get(), "dc mix: unique_ptr different");
    }
    std::cout << "\n";
}

int main() {
    std::cout << std::unitbuf;
    std::cout << "============================================\n";
    std::cout << "  sp26 edge: pointer cycles / deep copy\n";
    std::cout << "============================================\n\n";

    test_pointer_cycles();
    test_deep_copy_edge_cases();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";
    return failed > 0 ? 1 : 0;
}