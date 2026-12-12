#pragma once
/*
    测试用数据定义类型：覆盖 UseData / UseDataBase 继承链

    Xt_CustomType 由 examples/custom_type.hpp 提供（include 搜索路径是 include→examples→test，
    examples/ 先于 test/，故 test/custom_type.hpp 永远不可达）。这些测试类型因此拿不到
    Xt_CustomType 生成的 TypeDesc 特化，而 UseDataBase(Dog, Animal) 的 _desc 需要完整的
    TypeDesc<Animal>。这里在每个类型定义后显式补上，等价于把它们列进 Xt_CustomType 的效果。
*/
#include <string>
#include "stream-punk/StreamPunk.hpp"

namespace sp {

// ===================== UseData 继承链测试类型 =====================

struct Animal : public Base {
#define Xt_Animal(X__) \
    X__(std::string, species, "unknown") \
    X__(i32, age, 0)

    Animal() = default;
    UseData(Animal);
};
// 必须在 Dog 之前：Dog 的 _desc 展开为 TypesDesc<Animal, ...>
template<> struct TypeDesc<Animal> : TypeDescCustom<Animal> {};

struct Dog : public Animal {
#define Xt_Dog(X__) \
    X__(std::string, breed, "mixed") \
    X__(bool, isTrained, false)

    Dog() = default;
    UseDataBase(Dog, Animal);
};
// 必须在 WorkingDog 之前：WorkingDog 的 _desc 展开为 TypesDesc<Dog, ...>
template<> struct TypeDesc<Dog> : TypeDescCustom<Dog> {};

struct WorkingDog : public Dog {
#define Xt_WorkingDog(X__) \
    X__(std::string, jobTitle, "unemployed") \
    X__(i32, yearsOfService, 0)

    WorkingDog() = default;
    UseDataBase(WorkingDog, Dog);
};
template<> struct TypeDesc<WorkingDog> : TypeDescCustom<WorkingDog> {};

} // namespace sp
