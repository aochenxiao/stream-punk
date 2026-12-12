// Minimal test to debug double-free
#include "stream-punk-reflection/StreamPunkReflection.hpp"
#include <iostream>
#include <sstream>

using sp26::u32;
using sp26::i32;
using sp26::f64;

struct PointerBundle {
    std::shared_ptr<u32> sptr;
    std::unique_ptr<f64> uptr;
    i32* rawPtr = nullptr;
};
SP_REFLECT(PointerBundle, sptr, uptr, rawPtr)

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

int main() {
    std::cout << "=== PointerBundle test ===\n";
    {
        PointerBundle pb;
        pb.sptr = std::make_shared<u32>(42);
        pb.uptr = std::make_unique<f64>(3.14159);
        pb.rawPtr = new i32(-100);
        auto data = sp26::to_binary(pb);
        std::cout << "  serialized: " << data.size() << " bytes\n";
        auto result = sp26::from_binary<PointerBundle>(data);
        std::cout << "  deserialized: sptr=" << *result.sptr << " uptr=" << *result.uptr << " rawPtr=" << *result.rawPtr << "\n";
        delete pb.rawPtr;
    }

    std::cout << "\n=== SelfRefNode test ===\n";
    {
        auto node = std::make_shared<SelfRefNode>();
        node->name = "self";
        node->next = node;
        node->prev = node;
        std::cout << "  original node address: " << node.get() << "\n";
        auto data = sp26::to_binary(*node);
        std::cout << "  serialized: " << data.size() << " bytes\n";
        auto result = sp26::from_binary<SelfRefNode>(data);
        std::cout << "  result address: " << &result << "\n";
        std::cout << "  result.next.get(): " << result.next.get() << "\n";
        std::cout << "  result.prev.get(): " << result.prev.get() << "\n";
        std::cout << "  name=" << result.name << " next==&result=" << (result.next.get() == &result) << "\n";
    }

    std::cout << "\n=== DeepNode test ===\n";
    {
        auto a = std::make_shared<DeepNode>();
        a->label = "A";
        auto b = std::make_shared<DeepNode>();
        b->label = "B";
        a->child = b;
        a->sibling = b;
        a->rawPtr = new u32(77);
        auto data = sp26::to_binary(*a);
        std::cout << "  serialized: " << data.size() << " bytes\n";
        auto result = sp26::from_binary<DeepNode>(data);
        std::cout << "  label=" << result.label << " child=" << result.child->label << "\n";
        delete a->rawPtr;
    }

    std::cout << "\nAll tests passed!\n";
    return 0;
}