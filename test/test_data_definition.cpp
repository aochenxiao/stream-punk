/*
    数据定义测试：覆盖 UseData / UseDataPod / UseDataBase 的各种写法
    包括全名称成员、默认值、继承链、SpRegistry 外部注册表等
*/
#include "test_common.hpp"

// 在测试文件中定义一些额外的测试类型，覆盖各种 UseData 写法
// 注意：这些类型不注册到 Xt_CustomType（否则会与 test_common.hpp 中的冲突）
// 它们仅用于测试宏展开和序列化/反序列化往返

// ===================== UseDataPod 测试 =====================
// UseDataPod: 不继承 Base，不参与多态序列化，仅支持值语义往返

struct PodData {
#define Xt_PodData(X__) \
    X__(i32, x, 0) \
    X__(i32, y, 0) \
    X__(std::string, label, "default")

    UseDataPod(PodData);
};

struct PodWithAllDefaults {
#define Xt_PodWithAllDefaults(X__) \
    X__(bool, flag, true) \
    X__(i8, byteVal, 42) \
    X__(u16, shortVal, 0xABCD) \
    X__(i32, intVal, -999) \
    X__(u64, longVal, 0xDEADBEEFCAFEULL) \
    X__(f64, doubleVal, 3.14159265358979) \
    X__(std::string, name, "hello world")

    UseDataPod(PodWithAllDefaults);
};

// ===================== UseDataPodXt — 显式 Xt 宏版本 =====================
// UseDataPodXt 不依赖 Xt_##TypeName 命名约定，直接传入自定义宏名

#define Xt_PodXtDemo(X__) \
    X__(i32, a, 0) \
    X__(f64, b, 0.0) \
    X__(std::string, c, "xt")

struct PodXtDemo {
    UseDataPodXt(PodXtDemo, Xt_PodXtDemo);
};

// ===================== 全限定名 UseDataPod（sp 命名空间） =====================
namespace sp {
struct FullyQualifiedPod {
#define Xt_FullyQualifiedPod(X__) \
    X__(i32, id, 0) \
    X__(std::string, name, "")

    UseDataPod(FullyQualifiedPod);
};
} // namespace sp

// ===================== 嵌套 UseDataPod =====================

struct InnerPod {
#define Xt_InnerPod(X__) \
    X__(i32, val, 0) \
    X__(f64, ratio, 1.0)

    UseDataPod(InnerPod);
};

struct OuterPod {
#define Xt_OuterPod(X__) \
    X__(InnerPod, inner, InnerPod{}) \
    X__(std::string, label, "outer")

    UseDataPod(OuterPod);
};

// ===================== UseDataPod 含容器和 optional =====================

struct PodWithContainers {
#define Xt_PodWithContainers(X__) \
    X__(std::vector<i32>, numbers, std::vector<i32>{}) \
    X__(std::optional<std::string>, maybe, std::optional<std::string>{}) \
    X__(std::map<std::string DH i32>, scores, std::map<std::string DH i32>{})

    UseDataPod(PodWithContainers);
};

// ===================== UseDataPod 大量成员（压力测试） =====================

struct PodManyMembers {
#define Xt_PodManyMembers(X__) \
    X__(i32, f00, 0) X__(i32, f01, 1) X__(i32, f02, 2) X__(i32, f03, 3) X__(i32, f04, 4) \
    X__(i32, f05, 5) X__(i32, f06, 6) X__(i32, f07, 7) X__(i32, f08, 8) X__(i32, f09, 9) \
    X__(f64, f10, 10.0) X__(f64, f11, 11.0) X__(f64, f12, 12.0) X__(f64, f13, 13.0) X__(f64, f14, 14.0) \
    X__(std::string, f15, "15") X__(std::string, f16, "16") X__(std::string, f17, "17") X__(std::string, f18, "18") X__(std::string, f19, "19")

    UseDataPod(PodManyMembers);
};

// ===================== UseData 继承链测试 =====================
// Animal / Dog / WorkingDog 定义见 test/test_data_types.hpp（已注册到 Xt_CustomType）

