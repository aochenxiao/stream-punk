// stream-punk_for_cpp26 — 自定义类型序列化测试
// 编译: g++-16 -std=c++26 -freflection
// 参照: e:\project\stream-punk\test\test_custom_types.cpp, test_data_definition.cpp
// 使用 Data.hpp 中定义的类型

#include "26-reflection/Data.hpp"
#include <iostream>
#include <sstream>
#include <cmath>

using sp26::u8;
using sp26::u16;
using sp26::u32;
using sp26::u64;
using sp26::i8;
using sp26::i16;
using sp26::i32;
using sp26::i64;
using sp26::f32;
using sp26::f64;

int passed = 0;
int failed = 0;

void check(bool ok, std::string msg) {
    if (ok) { passed++; std::cout << "  OK: " << msg << "\n"; }
    else    { failed++; std::cout << "  FAIL: " << msg << "\n"; }
}

template<typename T>
bool compare_floating(T a, T b) {
    return std::abs(a - b) < 0.0001;
}

// ============================================================
// Test / MQTT 基础
// ============================================================

void test_test_struct() {
    std::cout << "=== Test struct basic ===\n";

    sp26::Test src;
    src.name = "test object";
    src.ip = "192.168.1.1";
    src.gateWay = "192.168.0.1";
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::Test>(data);

    check(src.name == dest.name, "name");
    check(src.ip == dest.ip, "ip");
    check(src.gateWay == dest.gateWay, "gateWay");

    std::cout << "\n";
}

void test_test_full() {
    std::cout << "=== Test struct full ===\n";

    sp26::Test src;
    src.name = "TestName";
    src.pwd = "SecretPassword";
    src.gateWay = "192.168.1.1";
    src.mask = "255.255.255.0";
    src.ip = "10.0.0.1";
    src.dns1 = "8.8.8.8";
    src.dns2 = "8.8.4.4";
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::Test>(data);

    check(dest.name == "TestName", "name");
    check(dest.pwd == "SecretPassword", "pwd");
    check(dest.gateWay == "192.168.1.1", "gateWay");
    check(dest.mask == "255.255.255.0", "mask");
    check(dest.ip == "10.0.0.1", "ip");
    check(dest.dns1 == "8.8.8.8", "dns1");
    check(dest.dns2 == "8.8.4.4", "dns2");

    std::cout << "\n";
}

void test_mqtt_struct() {
    std::cout << "=== MQTT struct basic ===\n";

    sp26::MQTT src;
    src.host = "mqtt.example.com";
    src.user = "admin";
    src.pwd = "secret";
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::MQTT>(data);

    check(src.host == dest.host, "host");
    check(src.user == dest.user, "user");
    check(src.pwd == dest.pwd, "pwd");

    std::cout << "\n";
}

// ============================================================
// PointerDemo / ContainerDemo
// ============================================================

void test_pointer_demo() {
    std::cout << "=== PointerDemo serialization ===\n";

    sp26::PointerDemo src;
    auto testPtr = std::make_shared<sp26::Test>();
    testPtr->name = "Test Object";
    testPtr->ip = "192.168.1.1";

    auto mqttPtr = std::make_shared<sp26::MQTT>();
    mqttPtr->host = "mqtt.example.com";
    mqttPtr->user = "admin";

    src.rawPtr = testPtr.get();
    src.sharedPtr = mqttPtr;
    src.uniquePtr = std::make_unique<sp26::Test>();
    src.uniquePtr->name = "Unique Test";

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::PointerDemo>(data);

    check(dest.rawPtr != nullptr, "rawPtr not null");
    check(dest.rawPtr->name == "Test Object", "rawPtr name");
    check(dest.sharedPtr != nullptr, "sharedPtr not null");
    check(dest.sharedPtr->host == "mqtt.example.com", "sharedPtr host");
    check(dest.sharedPtr->user == "admin", "sharedPtr user");
    check(dest.uniquePtr != nullptr, "uniquePtr not null");
    check(dest.uniquePtr->name == "Unique Test", "uniquePtr name");

    std::cout << "\n";
}

