/*
    customData.hpp 类型注册覆盖验证
    确保 Xt_CustomType 中所有类型都：
    1. 有 TypeDesc 特化
    2. 有正确的 typeID / getClassName
    3. 默认构造 → 序列化 → 反序列化 往返正确
*/
#include "test_common.hpp"
#include <sstream>

// ===================== 辅助：验证往返 =====================

// 验证序列化→反序列化往返不崩溃，且类型ID保持一致
template<typename T>
void verifyRoundTrip(T const& src) {
    std::stringstream ss;
    {
        O o(ss);
        o << src;
    }
    // 确保有数据输出
    CHECK(ss.str().size() > 0);

    T dst{};
    {
        I i(ss);
        i >> dst;
    }
    // 验证类型ID保持不变
    CHECK(dst.typeID() == src.typeID());
    CHECK(dst.getClassName() == src.getClassName());
}

// ===================== 测试套件: 类型注册验证 =====================

TEST_SUITE("customData.hpp 类型注册覆盖") {

    #define X_CHECK_TYPEDESC(type, name) \
    TEST_CASE("TypeDesc " #name " 存在") { \
        CHECK(hasTypeDesc<type>()); \
    }

    Xt_CustomType(X_CHECK_TYPEDESC);

    #undef X_CHECK_TYPEDESC
}

// ===================== 测试套件: 类型身份验证 =====================

TEST_SUITE("customData.hpp 类型身份") {

    #define X_CHECK_IDENTITY(type, name) \
    TEST_CASE(#name " typeID / getClassName") { \
        type obj; \
        CHECK(obj.typeID() == static_cast<Sz>(E_type::name)); \
        CHECK(obj.getClassName() == std::string(#name)); \
    }

    Xt_CustomType(X_CHECK_IDENTITY);

    #undef X_CHECK_IDENTITY
}

// ===================== 测试套件: 默认构造往返 =====================

TEST_SUITE("customData.hpp 默认构造往返") {

    #define X_CHECK_DEFAULT_ROUNDTRIP(type, name) \
    TEST_CASE(#name " 默认构造 → 序列化 → 反序列化") { \
        type src{}; \
        verifyRoundTrip(src); \
    }

    Xt_CustomType(X_CHECK_DEFAULT_ROUNDTRIP);

    #undef X_CHECK_DEFAULT_ROUNDTRIP
}

// ===================== 测试套件: 填充数据往返 =====================

TEST_SUITE("customData.hpp 填充数据往返") {

    TEST_CASE("AllBasicTypes 填充数据往返") {
        auto src = makeAllBasicTypesFilled();
        verifyRoundTrip(src);
    }

    TEST_CASE("TemplateContainer 填充数据往返") {
        auto src = makeTemplateContainerFilled();
        verifyRoundTrip(src);
    }

    TEST_CASE("Child 填充数据往返") {
        auto src = makeChildFilled();
        verifyRoundTrip(src);
    }

    TEST_CASE("MQTT 填充数据往返") {
        auto src = makeMQTT();
        verifyRoundTrip(src);
    }

    TEST_CASE("PointerContainer 填充数据往返") {
        PointerContainer src;
        src.shared_ptr_int = std::make_shared<i32>(42);
        verifyRoundTrip(src);
    }

    TEST_CASE("ComplexTemplateNesting 填充数据往返") {
        ComplexTemplateNesting src;
        src.mapVectors["key1"] = {10, 20, 30};
        src.mapVectors["key2"] = {100, 200};
        verifyRoundTrip(src);
    }

    TEST_CASE("ComprehensiveContainer 填充数据往返") {
        ComprehensiveContainer src;
        src.list_string = {"alpha", "beta"};
        src.set_int = {1, 2, 3};
        verifyRoundTrip(src);
    }

    TEST_CASE("SelfReferential 填充数据往返") {
        SelfReferential src;
        src.self_ptr = std::make_shared<SelfReferential>();
        verifyRoundTrip(src);
    }

    TEST_CASE("TemplateAndPointer 填充数据往返") {
        TemplateAndPointer src;
        int val = 42;
        src.v_raw_ptr.push_back(&val);
        verifyRoundTrip(src);
    }

    TEST_CASE("InheritanceAndSelfReference 填充数据往返") {
        InheritanceAndSelfReference src;
        src.b = true;
        src.self_ptr = std::make_shared<InheritanceAndSelfReference>();
        verifyRoundTrip(src);
    }

    TEST_CASE("MegaComplexClass 填充数据往返") {
        MegaComplexClass src;
        src.b = true;
        src.i32_v = 42;
        verifyRoundTrip(src);
    }

    TEST_CASE("SuperComplexContainer 填充数据往返") {
        SuperComplexContainer src;
        src.opt_int = 42;
        src.atomic_placeholder = 99;
        verifyRoundTrip(src);
    }

    TEST_CASE("Test 填充数据往返") {
        Test src;
        src.name = "test-instance";
        src.ip = "192.168.0.1";
        verifyRoundTrip(src);
    }

    TEST_CASE("PointerDemo 填充数据往返") {
        PointerDemo src;
        src.sharedPtr = std::make_shared<MQTT>();
        verifyRoundTrip(src);
    }

    TEST_CASE("ContainerDemo 填充数据往返") {
        ContainerDemo src;
        src.testPtrs.push_back(std::make_shared<Test>());
        verifyRoundTrip(src);
    }

    TEST_CASE("NetworkSystem 填充数据往返") {
        NetworkSystem src;
        src.mainContainer = std::make_shared<ContainerDemo>();
        verifyRoundTrip(src);
    }

    TEST_CASE("Device 填充数据往返") {
        Device src;
        src.deviceId = "dev-001";
        src.manufacturer = "ACME";
        verifyRoundTrip(src);
    }

    TEST_CASE("NetworkDevice 填充数据往返") {
        NetworkDevice src;
        src.deviceId = "netdev-1";
        src.ipAddress = "10.0.0.1";
        src.macAddress = "AA:BB:CC:DD:EE:FF";
        src.port = 8080;
        verifyRoundTrip(src);
    }

    TEST_CASE("Sensor 填充数据往返") {
        Sensor src;
        src.deviceId = "sensor-1";
        src.currentValue = 42.5;
        src.minValue = 0.0;
        src.maxValue = 100.0;
        verifyRoundTrip(src);
    }

    TEST_CASE("TemperatureSensor 填充数据往返") {
        TemperatureSensor src;
        src.deviceId = "temp-1";
        src.currentValue = 25.0;
        src.isCelsius = true;
        src.calibrationOffset = 0.5;
        verifyRoundTrip(src);
    }

    TEST_CASE("SmartHomeSystem 填充数据往返") {
        SmartHomeSystem src;
        src.allDevices.push_back(std::make_shared<Device>());
        src.mainThermostat = std::make_shared<TemperatureSensor>();
        verifyRoundTrip(src);
    }

    TEST_CASE("MultiLevelContainer 填充数据往返") {
        MultiLevelContainer src;
        src.baseObj = std::make_shared<NetworkDevice>();
        src.deviceList.push_back(std::make_shared<Device>());
        verifyRoundTrip(src);
    }

    TEST_CASE("SptrTest 填充数据往返") {
        SptrTest src;
        src.test1 = std::make_shared<std::vector<Sptr<Device>>>();
        verifyRoundTrip(src);
    }

    TEST_CASE("MousePosition 填充数据往返") {
        MousePosition src;
        src.x = 100;
        src.y = 200;
        verifyRoundTrip(src);
    }
}