TEST_SUITE("数据定义") {

TEST_CASE("UseDataPod 基本往返") {
    std::stringstream ss;
    {
        O o(ss);
        PodData src{10, 20, "test"};
        o << src;
    }
    {
        I i(ss);
        PodData dst{};
        i >> dst;
        CHECK(dst.x == 10);
        CHECK(dst.y == 20);
        CHECK(dst.label == "test");
    }
}

TEST_CASE("UseDataPod 默认值往返") {
    std::stringstream ss;
    {
        O o(ss);
        PodWithAllDefaults src;
        o << src;
    }
    {
        I i(ss);
        PodWithAllDefaults dst;
        i >> dst;
        CHECK(dst.flag == true);
        CHECK(dst.byteVal == 42);
        CHECK(dst.shortVal == 0xABCD);
        CHECK(dst.intVal == -999);
        CHECK(dst.longVal == 0xDEADBEEFCAFEULL);
        CHECK(dst.doubleVal == 3.14159265358979);
        CHECK(dst.name == "hello world");
    }
}

TEST_CASE("UseData 单层继承") {
    std::stringstream ss;
    {
        O o(ss);
        auto src = std::make_shared<Dog>();
        src->species = "Canis lupus familiaris";
        src->age = 5;
        src->breed = "Golden Retriever";
        src->isTrained = true;
        o << src;
    }
    {
        I i(ss);
        Sptr<Dog> dst;
        i >> dst;
        CHECK(dst != nullptr);
        CHECK(dst->species == "Canis lupus familiaris");
        CHECK(dst->age == 5);
        CHECK(dst->breed == "Golden Retriever");
        CHECK(dst->isTrained == true);
    }
}

TEST_CASE("UseData 多层继承") {
    std::stringstream ss;
    {
        O o(ss);
        auto src = std::make_shared<WorkingDog>();
        src->species = "Canis lupus familiaris";
        src->age = 3;
        src->breed = "German Shepherd";
        src->isTrained = true;
        src->jobTitle = "Police K9";
        src->yearsOfService = 2;
        o << src;
    }
    {
        I i(ss);
        Sptr<WorkingDog> dst;
        i >> dst;
        CHECK(dst != nullptr);
        CHECK(dst->species == "Canis lupus familiaris");
        CHECK(dst->age == 3);
        CHECK(dst->breed == "German Shepherd");
        CHECK(dst->isTrained == true);
        CHECK(dst->jobTitle == "Police K9");
        CHECK(dst->yearsOfService == 2);
    }
}

TEST_CASE("UseData 多态指针（基类指针指向派生类）") {
    std::stringstream ss;
    {
        O o(ss);
        Sptr<Animal> src = std::make_shared<Dog>();
        auto dog = std::static_pointer_cast<Dog>(src);
        dog->species = "Canis";
        dog->age = 2;
        dog->breed = "Husky";
        dog->isTrained = false;
        o << src;
    }
    {
        I i(ss);
        Sptr<Animal> dst;
        i >> dst;
        CHECK(dst != nullptr);
        CHECK(dst->species == "Canis");
        CHECK(dst->age == 2);
        // 多态反序列化应保留实际类型 Dog
        auto dog = std::dynamic_pointer_cast<Dog>(dst);
        CHECK(dog != nullptr);
        CHECK(dog->breed == "Husky");
        CHECK(dog->isTrained == false);
    }
}

TEST_CASE("UseData 全名称成员（多个 string 字段）") {
    // Test 类型已有 7 个 string 字段，验证全部序列化正确
    std::stringstream ss;
    {
        O o(ss);
        Test src;
        src.name = "TestName";
        src.pwd = "SecretPassword";
        src.gateWay = "192.168.1.1";
        src.mask = "255.255.255.0";
        src.ip = "10.0.0.1";
        src.dns1 = "8.8.8.8";
        src.dns2 = "8.8.4.4";
        o << src;
    }
    {
        I i(ss);
        Test dst;
        i >> dst;
        CHECK(dst.name == "TestName");
        CHECK(dst.pwd == "SecretPassword");
        CHECK(dst.gateWay == "192.168.1.1");
        CHECK(dst.mask == "255.255.255.0");
        CHECK(dst.ip == "10.0.0.1");
        CHECK(dst.dns1 == "8.8.8.8");
        CHECK(dst.dns2 == "8.8.4.4");
    }
}

TEST_CASE("UseData 默认构造值与字段默认值一致") {
    // 验证默认构造的对象字段值与 UseData 宏中声明的默认值一致
    PodWithAllDefaults obj;
    CHECK(obj.flag == true);
    CHECK(obj.byteVal == 42);
    CHECK(obj.shortVal == 0xABCD);
    CHECK(obj.intVal == -999);
    CHECK(obj.longVal == 0xDEADBEEFCAFEULL);
    CHECK(obj.doubleVal == 3.14159265358979);
    CHECK(obj.name == "hello world");

    Dog dog;
    CHECK(dog.species == "unknown");
    CHECK(dog.age == 0);
    CHECK(dog.breed == "mixed");
    CHECK(dog.isTrained == false);
}

TEST_CASE("UseDataPodXt 显式宏名往返") {
    std::stringstream ss;
    {
        O o(ss);
        PodXtDemo src{42, 3.14, "hello xt"};
        o << src;
    }
    {
        I i(ss);
        PodXtDemo dst{};
        i >> dst;
        CHECK(dst.a == 42);
        CHECK(dst.b == 3.14);
        CHECK(dst.c == "hello xt");
    }
}

TEST_CASE("全限定名 UseDataPod（sp::FullyQualifiedPod）") {
    std::stringstream ss;
    {
        O o(ss);
        sp::FullyQualifiedPod src{100, "full-name"};
        o << src;
    }
    {
        I i(ss);
        sp::FullyQualifiedPod dst{};
        i >> dst;
        CHECK(dst.id == 100);
        CHECK(dst.name == "full-name");
    }
}

TEST_CASE("全限定名默认值验证") {
    sp::FullyQualifiedPod obj;
    CHECK(obj.id == 0);
    CHECK(obj.name == "");
    CHECK(obj.name.empty());
}

TEST_CASE("嵌套 UseDataPod 往返") {
    std::stringstream ss;
    {
        O o(ss);
        OuterPod src;
        src.inner.val = 99;
        src.inner.ratio = 0.5;
        src.label = "nested";
        o << src;
    }
    {
        I i(ss);
        OuterPod dst;
        i >> dst;
        CHECK(dst.inner.val == 99);
        CHECK(dst.inner.ratio == 0.5);
        CHECK(dst.label == "nested");
    }
}

TEST_CASE("嵌套 UseDataPod 默认值往返") {
    std::stringstream ss;
    {
        O o(ss);
        OuterPod src;
        o << src;
    }
    {
        I i(ss);
        OuterPod dst;
        i >> dst;
        CHECK(dst.inner.val == 0);
        CHECK(dst.inner.ratio == 1.0);
        CHECK(dst.label == "outer");
    }
}

TEST_CASE("UseDataPod 含容器和 optional 往返") {
    std::stringstream ss;
    {
        O o(ss);
        PodWithContainers src;
        src.numbers = {1, 2, 3, 5, 8};
        src.maybe = "present";
        src.scores = {{"alice", 95}, {"bob", 87}};
        o << src;
    }
    {
        I i(ss);
        PodWithContainers dst;
        i >> dst;
        CHECK(dst.numbers == std::vector<i32>{1, 2, 3, 5, 8});
        REQUIRE(dst.maybe.has_value());
        CHECK(*dst.maybe == "present");
        CHECK(dst.scores == std::map<std::string, i32>{{"alice", 95}, {"bob", 87}});
    }
}

TEST_CASE("UseDataPod 含容器空值往返") {
    std::stringstream ss;
    {
        O o(ss);
        PodWithContainers src;
        // 全部保留默认空值
        o << src;
    }
    {
        I i(ss);
        PodWithContainers dst;
        i >> dst;
        CHECK(dst.numbers.empty());
        CHECK_FALSE(dst.maybe.has_value());
        CHECK(dst.scores.empty());
    }
}

TEST_CASE("UseDataPod 大量成员往返") {
    std::stringstream ss;
    {
        O o(ss);
        PodManyMembers src;
        src.f00 = 100; src.f05 = 500; src.f15 = "modified";
        o << src;
    }
    {
        I i(ss);
        PodManyMembers dst;
        i >> dst;
        CHECK(dst.f00 == 100);
        CHECK(dst.f01 == 1);   // 默认值
        CHECK(dst.f05 == 500);
        CHECK(dst.f06 == 6);   // 默认值
        CHECK(dst.f10 == 10.0);
        CHECK(dst.f15 == "modified");
        CHECK(dst.f16 == "16"); // 默认值
        CHECK(dst.f19 == "19"); // 默认值
    }
}

TEST_CASE("UseDataPod 大量成员默认值验证") {
    PodManyMembers obj;
    CHECK(obj.f00 == 0);
    CHECK(obj.f04 == 4);
    CHECK(obj.f09 == 9);
    CHECK(obj.f10 == 10.0);
    CHECK(obj.f14 == 14.0);
    CHECK(obj.f15 == "15");
    CHECK(obj.f19 == "19");
}

} // TEST_SUITE("数据定义")