void test_container_demo() {
    std::cout << "=== ContainerDemo serialization ===\n";

    sp26::ContainerDemo src;

    auto test1 = std::make_shared<sp26::Test>();
    test1->name = "Test 1";
    src.testPtrs.push_back(test1);

    auto test2 = std::make_shared<sp26::Test>();
    test2->name = "Test 2";
    src.testPtrs.push_back(test2);

    auto mqtt1 = std::make_unique<sp26::MQTT>();
    mqtt1->host = "broker1.example.com";
    src.mqttConfigs["primary"] = std::move(mqtt1);

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::ContainerDemo>(data);

    check(dest.testPtrs.size() == 2, "testPtrs size");
    check(dest.testPtrs[0]->name == "Test 1", "testPtrs[0] name");
    check(dest.testPtrs[1]->name == "Test 2", "testPtrs[1] name");
    check(dest.mqttConfigs.count("primary") == 1, "mqttConfigs count");
    check(dest.mqttConfigs["primary"]->host == "broker1.example.com", "mqttConfigs host");

    std::cout << "\n";
}

// ============================================================
// 继承链（扁平化类型）
// ============================================================

void test_animal() {
    std::cout << "=== Animal (flat) ===\n";

    sp26::Animal src;
    src.species = "Canis lupus familiaris";
    src.age = 5;
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::Animal>(data);

    check(dest.species == "Canis lupus familiaris", "species");
    check(dest.age == 5, "age");

    std::cout << "\n";
}

void test_dog() {
    std::cout << "=== Dog (flat) ===\n";

    sp26::Dog src;
    src.species = "Canis lupus familiaris";
    src.age = 5;
    src.breed = "Golden Retriever";
    src.isTrained = true;
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::Dog>(data);

    check(dest.species == "Canis lupus familiaris", "species");
    check(dest.age == 5, "age");
    check(dest.breed == "Golden Retriever", "breed");
    check(dest.isTrained == true, "isTrained");

    std::cout << "\n";
}

void test_working_dog() {
    std::cout << "=== WorkingDog (flat) ===\n";

    sp26::WorkingDog src;
    src.species = "Canis lupus familiaris";
    src.age = 3;
    src.breed = "German Shepherd";
    src.isTrained = true;
    src.jobTitle = "Police K9";
    src.yearsOfService = 2;
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::WorkingDog>(data);

    check(dest.species == "Canis lupus familiaris", "species");
    check(dest.age == 3, "age");
    check(dest.breed == "German Shepherd", "breed");
    check(dest.isTrained == true, "isTrained");
    check(dest.jobTitle == "Police K9", "jobTitle");
    check(dest.yearsOfService == 2, "yearsOfService");

    std::cout << "\n";
}

void test_child() {
    std::cout << "=== Child (flat, extends AllBasicTypes) ===\n";

    sp26::Child src;
    src.b = true;
    src.i32_v = 42;
    src.f = 3.14f;
    src.c = 'Z';
    src.child_field = 999;
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::Child>(data);

    check(dest.b == true, "b");
    check(dest.i32_v == 42, "i32_v");
    check(dest.f == 3.14f, "f");
    check(dest.c == 'Z', "c");
    check(dest.child_field == 999, "child_field");

    std::cout << "\n";
}

// ============================================================
// AllBasicTypes / TemplateContainer
// ============================================================

void test_all_basic_types() {
    std::cout << "=== AllBasicTypes ===\n";

    sp26::AllBasicTypes src;
    src.b = true;
    src.i8_v = -128;
    src.u8_v = 255;
    src.i16_v = -32768;
    src.u16_v = 0x1234;
    src.i32_v = -2147483648;
    src.u32_v = 0x12345678;
    src.i64_v = -9223372036854775807LL;
    src.u64_v = 0x1234567812345678ULL;
    src.f = 3.14f;
    src.d = 3.14159265358979;
    src.c = 'A';
    src.c8 = u8'B';
    src.c16 = u'中';
    src.c32 = U'世';

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::AllBasicTypes>(data);

    check(dest.b == true, "b");
    check(dest.i8_v == -128, "i8_v");
    check(dest.u8_v == 255, "u8_v");
    check(dest.i16_v == -32768, "i16_v");
    check(dest.u16_v == 0x1234, "u16_v");
    check(dest.i32_v == -2147483648, "i32_v");
    check(dest.u32_v == 0x12345678, "u32_v");
    check(dest.f == 3.14f, "f");
    check(dest.c == 'A', "c");
    check(dest.c8 == u8'B', "c8");
    check(dest.c16 == u'中', "c16");
    check(dest.c32 == U'世', "c32");

    std::cout << "\n";
}

