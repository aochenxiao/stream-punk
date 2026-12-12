#include "test_common.hpp"
#include "stream-punk/StreamPunkSchema.hpp"
#include <iostream>
#include <sstream>
#include <fstream>

TEST_SUITE("Schema 生成") {

    TEST_CASE("Token 名称映射") {
        CHECK(std::string(sp::tokenToName(E_type::u8)) == "u8");
        CHECK(std::string(sp::tokenToName(E_type::i32)) == "i32");
        CHECK(std::string(sp::tokenToName(E_type::f64)) == "f64");
        CHECK(std::string(sp::tokenToName(E_type::bl)) == "bool");
        CHECK(std::string(sp::tokenToName(E_type::vector)) == "vector");
        CHECK(std::string(sp::tokenToName(E_type::map)) == "map");
        CHECK(std::string(sp::tokenToName(E_type::sptr)) == "sptr");
        CHECK(std::string(sp::tokenToName(E_type::opt)) == "optional");
        CHECK(std::string(sp::tokenToName(E_type::variant)) == "variant");
        CHECK(std::string(sp::tokenToName(E_type::tuple)) == "tuple");
        CHECK(std::string(sp::tokenToName(E_type::bitset)) == "bitset");
        CHECK(std::string(sp::tokenToName(E_type::path)) == "path");
        CHECK(std::string(sp::tokenToName(E_type::dur)) == "dur");
        CHECK(std::string(sp::tokenToName(E_type::timepoint)) == "timepoint");
    }

    TEST_CASE("walkTypeDesc - 基础类型") {
        auto [n1, s1] = sp::walkTypeDesc(TypeDesc<u8>::v);
        CHECK(n1 == 1);
        CHECK(s1.type == JsonVal::String);
        CHECK(s1.strVal == "u8");

        auto [n2, s2] = sp::walkTypeDesc(TypeDesc<i32>::v);
        CHECK(n2 == 1);
        CHECK(s2.strVal == "i32");

        auto [n3, s3] = sp::walkTypeDesc(TypeDesc<f64>::v);
        CHECK(n3 == 1);
        CHECK(s3.strVal == "f64");

        auto [n4, s4] = sp::walkTypeDesc(TypeDesc<bool>::v);
        CHECK(n4 == 1);
        CHECK(s4.strVal == "bool");
    }

    TEST_CASE("walkTypeDesc - 容器类型") {
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::vector<i32>>::v);
            CHECK(n == 2);
            CHECK(s.type == JsonVal::Array);
            CHECK(s.arrVal.size() == 2);
            CHECK(s.arrVal[0].strVal == "vector");
            CHECK(s.arrVal[1].strVal == "i32");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::vector<std::vector<u64>>>::v);
            CHECK(n == 3);
            CHECK(s.arrVal[0].strVal == "vector");
            CHECK(s.arrVal[1].type == JsonVal::Array);
            CHECK(s.arrVal[1].arrVal[0].strVal == "vector");
            CHECK(s.arrVal[1].arrVal[1].strVal == "u64");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::deque<f64>>::v);
            CHECK(n == 2);
            CHECK(s.arrVal[0].strVal == "deque");
            CHECK(s.arrVal[1].strVal == "f64");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::list<std::string>>::v);
            CHECK(n == 3);
            CHECK(s.arrVal[0].strVal == "list");
            CHECK(s.arrVal[1].type == JsonVal::Array);
            CHECK(s.arrVal[1].arrVal[0].strVal == "string");
            CHECK(s.arrVal[1].arrVal[1].strVal == "ch");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::set<i32>>::v);
            CHECK(n == 2);
            CHECK(s.arrVal[0].strVal == "set");
            CHECK(s.arrVal[1].strVal == "i32");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::unordered_set<std::string>>::v);
            CHECK(n == 3);
            CHECK(s.arrVal[0].strVal == "uset");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::forward_list<u16>>::v);
            CHECK(n == 2);
            CHECK(s.arrVal[0].strVal == "flist");
            CHECK(s.arrVal[1].strVal == "u16");
        }
    }

    TEST_CASE("walkTypeDesc - map 类型") {
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::map<std::string, f64>>::v);
            CHECK(n == 4);
            CHECK(s.arrVal[0].strVal == "map");
            CHECK(s.arrVal[1].type == JsonVal::Array);
            CHECK(s.arrVal[1].arrVal[0].strVal == "string");
            CHECK(s.arrVal[1].arrVal[1].strVal == "ch");
            CHECK(s.arrVal[2].strVal == "f64");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::unordered_map<i32, f64>>::v);
            CHECK(n == 3);
            CHECK(s.arrVal[0].strVal == "umap");
            CHECK(s.arrVal[1].strVal == "i32");
            CHECK(s.arrVal[2].strVal == "f64");
        }
    }

    TEST_CASE("walkTypeDesc - 指针和包装类型") {
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<Sptr<Test>>::v);
            CHECK(n == 2);
            CHECK(s.arrVal[0].strVal == "sptr");
            CHECK(s.arrVal[1].strVal == "Test");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<Uptr<i32>>::v);
            CHECK(n == 2);
            CHECK(s.arrVal[0].strVal == "uptr");
            CHECK(s.arrVal[1].strVal == "i32");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::optional<i32>>::v);
            CHECK(n == 2);
            CHECK(s.arrVal[0].strVal == "optional");
            CHECK(s.arrVal[1].strVal == "i32");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::atomic<i32>>::v);
            CHECK(n == 2);
            CHECK(s.arrVal[0].strVal == "atomic");
            CHECK(s.arrVal[1].strVal == "i32");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<i32*>::v);
            CHECK(n == 2);
            CHECK(s.arrVal[0].strVal == "ptr");
            CHECK(s.arrVal[1].strVal == "i32");
        }
    }

    TEST_CASE("walkTypeDesc - variant") {
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::variant<i32, std::string>>::v);
            CHECK(n == 5);
            CHECK(s.arrVal[0].strVal == "variant");
            CHECK(s.arrVal[1].strVal == "i32");
            CHECK(s.arrVal[2].type == JsonVal::Array);
            CHECK(s.arrVal[2].arrVal[0].strVal == "string");
            CHECK(s.arrVal[2].arrVal[1].strVal == "ch");
        }
    }

    TEST_CASE("walkTypeDesc - tuple") {
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::tuple<f64, std::string, bool>>::v);
            CHECK(n == 6);
            CHECK(s.arrVal[0].strVal == "tuple");
            CHECK(s.arrVal[1].strVal == "f64");
            CHECK(s.arrVal[2].type == JsonVal::Array);
            CHECK(s.arrVal[2].arrVal[0].strVal == "string");
            CHECK(s.arrVal[2].arrVal[1].strVal == "ch");
            CHECK(s.arrVal[3].strVal == "bool");
        }
    }

    TEST_CASE("walkTypeDesc - array 和 bitset") {
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::array<char, 8>>::v);
            CHECK(n == 3);
            CHECK(s.arrVal[0].strVal == "array");
            CHECK(s.arrVal[1].iVal == 8);
            CHECK(s.arrVal[2].strVal == "ch");
        }
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::bitset<64>>::v);
            CHECK(n == 2);
            CHECK(s.arrVal[0].strVal == "bitset");
            CHECK(s.arrVal[1].iVal == 64);
        }
    }

    TEST_CASE("walkTypeDesc - path, dur, timepoint") {
        {
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::filesystem::path>::v);
            CHECK(n == 1);
            CHECK(s.strVal == "path");
        }
        {
            // std::chrono::milliseconds = duration<i64, milli> → [dur, i64, 1, 1000]
            auto [n, s] = sp::walkTypeDesc(TypeDesc<std::chrono::milliseconds>::v);
            CHECK(n == 4);
            CHECK(s.type == JsonVal::Array);
            CHECK(s.arrVal.size() == 4);
            CHECK(s.arrVal[0].strVal == "dur");
            CHECK(s.arrVal[1].strVal == "i64");
            CHECK(s.arrVal[2].iVal == 1);
            CHECK(s.arrVal[3].iVal == 1000);
        }
        {
            using TP = std::chrono::system_clock::time_point;
            auto [n, s] = sp::walkTypeDesc(TypeDesc<TP>::v);
            CHECK(n > 1);
            CHECK(s.type == JsonVal::Array);
            CHECK(s.arrVal.size() == 2);
            CHECK(s.arrVal[0].strVal == "timepoint");
            CHECK(s.arrVal[1].type == JsonVal::Array);
            CHECK(s.arrVal[1].arrVal[0].strVal == "dur");
        }
    }

    TEST_CASE("buildTypeSchema - Test 类型") {
        Test t;
        t.name = "test_name";
        t.pwd = "secret";
        t.gateWay = "192.168.1.1";
        auto schema = sp::buildTypeSchema(t);

        CHECK(schema.type == JsonVal::Object);
        CHECK(schema.has_key("name"));
        CHECK(schema["name"].strVal == "Test");
        CHECK(schema.has_key("fields"));
        CHECK(schema["fields"].type == JsonVal::Array);
        CHECK(schema["fields"].arrVal.size() == 7);

        CHECK(schema["fields"].arrVal[0].has_key("name"));
        CHECK(schema["fields"].arrVal[0]["name"].strVal == "name");
        CHECK(schema["fields"].arrVal[0]["type"].type == JsonVal::Array);
        CHECK(schema["fields"].arrVal[0]["type"].arrVal[0].strVal == "string");
    }

    TEST_CASE("buildTypeSchema - MQTT 类型") {
        MQTT m;
        m.host = "localhost";
        m.user = "admin";
        auto schema = sp::buildTypeSchema(m);

        CHECK(schema["name"].strVal == "MQTT");
        CHECK(schema["fields"].arrVal.size() == 3);
        CHECK(schema["fields"].arrVal[0]["name"].strVal == "host");
        CHECK(schema["fields"].arrVal[1]["name"].strVal == "user");
        CHECK(schema["fields"].arrVal[2]["name"].strVal == "pwd");
    }

    TEST_CASE("buildTypeSchema - 继承类型") {
        NetworkDevice nd;
        nd.deviceId = "dev1";
        nd.ipAddress = "10.0.0.1";
        nd.macAddress = "aa:bb:cc:dd:ee:ff";

        auto schema = sp::buildTypeSchema(nd);

        CHECK(schema["name"].strVal == "NetworkDevice");
        CHECK(schema.has_key("base"));
        CHECK(schema["base"].strVal == "Device");
        CHECK(schema["fields"].arrVal.size() == 3);
        CHECK(schema["fields"].arrVal[0]["name"].strVal == "ipAddress");
        CHECK(schema["fields"].arrVal[1]["name"].strVal == "macAddress");
        CHECK(schema["fields"].arrVal[2]["name"].strVal == "port");
    }

    TEST_CASE("buildTypeSchema - 包含指针的类型") {
        PointerDemo pd;
        auto schema = sp::buildTypeSchema(pd);

        CHECK(schema["name"].strVal == "PointerDemo");
        CHECK(schema["fields"].arrVal.size() == 4);

        CHECK(schema["fields"].arrVal[0]["name"].strVal == "rawPtr");
        CHECK(schema["fields"].arrVal[0]["type"].type == JsonVal::Array);
        CHECK(schema["fields"].arrVal[0]["type"].arrVal[0].strVal == "ptr");
        CHECK(schema["fields"].arrVal[0]["type"].arrVal[1].strVal == "Test");

        CHECK(schema["fields"].arrVal[1]["name"].strVal == "sharedPtr");
        CHECK(schema["fields"].arrVal[1]["type"].arrVal[0].strVal == "sptr");
        CHECK(schema["fields"].arrVal[1]["type"].arrVal[1].strVal == "MQTT");

        CHECK(schema["fields"].arrVal[2]["name"].strVal == "uniquePtr");
        CHECK(schema["fields"].arrVal[2]["type"].arrVal[0].strVal == "uptr");

        CHECK(schema["fields"].arrVal[3]["name"].strVal == "weakSelf");
        CHECK(schema["fields"].arrVal[3]["type"].arrVal[0].strVal == "wptr");
        CHECK(schema["fields"].arrVal[3]["type"].arrVal[1].strVal == "PointerDemo");
    }

    TEST_CASE("buildTypeSchema - 包含容器和复杂类型的类型") {
        ContainerDemo cd;
        auto schema = sp::buildTypeSchema(cd);

        CHECK(schema["name"].strVal == "ContainerDemo");
        CHECK(schema["fields"].arrVal.size() == 5);

        auto& f0 = schema["fields"].arrVal[0];
        CHECK(f0["name"].strVal == "testPtrs");
        CHECK(f0["type"].arrVal[0].strVal == "vector");
        CHECK(f0["type"].arrVal[1].arrVal[0].strVal == "sptr");
        CHECK(f0["type"].arrVal[1].arrVal[1].strVal == "Test");

        auto& f3 = schema["fields"].arrVal[3];
        CHECK(f3["name"].strVal == "mqttConfigs");
        CHECK(f3["type"].arrVal[0].strVal == "map");
        CHECK(f3["type"].arrVal[1].arrVal[0].strVal == "string");
        CHECK(f3["type"].arrVal[2].arrVal[0].strVal == "uptr");
        CHECK(f3["type"].arrVal[2].arrVal[1].strVal == "MQTT");
    }

    TEST_CASE("buildSchemas - 批量生成") {
        Test t;
        MQTT m;
        PointerDemo pd;

        std::array<Base*, 3> examples = {&t, &m, &pd};
        auto schemas = sp::buildSchemas(examples);

        CHECK(schemas.type == JsonVal::Object);
        CHECK(schemas.has_key("schemaVer"));
        CHECK(schemas.has_key("types"));
        CHECK(schemas["types"].type == JsonVal::Object);
        CHECK(schemas["types"].has_key("Test"));
        CHECK(schemas["types"].has_key("MQTT"));
        CHECK(schemas["types"].has_key("PointerDemo"));
    }

    TEST_CASE("Schema JSON 输出格式正确") {
        Test t;
        t.name = "hello";
        t.pwd = "world";
        t.gateWay = "192.168.1.1";
        t.mask = "255.255.255.0";
        t.ip = "10.0.0.1";
        t.dns1 = "8.8.8.8";
        t.dns2 = "8.8.4.4";

        auto schema = sp::buildTypeSchema(t);
        std::string json = schema.dump();

        CHECK(!json.empty());
        CHECK(json.front() == '{');
        CHECK(json.back() == '}');
        CHECK(json.find("\"name\"") != std::string::npos);
        CHECK(json.find("\"Test\"") != std::string::npos);
        CHECK(json.find("\"fields\"") != std::string::npos);
        CHECK(json.find("\"type\"") != std::string::npos);
    }

    TEST_CASE("完整 Schema 生成与输出") {
        Test t;
        MQTT m;
        PointerDemo pd;
        ContainerDemo cd;
        NetworkDevice nd;

        std::array<Base*, 5> examples = {&t, &m, &pd, &cd, &nd};
        auto schemas = sp::buildSchemas(examples);
        std::string json = schemas.dump(2);

        CHECK(!json.empty());
        CHECK(json.find("\"schemaVer\"") != std::string::npos);
        CHECK(json.find("\"Test\"") != std::string::npos);
        CHECK(json.find("\"MQTT\"") != std::string::npos);
        CHECK(json.find("\"PointerDemo\"") != std::string::npos);
        CHECK(json.find("\"ContainerDemo\"") != std::string::npos);
        CHECK(json.find("\"NetworkDevice\"") != std::string::npos);

        std::cout << "=== Schema JSON ===" << std::endl;
        std::cout << json << std::endl;
    }

    TEST_CASE("端到端 Schema 生成与数据输出") {
        using namespace sp;

        // ======================== 1. Base（用 AllBasicTypes 默认值代替） ========================
        AllBasicTypes base; // Base 是抽象类，用 AllBasicTypes 默认值代替

        // ======================== 2. AllBasicTypes ========================
        AllBasicTypes abt;
        abt.b = true;
        abt.i8_v = -128;
        abt.u8_v = 255;
        abt.i16_v = -32768;
        abt.u16_v = 65535;
        abt.i32_v = -2147483648;
        abt.u32_v = 4294967295u;
        abt.i64_v = -9223372036854775807LL - 1; // INT64_MIN
        abt.u64_v = 18446744073709551615ULL;
        abt.f = 3.14f;
        abt.d = 2.718281828459045;
        abt.c = 'A';
        abt.c8 = u8'A';
        abt.c16 = u'Ω';
        abt.c32 = U'起';

        // ======================== 3. TemplateContainer ========================
        TemplateContainer tc;
        tc.s = "hello";
        tc.u8s = u8"utf8";
        tc.vec = {1, 2, 3};
        tc.deq = {1.1, 2.2};
        tc.lst = {"a", "b"};
        tc.shortForwardList = {100, 200};
        tc.uintSet = {10, 20};
        tc.stringHashSet = {"x", "y"};
        tc.intStringMap[1] = "one";
        tc.intStringMap[2] = "two";
        tc.stringFloatHashMap["pi"] = 3.14f;
        tc.stringFloatHashMap["e"] = 2.718f;

        // ======================== 4. ComplexTemplateNesting ========================
        ComplexTemplateNesting ctn;
        ctn.nestedVectors = {{{1, 2}, {3, 4}}, {{5, 6}}};
        ctn.arrayVectors = {{1.0f, 2.0f}, {3.0f}};
        ctn.mapVectors["a"] = {1, 2};
        ctn.mapVectors["b"] = {3, 4};
        ctn.setVecs.insert({10, 20});
        ctn.setVecs.insert({30});

        // ======================== 5. ComprehensiveContainer ========================
        ComprehensiveContainer cc;
        auto cc_abt = std::make_shared<AllBasicTypes>();
        cc_abt->b = true;
        cc_abt->i32_v = 42;
        cc_abt->f = 1.5f;
        cc.vec_sptr_all_basic.push_back(cc_abt);
        auto cc_tc = std::make_unique<TemplateContainer>();
        cc_tc->s = "nested_deq";
        cc_tc->u8s = u8"utf8_deq";
        cc_tc->vec = {7, 8, 9};
        cc.deq_uptr_template_container.push_back(std::move(cc_tc));
        cc.list_string = {"hello", "world"};
        auto cc_ctn = std::make_shared<ComplexTemplateNesting>();
        cc_ctn->arrayVectors = {{1.0f}};
        cc.flist_sptr_complex.push_front(cc_ctn);
        cc.set_int = {1, 2, 3};
        cc.uset_string = {"a", "b"};
        auto cc_map_abt = std::make_shared<AllBasicTypes>();
        cc_map_abt->b = false;
        cc_map_abt->i32_v = 99;
        cc_map_abt->f = 2.0f;
        cc.map_str_sptr_all_basic["entry1"] = cc_map_abt;
        auto cc_umap_tc = std::make_unique<TemplateContainer>();
        cc_umap_tc->s = "umap_val";
        cc_umap_tc->u8s = u8"u8";
        cc.umap_int_uptr_template_container[1] = std::move(cc_umap_tc);

        // ======================== 6. PointerContainer ========================
        PointerContainer pc;
        pc.raw_ptr = new int(42);
        pc.shared_ptr_int = std::make_shared<int>(99);
        pc.unique_ptr_int = std::make_unique<int>(101);

        // ======================== 7. Child ========================
        Child child;
        child.b = true;
        child.i8_v = 1;
        child.u8_v = 2;
        child.i16_v = 3;
        child.u16_v = 4;
        child.i32_v = 5;
        child.u32_v = 6;
        child.i64_v = 7;
        child.u64_v = 8;
        child.f = 1.0f;
        child.d = 2.0;
        child.c = 'X';
        child.c8 = 'Y';
        child.c16 = 'Z';
        child.c32 = '[';
        child.child_field = 100;

        // ======================== 8. SelfReferential ========================
        SelfReferential sr;
        sr.self_ptr = std::make_shared<SelfReferential>();

        // ======================== 9. TemplateAndPointer ========================
        TemplateAndPointer tap;
        tap.v_raw_ptr = {new int(10), nullptr, new int(20)};
        tap.m_str_shared_ptr["a"] = std::make_shared<int>(100);
        tap.m_str_shared_ptr["b"] = nullptr;

        // ======================== 10. InheritanceAndSelfReference ========================
        InheritanceAndSelfReference iasr;
        iasr.child_field = 42;

        // ======================== 11. MegaComplexClass ========================
        MegaComplexClass mcc;

        // ======================== 12. SuperComplexContainer ========================
        SuperComplexContainer scc;
        scc.bits.set(3);
        scc.opt_int = 42;
        scc.file_path = "/usr/local/bin";
        scc.atomic_placeholder = 0;
        scc.tuple_member = {3.14, "pi", true};
        scc.map_of_umaps["outer"][1] = 1.0;
        scc.map_of_umaps["outer"][2] = 2.0;
        scc.variant_member = "hello";
        scc.deq_list_flist = {{{1, 2}, {3}}, {{4}}};
        scc.vec_arr_str.push_back({"a", "b", "c", "d", "e"});
        scc.set_of_usets.insert({"x", "y"});

        // ======================== 13. Test ========================
        Test testObj;
        testObj.name = "test_device";
        testObj.pwd = "";
        testObj.gateWay = "192.168.1.1";
        testObj.mask = "255.255.255.0";
        testObj.ip = "192.168.1.100";
        testObj.dns1 = "8.8.8.8";
        testObj.dns2 = "8.8.4.4";

        // ======================== 14. MQTT ========================
        MQTT mqtt;
        mqtt.host = "mqtt.example.com";
        mqtt.user = "admin";
        mqtt.pwd = "secret123";

        // ======================== 15. PointerDemo ========================
        PointerDemo pd;
        pd.sharedPtr = std::make_shared<MQTT>();
        pd.sharedPtr->host = "10.0.0.1";
        pd.sharedPtr->user = "sensor";
        pd.sharedPtr->pwd = "sensor_pass";
        pd.uniquePtr = std::make_unique<Test>();
        pd.uniquePtr->name = "unique_dev";
        pd.uniquePtr->ip = "172.16.0.1";

        // ======================== 16. ContainerDemo ========================
        ContainerDemo cd;
        auto cd_t1 = std::make_shared<Test>();
        cd_t1->name = "obj1";
        cd_t1->ip = "1.1.1.1";
        auto cd_t2 = std::make_shared<Test>();
        cd_t2->name = "obj2";
        cd_t2->ip = "2.2.2.2";
        cd.testPtrs.push_back(cd_t1);
        cd.testPtrs.push_back(cd_t2);
        cd.allObjects.insert(&base);
        auto cd_mqtt1 = std::make_unique<MQTT>();
        cd_mqtt1->host = "h1.local";
        cd_mqtt1->user = "u1";
        cd_mqtt1->pwd = "p1";
        cd.mqttConfigs["cfg1"] = std::move(cd_mqtt1);
        auto cd_mqtt2 = std::make_unique<MQTT>();
        cd_mqtt2->host = "h2.local";
        cd_mqtt2->user = "u2";
        cd_mqtt2->pwd = "p2";
        cd.mqttConfigs["cfg2"] = std::move(cd_mqtt2);
        auto cd_mqtt3 = std::make_unique<MQTT>();
        cd_mqtt3->host = "h3.local";
        cd_mqtt3->user = "u3";
        cd_mqtt3->pwd = "p3";
        cd.mqttConfigs2["cfg3"] = std::move(cd_mqtt3);

        // ======================== 17. NetworkSystem ========================
        NetworkSystem ns;
        ns.mainContainer = std::make_shared<ContainerDemo>();
        auto ns_test = std::make_shared<Test>();
        ns_test->name = "active1";
        ns_test->ip = "10.0.0.1";
        ns.activeTests.push_back(ns_test);
        auto ns_mqtt = std::make_unique<MQTT>();
        ns_mqtt->host = "mqtt.local";
        ns_mqtt->user = "ns_admin";
        ns_mqtt->pwd = "ns_pass";
        ns.mqttInstances.push_back(std::move(ns_mqtt));
        auto ns_demo = std::make_shared<PointerDemo>();
        ns_demo->sharedPtr = std::make_shared<MQTT>();
        ns_demo->sharedPtr->host = "d.local";
        ns_demo->sharedPtr->user = "d_user";
        ns_demo->sharedPtr->pwd = "d_pwd";
        ns.demos.push_back(ns_demo);

        // ======================== 18. Device ========================
        Device dev;
        dev.deviceId = "dev-001";
        dev.manufacturer = "StreamPunk Inc.";
        dev.lastSeen = std::chrono::system_clock::time_point(std::chrono::milliseconds(1718899200000));

        // ======================== 19. NetworkDevice ========================
        NetworkDevice nd;
        nd.deviceId = "net-001";
        nd.manufacturer = "Cisco";
        nd.lastSeen = std::chrono::system_clock::time_point(std::chrono::milliseconds(1718899200000));
        nd.ipAddress = "10.0.0.1";
        nd.macAddress = "AA:BB:CC:DD:EE:FF";
        nd.port = 8080;

        // ======================== 20. Sensor ========================
        Sensor sensor;
        sensor.deviceId = "sensor-001";
        sensor.manufacturer = "Bosch";
        sensor.lastSeen = std::chrono::system_clock::time_point(std::chrono::milliseconds(1718899200000));
        sensor.currentValue = 25.5;
        sensor.minValue = 0.0;
        sensor.maxValue = 100.0;
        sensor.samplingInterval = std::chrono::milliseconds(1000);

        // ======================== 21. TemperatureSensor ========================
        TemperatureSensor ts;
        ts.deviceId = "thermo-001";
        ts.manufacturer = "Nest";
        ts.lastSeen = std::chrono::system_clock::time_point(std::chrono::milliseconds(1718899200000));
        ts.currentValue = 72.0;
        ts.minValue = -20.0;
        ts.maxValue = 120.0;
        ts.samplingInterval = std::chrono::milliseconds(5000);
        ts.isCelsius = false;
        ts.calibrationOffset = -1.5;

        // ======================== 22. SmartHomeSystem ========================
        SmartHomeSystem shs;
        auto shs_dev = std::make_shared<Device>();
        shs_dev->deviceId = "dev-001";
        shs_dev->manufacturer = "StreamPunk Inc.";
        shs_dev->lastSeen = std::chrono::system_clock::time_point(std::chrono::milliseconds(1718899200000));
        shs.allDevices.push_back(shs_dev);
        auto shs_sensor = std::make_shared<Sensor>();
        shs_sensor->deviceId = "sensor-001";
        shs_sensor->manufacturer = "Bosch";
        shs_sensor->lastSeen = std::chrono::system_clock::time_point(std::chrono::milliseconds(1718899200000));
        shs_sensor->currentValue = 25.5;
        shs_sensor->minValue = 0.0;
        shs_sensor->maxValue = 100.0;
        shs_sensor->samplingInterval = std::chrono::milliseconds(1000);
        shs.sensors["living_room"] = shs_sensor;

        // ======================== 23. MultiLevelContainer ========================
        MultiLevelContainer mlc;
        mlc.baseObj = std::make_shared<AllBasicTypes>();
        auto mlc_dev = std::make_shared<Device>();
        mlc_dev->deviceId = "mlc-d1";
        mlc_dev->manufacturer = "MLC_Mfg";
        mlc_dev->lastSeen = std::chrono::system_clock::time_point(std::chrono::milliseconds(1000));
        mlc.deviceList.push_back(mlc_dev);
        auto mlc_sensor = std::make_shared<Sensor>();
        mlc_sensor->deviceId = "mlc-s1";
        mlc_sensor->manufacturer = "MLC_Sens";
        mlc_sensor->lastSeen = std::chrono::system_clock::time_point(std::chrono::milliseconds(2000));
        mlc_sensor->currentValue = 1.5;
        mlc_sensor->minValue = 0.0;
        mlc_sensor->maxValue = 10.0;
        mlc_sensor->samplingInterval = std::chrono::milliseconds(100);
        mlc.sensorMap["mlc_s1"] = mlc_sensor;

        // ======================== 24. SptrTest ========================
        SptrTest st;
        auto st_vec = std::make_shared<std::vector<Sptr<Device>>>();
        auto st_dev = std::make_shared<Device>();
        st_dev->deviceId = "sptr-d1";
        st_dev->manufacturer = "SptrMfg";
        st_dev->lastSeen = std::chrono::system_clock::time_point(std::chrono::milliseconds(3000));
        st_vec->push_back(st_dev);
        st.test1 = st_vec;

        // ======================== 25. MousePosition ========================
        MousePosition mp;
        mp.x = 100;
        mp.y = 200;

        // ======================== 26. ShadowTestData ========================
        ShadowTestData sdt;
        sdt.numbers = {1, 2, 3};
        sdt.items[1] = "one";
        sdt.items[2] = "two";
        sdt.optVal = 99;
        sdt.pos.x = 50;
        sdt.pos.y = 60;

        ShadowTestData sdt_null;
        sdt_null.pos.x = 0;
        sdt_null.pos.y = 0;

        // ======================== 生成 Schema ========================
        std::array<Base*, 26> examples = {
            &base, &abt, &tc, &ctn, &cc, &pc, &child, &sr, &tap, &iasr,
            &mcc, &scc, &testObj, &mqtt, &pd, &cd, &ns, &dev, &nd, &sensor,
            &ts, &shs, &mlc, &st, &mp, &sdt
        };
        auto schemas = buildSchemas(examples);
        std::string schemaJson = schemas.dump(2);
        CHECK(!schemaJson.empty());

        // ======================== 生成数据 JSON ========================
        std::string baseDir = "./";

        // 写入 Schema
        {
            std::ofstream f(baseDir + "e2e_schema_gen.json");
            f << schemaJson;
            CHECK(f.good());
        }

        // 写入数据（所有 26 个类型 + 额外边界数据）
        {
            std::ofstream f(baseDir + "e2e_data_gen.json");

            auto writeEntry = [&f](std::string const& key, Base const& obj, bool last = false) {
                JsonVal j;
                spToJson(obj, j);
                f << "  \"" << key << "\": " << j.dump() << (last ? "\n" : ",\n");
            };

            f << "{\n";
            writeEntry("Base", base);
            writeEntry("AllBasicTypes", abt);
            writeEntry("TemplateContainer", tc);
            writeEntry("ComplexTemplateNesting", ctn);
            writeEntry("ComprehensiveContainer", cc);
            writeEntry("PointerContainer", pc);
            writeEntry("Child", child);
            writeEntry("SelfReferential", sr);
            writeEntry("TemplateAndPointer", tap);
            writeEntry("InheritanceAndSelfReference", iasr);
            writeEntry("MegaComplexClass", mcc);
            writeEntry("SuperComplexContainer", scc);
            writeEntry("Test", testObj);
            writeEntry("MQTT", mqtt);
            writeEntry("PointerDemo", pd);
            writeEntry("ContainerDemo", cd);
            writeEntry("NetworkSystem", ns);
            writeEntry("Device", dev);
            writeEntry("NetworkDevice", nd);
            writeEntry("Sensor", sensor);
            writeEntry("TemperatureSensor", ts);
            writeEntry("SmartHomeSystem", shs);
            writeEntry("MultiLevelContainer", mlc);
            writeEntry("SptrTest", st);
            writeEntry("MousePosition", mp);
            writeEntry("ShadowTestData", sdt);
            writeEntry("ShadowTestData_nullOpt", sdt_null);
            writeEntry("EmptyBase", base, true);
            f << "}\n";
            CHECK(f.good());
        }

        // 清理原始指针
        delete pc.raw_ptr;
        for (auto* p : tap.v_raw_ptr) delete p;

        std::cout << "端到端测试数据已写入 e2e_schema_gen.json 和 e2e_data_gen.json" << std::endl;
    }
}