// ===================== SpRegistry 外部注册表测试 =====================

TEST_SUITE("SpRegistry 外部注册表") {

TEST_CASE("INIT_StreamPunk 无参数保持向后兼容") {
    // 保存当前注册表，切换到无参模式测试
    auto* saved = _sp_registry_ptr();
    _sp_registry_ptr() = nullptr;
    INIT_StreamPunk();

    std::stringstream ss;
    {
        O o(ss);
        Test src;
        src.name = "regtest";
        o << src;
    }
    {
        I i(ss);
        Test dst;
        i >> dst;
        CHECK(dst.name == "regtest");
    }

    // 恢复
    _sp_registry_ptr() = saved;
}

TEST_CASE("INIT_StreamPunk(&reg) 外部注册表") {
    // 保存当前注册表，切换到外部注册表测试
    auto* saved = _sp_registry_ptr();
    SpRegistry reg;
    INIT_StreamPunk(&reg);

    // 验证外部注册表被正确设置
    std::stringstream ss;
    {
        O o(ss);
        Test src;
        src.name = "external_registry_test";
        src.ip = "10.0.0.99";
        o << src;
    }
    {
        I i(ss);
        Test dst;
        i >> dst;
        CHECK(dst.name == "external_registry_test");
        CHECK(dst.ip == "10.0.0.99");
    }

    // 恢复
    _sp_registry_ptr() = saved;
}

} // TEST_SUITE("SpRegistry 外部注册表")