void test_template_container() {
    std::cout << "=== TemplateContainer ===\n";

    sp26::TemplateContainer src;
    src.s = "hello";
    src.u8s = u8"utf8你好";
    src.vec = {1, 2, 3, 4, 5};
    src.deq = {1.1, 2.2, 3.3};
    src.lst = {"one", "two", "three"};
    src.shortForwardList = {10, 20, 30};
    src.uintSet = {100, 200, 300};
    src.stringHashSet = {"alpha", "beta", "gamma"};
    src.intStringMap = {{1, "one"}, {2, "two"}, {3, "three"}};
    src.stringFloatHashMap = {{"a", 1.0f}, {"b", 2.0f}};

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::TemplateContainer>(data);

    check(dest.s == "hello", "s");
    check(dest.u8s == u8"utf8你好", "u8s");
    check(dest.vec == std::vector<int>{1, 2, 3, 4, 5}, "vec");
    check(dest.deq == std::deque<double>{1.1, 2.2, 3.3}, "deq");
    check(dest.lst == std::list<std::string>{"one", "two", "three"}, "lst");
    check(dest.uintSet == std::set<unsigned>{100, 200, 300}, "uintSet");
    check(dest.stringHashSet == std::unordered_set<std::string>{"alpha", "beta", "gamma"}, "stringHashSet");
    check(dest.intStringMap == std::map<int, std::string>{{1, "one"}, {2, "two"}, {3, "three"}}, "intStringMap");
    check(dest.stringFloatHashMap == std::unordered_map<std::string, float>{{"a", 1.0f}, {"b", 2.0f}}, "stringFloatHashMap");

    std::cout << "\n";
}

// ============================================================
// 复杂类型
// ============================================================

void test_complex_template_nesting() {
    std::cout << "=== ComplexTemplateNesting ===\n";

    sp26::ComplexTemplateNesting src;
    src.nestedVectors = {{{1, 2}, {3, 4}}, {{5, 6}}};
    src.arrayVectors = {{1.0f, 2.0f}, {3.0f, 4.0f, 5.0f}};
    src.mapVectors = {{"a", {1, 2, 3}}, {"b", {4, 5}}};
    src.setVecs = {std::vector<i64>{1, 2}, std::vector<i64>{3, 4}};
    src.nestedTuple = std::make_tuple(u16(42), std::make_tuple(3.14, std::string("hello")),
        std::vector<std::tuple<i32, f32>>{std::make_tuple(1, 2.0f), std::make_tuple(3, 4.0f)});
    src.optCollection = {std::optional<std::string>("hello"), std::optional<std::string>(), std::optional<std::string>("world")};
    src.variantVec = {std::variant<u8, f64, std::string>(u8(42)), std::variant<u8, f64, std::string>(3.14), std::variant<u8, f64, std::string>(std::string("test"))};

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::ComplexTemplateNesting>(data);

    check(dest.nestedVectors == src.nestedVectors, "nestedVectors");
    check(dest.arrayVectors == src.arrayVectors, "arrayVectors");
    check(dest.mapVectors == src.mapVectors, "mapVectors");
    check(dest.setVecs == src.setVecs, "setVecs");
    check(dest.optCollection.size() == 3, "optCollection size");
    check(dest.optCollection[0].has_value() && *dest.optCollection[0] == "hello", "optCollection[0]");
    check(!dest.optCollection[1].has_value(), "optCollection[1] null");
    check(dest.optCollection[2].has_value() && *dest.optCollection[2] == "world", "optCollection[2]");
    check(dest.variantVec.size() == 3, "variantVec size");
    check(std::get<u8>(dest.variantVec[0]) == 42, "variantVec[0] u8");
    check(std::abs(std::get<f64>(dest.variantVec[1]) - 3.14) < 0.001, "variantVec[1] f64");
    check(std::get<std::string>(dest.variantVec[2]) == "test", "variantVec[2] string");

    std::cout << "\n";
}

