#include "test_common.hpp"

using namespace std;

TEST_SUITE("Custom Types") {

TEST_CASE("Test struct basic") {
    stringstream ss;
    O out{ ss };
    I in{ ss };

    Test src;
    src.name = "test object";
    src.ip = "192.168.1.1";
    src.gateWay = "192.168.0.1";
    out << src;

    Test dest;
    in >> dest;

    CHECK(src.name == dest.name);
    CHECK(src.ip == dest.ip);
    CHECK(src.gateWay == dest.gateWay);
}

TEST_CASE("MQTT struct basic") {
    stringstream ss;
    O out{ ss };
    I in{ ss };

    MQTT src;
    src.host = "mqtt.example.com";
    src.user = "admin";
    src.pwd = "secret";
    out << src;

    MQTT dest;
    in >> dest;

    CHECK(src.host == dest.host);
    CHECK(src.user == dest.user);
    CHECK(src.pwd == dest.pwd);
}

TEST_CASE("PointerDemo serialization") {
    stringstream ss;
    O out{ ss };
    I in{ ss };

    auto src = make_shared<PointerDemo>();
    auto testPtr = make_shared<Test>();
    testPtr->name = "Test Object";
    testPtr->ip = "192.168.1.1";

    auto mqttPtr = make_shared<MQTT>();
    mqttPtr->host = "mqtt.example.com";
    mqttPtr->user = "admin";

    src->rawPtr = testPtr.get();
    src->sharedPtr = mqttPtr;
    src->uniquePtr = make_unique<Test>();
    src->uniquePtr->name = "Unique Test";
    src->weakSelf = src;

    out << src;

    Sptr<PointerDemo> dest;
    in >> dest;

    CHECK(dest != nullptr);
    CHECK(dest->rawPtr != nullptr);
    CHECK(dest->rawPtr->name == "Test Object");
    CHECK(dest->sharedPtr != nullptr);
    CHECK(dest->sharedPtr->host == "mqtt.example.com");
    CHECK(dest->sharedPtr->user == "admin");
    CHECK(dest->uniquePtr != nullptr);
    CHECK(dest->uniquePtr->name == "Unique Test");

    auto self = dest->weakSelf.lock();
    CHECK(self == dest);
}

TEST_CASE("ContainerDemo serialization") {
    stringstream ss;
    O out{ ss };
    I in{ ss };

    auto src = make_shared<ContainerDemo>();

    auto test1 = make_shared<Test>();
    test1->name = "Test 1";
    src->testPtrs.push_back(test1);

    auto test2 = make_shared<Test>();
    test2->name = "Test 2";
    src->testPtrs.push_back(test2);

    auto mqtt1 = make_unique<MQTT>();
    mqtt1->host = "broker1.example.com";
    src->mqttConfigs["primary"] = move(mqtt1);

    out << src;

    Sptr<ContainerDemo> dest;
    in >> dest;

    CHECK(dest != nullptr);
    CHECK(dest->testPtrs.size() == 2);
    CHECK(dest->testPtrs[0]->name == "Test 1");
    CHECK(dest->testPtrs[1]->name == "Test 2");
    CHECK(dest->mqttConfigs.count("primary") == 1);
    CHECK(dest->mqttConfigs["primary"]->host == "broker1.example.com");
}

} // TEST_SUITE("Custom Types")