// ===================== bitset 紧凑格式测试 =====================

TEST_SUITE("bitset 紧凑格式") {

TEST_CASE("bitset<63> 序列化为 8 字节") {
    std::stringstream ss;
    std::bitset<63> src;
    src.set(0);
    src.set(62);

    {
        O o(ss);
        o << src;
    }

    // 63 位 → ceil(63/8) = 8 字节
    CHECK(ss.str().size() == 8);

    {
        I i(ss);
        std::bitset<63> dst;
        i >> dst;
        CHECK(dst == src);
        CHECK(dst[0] == true);
        CHECK(dst[62] == true);
        CHECK(dst[1] == false);
    }
}

TEST_CASE("bitset<31> 序列化为 4 字节") {
    std::stringstream ss;
    std::bitset<31> src;
    src.set(0);
    src.set(30);

    {
        O o(ss);
        o << src;
    }

    // 31 位 → ceil(31/8) = 4 字节
    CHECK(ss.str().size() == 4);

    {
        I i(ss);
        std::bitset<31> dst;
        i >> dst;
        CHECK(dst == src);
    }
}

TEST_CASE("bitset<21> 序列化为 3 字节") {
    std::stringstream ss;
    std::bitset<21> src;
    src.set(0);
    src.set(20);

    {
        O o(ss);
        o << src;
    }

    CHECK(ss.str().size() == (21 + 7) / 8);

    {
        I i(ss);
        std::bitset<21> dst;
        i >> dst;
        CHECK(dst == src);
    }
}

TEST_CASE("bitset<64> 序列化为 8 字节") {
    std::stringstream ss;
    std::bitset<64> src(0xDEADBEEFCAFEBABEULL);

    {
        O o(ss);
        o << src;
    }

    CHECK(ss.str().size() == (64 + 7) / 8);

    {
        I i(ss);
        std::bitset<64> dst;
        i >> dst;
        CHECK(dst == src);
    }
}

TEST_CASE("bitset<1> 序列化为 1 字节") {
    std::stringstream ss;
    std::bitset<1> src;
    src.set(0);

    {
        O o(ss);
        o << src;
    }

    CHECK(ss.str().size() == (1 + 7) / 8);

    {
        I i(ss);
        std::bitset<1> dst;
        i >> dst;
        CHECK(dst == src);
    }
}

TEST_CASE("bitset<256> 序列化为 32 字节") {
    std::stringstream ss;
    std::bitset<256> src;
    src.set(0);
    src.set(255);

    {
        O o(ss);
        o << src;
    }

    CHECK(ss.str().size() == (256 + 7) / 8);

    {
        I i(ss);
        std::bitset<256> dst;
        i >> dst;
        CHECK(dst == src);
    }
}

} // TEST_SUITE("bitset 紧凑格式")