void test_self_referential() {
    std::cout << "=== SelfReferential ===\n";

    sp26::SelfReferential src;
    src.self_ptr = std::make_shared<sp26::SelfReferential>();
    src.self_ptr->self_ptr = nullptr;
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::SelfReferential>(data);

    check(dest.self_ptr != nullptr, "self_ptr not null");

    std::cout << "\n";
}

void test_inheritance_and_self_reference() {
    std::cout << "=== InheritanceAndSelfReference ===\n";

    sp26::InheritanceAndSelfReference src;
    src.b = true;
    src.i32_v = 100;
    src.child_field = 200;
    src.self_ptr = std::make_shared<sp26::InheritanceAndSelfReference>();
    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::InheritanceAndSelfReference>(data);

    check(dest.b == true, "b");
    check(dest.i32_v == 100, "i32_v");
    check(dest.child_field == 200, "child_field");
    check(dest.self_ptr != nullptr, "self_ptr not null");

    std::cout << "\n";
}

void test_template_and_pointer() {
    std::cout << "=== TemplateAndPointer ===\n";

    sp26::TemplateAndPointer src;
    i32 a = 10, b = 20, c = 30;
    src.v_raw_ptr = {&a, &b, &c};
    auto sp1 = std::make_shared<i32>(100);
    auto sp2 = std::make_shared<i32>(200);
    src.m_str_shared_ptr["first"] = sp1;
    src.m_str_shared_ptr["second"] = sp2;

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::TemplateAndPointer>(data);

    check(dest.v_raw_ptr.size() == 3, "v_raw_ptr size");
    check(*dest.v_raw_ptr[0] == 10, "v_raw_ptr[0]");
    check(*dest.v_raw_ptr[1] == 20, "v_raw_ptr[1]");
    check(*dest.v_raw_ptr[2] == 30, "v_raw_ptr[2]");
    check(dest.m_str_shared_ptr.size() == 2, "m_str_shared_ptr size");
    check(*dest.m_str_shared_ptr["first"] == 100, "m_str_shared_ptr[first]");
    check(*dest.m_str_shared_ptr["second"] == 200, "m_str_shared_ptr[second]");

    std::cout << "\n";
}

void test_comprehensive_container() {
    std::cout << "=== ComprehensiveContainer ===\n";

    sp26::ComprehensiveContainer src;

    auto abt = std::make_shared<sp26::AllBasicTypes>();
    abt->b = true;
    abt->i32_v = 42;
    src.vec_sptr_all_basic.push_back(abt);

    auto tc = std::make_unique<sp26::TemplateContainer>();
    tc->s = "hello";
    tc->vec = {1, 2, 3};
    src.deq_uptr_template_container.push_back(std::move(tc));

    src.list_string = {"a", "b", "c"};

    src.set_int = {10, 20, 30};
    src.uset_string = {"x", "y", "z"};

    auto abt2 = std::make_shared<sp26::AllBasicTypes>();
    abt2->u32_v = 0xDEADBEEF;
    src.map_str_sptr_all_basic["key1"] = abt2;

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::ComprehensiveContainer>(data);

    check(dest.vec_sptr_all_basic.size() == 1, "vec_sptr_all_basic size");
    check(dest.vec_sptr_all_basic[0]->b == true, "vec_sptr_all_basic[0].b");
    check(dest.vec_sptr_all_basic[0]->i32_v == 42, "vec_sptr_all_basic[0].i32_v");
    check(dest.deq_uptr_template_container.size() == 1, "deq_uptr_template_container size");
    check(dest.deq_uptr_template_container[0]->s == "hello", "deq_uptr[0].s");
    check(dest.list_string == std::list<std::string>{"a", "b", "c"}, "list_string");
    check(dest.set_int == std::set<i32>{10, 20, 30}, "set_int");
    check(dest.uset_string == std::unordered_set<std::string>{"x", "y", "z"}, "uset_string");
    check(dest.map_str_sptr_all_basic.size() == 1, "map_str_sptr_all_basic size");
    check(dest.map_str_sptr_all_basic["key1"]->u32_v == 0xDEADBEEF, "map_str_sptr[0].u32_v");

    std::cout << "\n";
}

