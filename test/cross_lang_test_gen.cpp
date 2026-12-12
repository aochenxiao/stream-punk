#include "test_common.hpp"
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

static fs::path outDir() {
    auto dir = fs::path(__FILE__).parent_path() / "cross_lang_data";
    fs::create_directories(dir);
    return dir;
}

TEST_SUITE("Cross Language") {

TEST_CASE("cross-language: 生成 MQTT 二进制数据") {
    MQTT mqtt;
    mqtt.host = "mqtt.example.com";
    mqtt.user = "test_user_\xe4\xbd\xa0\xe5\xa5\xbd";
    mqtt.pwd  = "secret123";

    auto path = outDir() / "mqtt.bin";
    {
        std::ofstream outFile(path, std::ios::binary);
        REQUIRE(outFile.is_open());
        O o(outFile);
        o << mqtt;
    }
    CHECK(fs::exists(path));
    CHECK(fs::file_size(path) > 0);

    // 往返验证：读回并校验内容
    {
        std::ifstream inFile(path, std::ios::binary);
        REQUIRE(inFile.is_open());
        I i(inFile);
        MQTT loaded;
        i >> loaded;
        CHECK(loaded.host == "mqtt.example.com");
        CHECK(loaded.user == "test_user_\xe4\xbd\xa0\xe5\xa5\xbd");
        CHECK(loaded.pwd == "secret123");
    }
}

TEST_CASE("cross-language: 生成 TemplateContainer 二进制数据") {
    TemplateContainer tc;
    tc.s        = "Hello Template";
    tc.u8s      = u8"UTF-8 \u4F60\u597D";
    tc.vec      = { -5, 0, 42, 100 };
    tc.deq      = { 1.1, 2.2, 3.3 };
    tc.lst      = { "alpha", "beta", "gamma" };
    tc.shortForwardList = { 10, 20, 30 };
    tc.uintSet  = { 100, 200, 300 };
    tc.stringHashSet = { "red", "green", "blue" };
    tc.intStringMap = { {1, "one"}, {2, "two"}, {3, "three"} };
    tc.stringFloatHashMap = { {"pi", 3.14f}, {"e", 2.72f} };

    auto path = outDir() / "template_container.bin";
    {
        std::ofstream outFile(path, std::ios::binary);
        REQUIRE(outFile.is_open());
        O o(outFile);
        o << tc;
    }
    CHECK(fs::exists(path));
    CHECK(fs::file_size(path) > 0);

    // 往返验证：读回并校验内容
    {
        std::ifstream inFile(path, std::ios::binary);
        REQUIRE(inFile.is_open());
        I i(inFile);
        TemplateContainer loaded;
        i >> loaded;
        CHECK(loaded.s == "Hello Template");
        CHECK(loaded.vec == std::vector<i32>{ -5, 0, 42, 100 });
        CHECK(loaded.deq == std::deque<f64>{ 1.1, 2.2, 3.3 });
        CHECK(loaded.uintSet == std::set<unsigned>{ 100, 200, 300 });
    }
}

TEST_CASE("cross-language: 生成 ComplexTemplateNesting 二进制数据") {
    ComplexTemplateNesting ctn;
    ctn.nestedVectors = {
        { { 1, 2 }, { 3, 4 } },
        { { 5, 6, 7 } }
    };
    ctn.arrayVectors = {
        { 1.5f, 2.5f },
        { 3.5f, 4.5f, 5.5f }
    };
    ctn.mapVectors = {
        { "evens", { 2, 4, 6 } },
        { "odds",  { 1, 3, 5 } }
    };
    ctn.setVecs = {
        { -10, -20 },
        { -30, -40, -50 }
    };

    auto path = outDir() / "complex_template_nesting.bin";
    {
        std::ofstream outFile(path, std::ios::binary);
        REQUIRE(outFile.is_open());
        O o(outFile);
        o << ctn;
    }
    CHECK(fs::exists(path));
    CHECK(fs::file_size(path) > 0);

    // 往返验证
    {
        std::ifstream inFile(path, std::ios::binary);
        REQUIRE(inFile.is_open());
        I i(inFile);
        ComplexTemplateNesting loaded;
        i >> loaded;
        CHECK(loaded.nestedVectors.size() == 2);
        CHECK(loaded.nestedVectors[0] == std::vector<std::vector<u64>>{ { 1, 2 }, { 3, 4 } });
        CHECK(loaded.mapVectors.size() == 2);
    }
}

TEST_CASE("cross-language: 生成 Child 二进制数据") {
    Child child;
    child.b     = false;
    child.i8_v  = 127;
    child.u8_v  = 128;
    child.i16_v = 1000;
    child.u16_v = 2000;
    child.i32_v = 123456;
    child.u32_v = 654321u;
    child.i64_v = 9999999999LL;
    child.u64_v = 8888888888ULL;
    child.f     = 1.0f;
    child.d     = 2.5;
    child.c     = 'Z';
    child.c8    = 0x7E;
    child.c16   = 0x4E2D;
    child.c32   = 0x1F600;
    child.child_field = 42;

    auto path = outDir() / "child.bin";
    {
        std::ofstream outFile(path, std::ios::binary);
        REQUIRE(outFile.is_open());
        O o(outFile);
        o << child;
    }
    CHECK(fs::exists(path));
    CHECK(fs::file_size(path) > 0);

    // 往返验证
    {
        std::ifstream inFile(path, std::ios::binary);
        REQUIRE(inFile.is_open());
        I i(inFile);
        Child loaded;
        i >> loaded;
        CHECK(loaded.b == false);
        CHECK(loaded.i8_v == 127);
        CHECK(loaded.i32_v == 123456);
        CHECK(loaded.u64_v == 8888888888ULL);
        CHECK(loaded.f == 1.0f);
        CHECK(loaded.d == 2.5);
        CHECK(loaded.c == 'Z');
        CHECK(loaded.child_field == 42);
    }
}

TEST_CASE("cross-language: 生成 PointerContainer 二进制数据（空指针）") {
    PointerContainer pc;
    pc.raw_ptr         = nullptr;
    pc.shared_ptr_int  = {};
    pc.unique_ptr_int  = {};

    auto path = outDir() / "pointer_container.bin";
    {
        std::ofstream outFile(path, std::ios::binary);
        REQUIRE(outFile.is_open());
        O o(outFile);
        o << pc;
    }
    CHECK(fs::exists(path));
    CHECK(fs::file_size(path) > 0);

    // 往返验证：空指针应正确序列化/反序列化
    {
        std::ifstream inFile(path, std::ios::binary);
        REQUIRE(inFile.is_open());
        I i(inFile);
        PointerContainer loaded;
        i >> loaded;
        CHECK(loaded.raw_ptr == nullptr);
        CHECK(loaded.shared_ptr_int == nullptr);
        CHECK(loaded.unique_ptr_int == nullptr);
    }
}

TEST_CASE("cross-language: 生成 TemplateAndPointer 二进制数据") {
    int v1 = 100, v2 = 200, v3 = 300;
    TemplateAndPointer tp;
    tp.v_raw_ptr = { &v1, nullptr, &v3 };
    tp.m_str_shared_ptr[std::string("first")]  = std::make_shared<int>(10);
    tp.m_str_shared_ptr[std::string("second")] = std::make_shared<int>(20);

    auto path = outDir() / "template_and_pointer.bin";
    {
        std::ofstream outFile(path, std::ios::binary);
        REQUIRE(outFile.is_open());
        O o(outFile);
        o << tp;
    }
    CHECK(fs::exists(path));
    CHECK(fs::file_size(path) > 0);

    // 往返验证
    {
        std::ifstream inFile(path, std::ios::binary);
        REQUIRE(inFile.is_open());
        I i(inFile);
        TemplateAndPointer loaded;
        i >> loaded;
        CHECK(loaded.v_raw_ptr.size() == 3);
        CHECK(loaded.m_str_shared_ptr.size() == 2);
    }
}

TEST_CASE("cross-language: 生成 Test 二进制数据") {
    Test test;
    test.name    = "TestUser";
    test.pwd     = "p@ssw0rd!";
    test.gateWay = "192.168.1.1";
    test.mask    = "255.255.255.0";
    test.ip      = "10.0.0.1";
    test.dns1    = "8.8.8.8";
    test.dns2    = "1.1.1.1";

    auto path = outDir() / "test.bin";
    {
        std::ofstream outFile(path, std::ios::binary);
        REQUIRE(outFile.is_open());
        O o(outFile);
        o << test;
    }
    CHECK(fs::exists(path));
    CHECK(fs::file_size(path) > 0);

    // 往返验证
    {
        std::ifstream inFile(path, std::ios::binary);
        REQUIRE(inFile.is_open());
        I i(inFile);
        Test loaded;
        i >> loaded;
        CHECK(loaded.name == "TestUser");
        CHECK(loaded.ip == "10.0.0.1");
        CHECK(loaded.dns1 == "8.8.8.8");
    }
}

TEST_CASE("cross-language: 生成 AllBasicTypes 二进制数据（边界值）") {
    AllBasicTypes abt;
    abt.b     = true;
    abt.i8_v  = -128;
    abt.u8_v  = 255;
    abt.i16_v = -32768;
    abt.u16_v = 65535;
    abt.i32_v = -2147483647 - 1;
    abt.u32_v = 4294967295u;
    abt.i64_v = -9223372036854775807LL - 1;
    abt.u64_v = 18446744073709551615ULL;
    abt.f     = 3.14159274f;
    abt.d     = 2.718281828459045;
    abt.c     = 'A';
    abt.c8    = 200;
    abt.c16   = 0x4E2D;
    abt.c32   = 0x1F600;

    auto path = outDir() / "all_basic_types.bin";
    {
        std::ofstream outFile(path, std::ios::binary);
        REQUIRE(outFile.is_open());
        O o(outFile);
        o << abt;
    }
    CHECK(fs::exists(path));
    CHECK(fs::file_size(path) > 0);

    // 往返验证：边界值应正确保留
    {
        std::ifstream inFile(path, std::ios::binary);
        REQUIRE(inFile.is_open());
        I i(inFile);
        AllBasicTypes loaded;
        i >> loaded;
        CHECK(loaded.b == true);
        CHECK(loaded.i8_v == -128);
        CHECK(loaded.u8_v == 255);
        CHECK(loaded.i16_v == -32768);
        CHECK(loaded.u16_v == 65535);
        CHECK(loaded.f == 3.14159274f);
        CHECK(loaded.d == 2.718281828459045);
        CHECK(loaded.c == 'A');
    }
}

} // TEST_SUITE("Cross Language")