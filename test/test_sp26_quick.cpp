// Quick compile test for Data.hpp
// 编译: g++-16 -std=c++26 -freflection

#include "26-reflection/Data.hpp"
#include <iostream>
#include <sstream>

int main() {
    std::cout << "Data.hpp compiled successfully\n";

    // Test simple value types
    sp26::Test t;
    t.name = "hello";
    t.ip = "1.2.3.4";
    auto data = sp26::to_binary(t);
    std::cout << "Test serialized: " << data.size() << " bytes\n";
    auto t2 = sp26::from_binary<sp26::Test>(data);
    std::cout << "Test round-trip: " << t2.name << "\n";

    // Test Animal
    sp26::Animal a;
    a.species = "Canis";
    a.age = 5;
    auto da = sp26::to_binary(a);
    auto a2 = sp26::from_binary<sp26::Animal>(da);
    std::cout << "Animal: " << a2.species << " " << a2.age << "\n";

    // Test with containers
    sp26::TemplateContainer tc;
    tc.s = "hello";
    tc.vec = {1, 2, 3};
    tc.intStringMap[1] = "one";
    auto dtc = sp26::to_binary(tc);
    auto tc2 = sp26::from_binary<sp26::TemplateContainer>(dtc);
    std::cout << "TemplateContainer: " << tc2.s << " " << tc2.vec.size() << " " << tc2.intStringMap.size() << "\n";

    // Test optional
    std::optional<int> opt = 42;
    auto do1 = sp26::to_binary(opt);
    auto o1 = sp26::from_binary<std::optional<int>>(do1);
    std::cout << "optional<int>: " << *o1 << "\n";

    std::cout << "ALL OK\n";
    return 0;
}