void test_mega_complex_class() {
    std::cout << "=== MegaComplexClass ===\n";

    sp26::MegaComplexClass src;
    src.b = true;
    src.i32_v = 42;
    src.child_field = 999;
    src.raw_self_ref_ptr = nullptr;

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::MegaComplexClass>(data);

    check(dest.b == true, "b");
    check(dest.i32_v == 42, "i32_v");
    check(dest.child_field == 999, "child_field");
    check(dest.raw_self_ref_ptr == nullptr, "raw_self_ref_ptr null");

    std::cout << "\n";
}

// ============================================================
// 多级容器
// ============================================================

void test_multi_level_container() {
    std::cout << "=== MultiLevelContainer ===\n";

    sp26::MultiLevelContainer src;
    src.baseObj = std::make_shared<sp26::AllBasicTypes>();
    src.baseObj->b = true;
    src.baseObj->i32_v = 100;

    auto dev = std::make_shared<sp26::Device>();
    dev->deviceId = "dev-001";
    dev->manufacturer = "ACME Corp";
    src.deviceList.push_back(dev);

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::MultiLevelContainer>(data);

    check(dest.baseObj != nullptr, "baseObj not null");
    check(dest.baseObj->b == true, "baseObj.b");
    check(dest.baseObj->i32_v == 100, "baseObj.i32_v");
    check(dest.deviceList.size() == 1, "deviceList size");
    check(dest.deviceList[0]->deviceId == "dev-001", "deviceList[0].deviceId");
    check(dest.deviceList[0]->manufacturer == "ACME Corp", "deviceList[0].manufacturer");

    std::cout << "\n";
}

void test_smart_home_system() {
    std::cout << "=== SmartHomeSystem ===\n";

    sp26::SmartHomeSystem src;
    auto dev = std::make_shared<sp26::Device>();
    dev->deviceId = "dev-home";
    src.allDevices.push_back(dev);

    auto data = sp26::to_binary(src);
    auto dest = sp26::from_binary<sp26::SmartHomeSystem>(data);

    check(dest.allDevices.size() == 1, "allDevices size");
    check(dest.allDevices[0]->deviceId == "dev-home", "allDevices[0].deviceId");

    std::cout << "\n";
}

// ============================================================
// 默认值验证
// ============================================================

void test_default_values() {
    std::cout << "=== 默认值验证 ===\n";

    sp26::Dog dog;
    check(dog.species == "unknown", "Dog species default");
    check(dog.age == 0, "Dog age default");
    check(dog.breed == "mixed", "Dog breed default");
    check(dog.isTrained == false, "Dog isTrained default");

    sp26::Child child;
    check(child.child_field == 100, "Child child_field default");

    sp26::AllBasicTypes abt;
    check(abt.b == false, "AllBasicTypes b default");
    check(abt.i8_v == 0, "AllBasicTypes i8_v default");
    check(abt.f == 0.0f, "AllBasicTypes f default");
    check(abt.c == 0, "AllBasicTypes c default");

    std::cout << "\n";
}

// ============================================================
// 主函数
// ============================================================

int main() {
    std::cout << "============================================\n";
    std::cout << "  stream-punk_for_cpp26 - 自定义类型测试\n";
    std::cout << "============================================\n\n";

    test_test_struct();
    test_test_full();
    test_mqtt_struct();
    test_pointer_demo();
    test_container_demo();
    test_animal();
    test_dog();
    test_working_dog();
    test_child();
    test_all_basic_types();
    test_template_container();
    test_complex_template_nesting();
    test_self_referential();
    test_inheritance_and_self_reference();
    test_template_and_pointer();
    test_comprehensive_container();
    test_mega_complex_class();
    test_multi_level_container();
    test_smart_home_system();
    test_default_values();

    std::cout << "============================================\n";
    std::cout << "  RESULTS: " << passed << " passed, " << failed << " failed\n";
    std::cout << "============================================\n";

    return failed > 0 ? 1 : 0;
}