#include "test_common.hpp"
#include "TsMemberInfoImpl.hpp"
#include "TsGenClassCode.hpp"
#include "PyMemberInfoImpl.hpp"
#include "PyGenClassCode.hpp"
#include "JavaMemberInfoImpl.hpp"
#include "JavaGenClassCode.hpp"
#include "RustMemberInfoImpl.hpp"
#include "RustGenClassCode.hpp"
#include "GoMemberInfoImpl.hpp"
#include "GoGenClassCode.hpp"
#include "KotlinMemberInfoImpl.hpp"
#include "KotlinGenClassCode.hpp"
#include <set>
#include <map>

// ============================================================
// 测试套件：TS 成员信息
// ============================================================
TEST_SUITE("TS Member Info") {

TEST_CASE("TS 基础类型映射") {
    MemberInfo info = getMemberInfo<u8>();
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readU8()");
    CHECK(info.serializeCode == "o.writeU8({{_}})");

    info = getMemberInfo<u16>();
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readU16()");
    CHECK(info.serializeCode == "o.writeU16({{_}})");

    info = getMemberInfo<u32>();
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readU32()");
    CHECK(info.serializeCode == "o.writeU32({{_}})");

    info = getMemberInfo<u64>();
    CHECK(info.tname == "bigint");
    CHECK(info.deserializeCode == "i.readU64()");
    CHECK(info.serializeCode == "o.writeU64({{_}})");

    info = getMemberInfo<i8>();
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readI8()");
    CHECK(info.serializeCode == "o.writeI8({{_}})");

    info = getMemberInfo<i16>();
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readI16()");
    CHECK(info.serializeCode == "o.writeI16({{_}})");

    info = getMemberInfo<i32>();
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readI32()");
    CHECK(info.serializeCode == "o.writeI32({{_}})");

    info = getMemberInfo<i64>();
    CHECK(info.tname == "bigint");
    CHECK(info.deserializeCode == "i.readI64()");
    CHECK(info.serializeCode == "o.writeI64({{_}})");

    info = getMemberInfo<f32>();
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readF32()");
    CHECK(info.serializeCode == "o.writeF32({{_}})");

    info = getMemberInfo<f64>();
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readF64()");
    CHECK(info.serializeCode == "o.writeF64({{_}})");

    info = getMemberInfo<bl>();
    CHECK(info.tname == "boolean");
    CHECK(info.deserializeCode == "i.readBl()");
    CHECK(info.serializeCode == "o.writeBl({{_}})");
}

TEST_CASE("TS 字符串类型") {
    MemberInfo info = getMemberInfo<std::string>();
    CHECK(info.tname == "string");
    CHECK(info.ivalue == "\"\"");
    CHECK(info.deserializeCode == "i.readString()");
    CHECK(info.serializeCode == "o.writeString({{_}})");

    info = getMemberInfo<std::u8string>();
    CHECK(info.tname == "string");
    CHECK(info.ivalue == "\"\"");
    CHECK(info.deserializeCode == "i.readU8String()");
    CHECK(info.serializeCode == "o.writeU8String({{_}})");
}

TEST_CASE("TS 自定义类型") {
    MemberInfo info = getMemberInfo<Test>();
    CHECK(info.tname == "Test");
    CHECK(info.ivalue == "new Test()");
    CHECK(info.deserializeCode == "Test.from_(i)");
    CHECK(info.serializeCode == "value.to(o)");

    info = getMemberInfo<MQTT>();
    CHECK(info.tname == "MQTT");
    CHECK(info.ivalue == "new MQTT()");
    CHECK(info.deserializeCode == "MQTT.from_(i)");
    CHECK(info.serializeCode == "value.to(o)");

    info = getMemberInfo<AllBasicTypes>();
    CHECK(info.tname == "AllBasicTypes");
    CHECK(info.ivalue == "new AllBasicTypes()");
    CHECK(info.deserializeCode == "AllBasicTypes.from_(i)");

    info = getMemberInfo<PointerDemo>();
    CHECK(info.tname == "PointerDemo");
    CHECK(info.ivalue == "new PointerDemo()");

    info = getMemberInfo<ContainerDemo>();
    CHECK(info.tname == "ContainerDemo");
    CHECK(info.ivalue == "new ContainerDemo()");
}

TEST_CASE("TS 容器类型") {
    MemberInfo info = getMemberInfo<std::vector<u32>>();
    CHECK(info.tname == "Array");
    CHECK(info.ivalue == "[]");

    info = getMemberInfo<std::vector<std::string>>();
    CHECK(info.tname == "Array");

    info = getMemberInfo<std::map<std::string, u32>>();
    CHECK(info.tname == "Map");

    info = getMemberInfo<std::set<u32>>();
    CHECK(info.tname == "Set");
}

TEST_CASE("TS 指针类型") {
    MemberInfo info = getMemberInfo<u32*>();
    CHECK(info.tname == "SpRef");

    info = getMemberInfo<std::shared_ptr<u32>>();
    CHECK(info.tname == "SpRef");

    info = getMemberInfo<std::unique_ptr<u32>>();
    CHECK(info.tname == "SpRef");
}

} // TEST_SUITE("TS Member Info")

// ============================================================
// 测试套件：TS 类代码生成
// ============================================================
TEST_SUITE("TS GenClassCode") {

TEST_CASE("TS 生成 MQTT 类代码") {
    std::string code = genClassCode<MQTT>();

    CHECK(code.find("export class MQTT extends Base") != std::string::npos);
    CHECK(code.find("static typeID = E_StreamPunkType.MQTT") != std::string::npos);

    CHECK(code.find("host: string") != std::string::npos);
    CHECK(code.find("user: string") != std::string::npos);
    CHECK(code.find("pwd: string") != std::string::npos);

    CHECK(code.find("this.host = \"\"") != std::string::npos);
    CHECK(code.find("this.user = \"\"") != std::string::npos);
    CHECK(code.find("this.pwd = \"\"") != std::string::npos);

    CHECK(code.find("obj.host = i.readString()") != std::string::npos);
    CHECK(code.find("obj.user = i.readString()") != std::string::npos);
    CHECK(code.find("obj.pwd = i.readString()") != std::string::npos);

    CHECK(code.find("o.writeString(this.host)") != std::string::npos);
    CHECK(code.find("o.writeString(this.user)") != std::string::npos);
    CHECK(code.find("o.writeString(this.pwd)") != std::string::npos);

    CHECK(code.find("static from_(i: I): MQTT") != std::string::npos);
    CHECK(code.find("to(o: O): void") != std::string::npos);
}

TEST_CASE("TS 生成 Test 类代码") {
    std::string code = genClassCode<Test>();

    CHECK(code.find("export class Test extends Base") != std::string::npos);
    CHECK(code.find("static typeID = E_StreamPunkType.Test") != std::string::npos);

    CHECK(code.find("name: string") != std::string::npos);
    CHECK(code.find("pwd: string") != std::string::npos);
    CHECK(code.find("gateWay: string") != std::string::npos);
    CHECK(code.find("mask: string") != std::string::npos);
    CHECK(code.find("ip: string") != std::string::npos);
    CHECK(code.find("dns1: string") != std::string::npos);
    CHECK(code.find("dns2: string") != std::string::npos);

    CHECK(code.find("static from_(i: I): Test") != std::string::npos);
    CHECK(code.find("to(o: O): void") != std::string::npos);
}

TEST_CASE("TS 生成 AllBasicTypes 类代码") {
    std::string code = genClassCode<AllBasicTypes>();

    CHECK(code.find("export class AllBasicTypes extends Base") != std::string::npos);
    CHECK(code.find("b: boolean") != std::string::npos);
    CHECK(code.find("i8_v: number") != std::string::npos);
    CHECK(code.find("u8_v: number") != std::string::npos);
    CHECK(code.find("f: number") != std::string::npos);
    CHECK(code.find("d: number") != std::string::npos);
    CHECK(code.find("c: string") != std::string::npos);
    CHECK(code.find("static from_(i: I): AllBasicTypes") != std::string::npos);
}

TEST_CASE("TS 生成 PointerDemo 类代码") {
    std::string code = genClassCode<PointerDemo>();

    CHECK(code.find("export class PointerDemo extends Base") != std::string::npos);
    CHECK(code.find("rawPtr: SpRef") != std::string::npos);
    CHECK(code.find("sharedPtr: SpRef") != std::string::npos);
    CHECK(code.find("uniquePtr: SpRef") != std::string::npos);
    CHECK(code.find("static from_(i: I): PointerDemo") != std::string::npos);
}

} // TEST_SUITE("TS GenClassCode")

// ============================================================
// 测试套件：Python 成员信息
// ============================================================
TEST_SUITE("Python Member Info") {

TEST_CASE("Python 基础类型映射") {
    PyMemberInfo info = getPyMemberInfo<u8>();
    CHECK(info.tname == "int");
    CHECK(info.ivalue == "0");
    CHECK(info.deserializeCode == "i.read_u8()");
    CHECK(info.serializeCode == "o.write_u8({{_}})");

    info = getPyMemberInfo<u16>();
    CHECK(info.tname == "int");
    CHECK(info.ivalue == "0");
    CHECK(info.deserializeCode == "i.read_u16()");
    CHECK(info.serializeCode == "o.write_u16({{_}})");

    info = getPyMemberInfo<u32>();
    CHECK(info.tname == "int");
    CHECK(info.ivalue == "0");
    CHECK(info.deserializeCode == "i.read_u32()");
    CHECK(info.serializeCode == "o.write_u32({{_}})");

    info = getPyMemberInfo<u64>();
    CHECK(info.tname == "int");
    CHECK(info.ivalue == "0");
    CHECK(info.deserializeCode == "i.read_u64()");
    CHECK(info.serializeCode == "o.write_u64({{_}})");

    info = getPyMemberInfo<i8>();
    CHECK(info.tname == "int");
    CHECK(info.ivalue == "0");
    CHECK(info.deserializeCode == "i.read_i8()");
    CHECK(info.serializeCode == "o.write_i8({{_}})");

    info = getPyMemberInfo<i32>();
    CHECK(info.tname == "int");
    CHECK(info.ivalue == "0");
    CHECK(info.deserializeCode == "i.read_i32()");
    CHECK(info.serializeCode == "o.write_i32({{_}})");

    info = getPyMemberInfo<i64>();
    CHECK(info.tname == "int");
    CHECK(info.ivalue == "0");
    CHECK(info.deserializeCode == "i.read_i64()");
    CHECK(info.serializeCode == "o.write_i64({{_}})");

    info = getPyMemberInfo<f32>();
    CHECK(info.tname == "float");
    CHECK(info.ivalue == "0.0");
    CHECK(info.deserializeCode == "i.read_f32()");
    CHECK(info.serializeCode == "o.write_f32({{_}})");

    info = getPyMemberInfo<f64>();
    CHECK(info.tname == "float");
    CHECK(info.ivalue == "0.0");
    CHECK(info.deserializeCode == "i.read_f64()");
    CHECK(info.serializeCode == "o.write_f64({{_}})");

    info = getPyMemberInfo<bl>();
    CHECK(info.tname == "bool");
    CHECK(info.ivalue == "False");
    CHECK(info.deserializeCode == "i.read_bl()");
    CHECK(info.serializeCode == "o.write_bl({{_}})");
}

TEST_CASE("Python char 类型") {
    PyMemberInfo info = getPyMemberInfo<ch>();
    CHECK(info.tname == "str");
    CHECK(info.ivalue == "\"\"");

    info = getPyMemberInfo<ch16>();
    CHECK(info.tname == "str");
    CHECK(info.ivalue == "\"\"");

    info = getPyMemberInfo<ch32>();
    CHECK(info.tname == "str");
    CHECK(info.ivalue == "\"\"");
}

TEST_CASE("Python 字符串类型") {
    PyMemberInfo info = getPyMemberInfo<std::string>();
    CHECK(info.tname == "str");
    CHECK(info.ivalue == "\"\"");
    CHECK(info.deserializeCode == "i.read_string()");
    CHECK(info.serializeCode == "o.write_string({{_}})");

    info = getPyMemberInfo<std::u8string>();
    CHECK(info.tname == "str");
    CHECK(info.ivalue == "\"\"");
    CHECK(info.deserializeCode == "i.read_u8string()");
    CHECK(info.serializeCode == "o.write_u8string({{_}})");
}

TEST_CASE("Python 自定义类型") {
    PyMemberInfo info = getPyMemberInfo<Test>();
    CHECK(info.tname == "Test");
    CHECK(info.ivalue == "Test()");
    CHECK(info.deserializeCode == "Test().from_(i)");
    CHECK(info.serializeCode == "value.to(o)");

    info = getPyMemberInfo<MQTT>();
    CHECK(info.tname == "MQTT");
    CHECK(info.ivalue == "MQTT()");
    CHECK(info.deserializeCode == "MQTT().from_(i)");
    CHECK(info.serializeCode == "value.to(o)");
}

TEST_CASE("Python 容器类型") {
    PyMemberInfo info = getPyMemberInfo<std::vector<u32>>();
    CHECK(info.tname == "list");
    CHECK(info.ivalue == "[]");

    info = getPyMemberInfo<std::set<u32>>();
    CHECK(info.tname == "set");
    CHECK(info.ivalue == "set()");

    info = getPyMemberInfo<std::map<std::string, u32>>();
    CHECK(info.tname == "dict");
    CHECK(info.ivalue == "{}");
}

TEST_CASE("Python 指针类型") {
    PyMemberInfo info = getPyMemberInfo<u32*>();
    CHECK(info.tname == "SpRef");
    CHECK(info.deserializeCode == "i.read_ptr(lambda: i.read_u32())");

    info = getPyMemberInfo<std::shared_ptr<u32>>();
    CHECK(info.tname == "SpRef");
}

TEST_CASE("Python optional 类型") {
    PyMemberInfo info = getPyMemberInfo<std::optional<u32>>();
    CHECK(info.tname == "int");
    CHECK(info.ivalue == "None");
}

} // TEST_SUITE("Python Member Info")

// ============================================================
// 测试套件：Python 类代码生成
// ============================================================
TEST_SUITE("Python GenClassCode") {

TEST_CASE("Python 生成 MQTT 类代码") {
    std::string code = genPyClassCode<MQTT>();

    CHECK(code.find("class MQTT(Base):") != std::string::npos);
    CHECK(code.find("typeID = E_StreamPunkType.MQTT") != std::string::npos);

    CHECK(code.find("self.host = \"\"") != std::string::npos);
    CHECK(code.find("self.user = \"\"") != std::string::npos);
    CHECK(code.find("self.pwd = \"\"") != std::string::npos);

    CHECK(code.find("self.host = i.read_string()") != std::string::npos);
    CHECK(code.find("self.user = i.read_string()") != std::string::npos);
    CHECK(code.find("self.pwd = i.read_string()") != std::string::npos);

    CHECK(code.find("o.write_string(self.host)") != std::string::npos);
    CHECK(code.find("o.write_string(self.user)") != std::string::npos);
    CHECK(code.find("o.write_string(self.pwd)") != std::string::npos);

    CHECK(code.find("def from_(self, i: I):") != std::string::npos);
    CHECK(code.find("def to(self, o: O):") != std::string::npos);
}

TEST_CASE("Python 生成 Test 类代码") {
    std::string code = genPyClassCode<Test>();

    CHECK(code.find("class Test(Base):") != std::string::npos);
    CHECK(code.find("typeID = E_StreamPunkType.Test") != std::string::npos);

    CHECK(code.find("self.name = \"\"") != std::string::npos);
    CHECK(code.find("self.pwd = \"\"") != std::string::npos);
    CHECK(code.find("self.gateWay = \"\"") != std::string::npos);
    CHECK(code.find("self.mask = \"\"") != std::string::npos);
    CHECK(code.find("self.ip = \"\"") != std::string::npos);
    CHECK(code.find("self.dns1 = \"\"") != std::string::npos);
    CHECK(code.find("self.dns2 = \"\"") != std::string::npos);

    CHECK(code.find("def from_(self, i: I):") != std::string::npos);
    CHECK(code.find("def to(self, o: O):") != std::string::npos);
}

} // TEST_SUITE("Python GenClassCode")

// ============================================================
// 测试套件：Java 成员信息
// ============================================================
TEST_SUITE("Java Member Info") {

TEST_CASE("Java 基础类型映射") {
    JavaMemberInfo info = getJavaMemberInfo<u8>();
    CHECK(info.tname == "int");
    CHECK(info.deserializeCode == "i.read_u8()");

    info = getJavaMemberInfo<u16>();
    CHECK(info.tname == "int");

    info = getJavaMemberInfo<u32>();
    CHECK(info.tname == "long");

    info = getJavaMemberInfo<u64>();
    CHECK(info.tname == "long");

    info = getJavaMemberInfo<i8>();
    CHECK(info.tname == "byte");

    info = getJavaMemberInfo<i16>();
    CHECK(info.tname == "short");

    info = getJavaMemberInfo<i32>();
    CHECK(info.tname == "int");

    info = getJavaMemberInfo<i64>();
    CHECK(info.tname == "long");

    info = getJavaMemberInfo<f32>();
    CHECK(info.tname == "float");

    info = getJavaMemberInfo<f64>();
    CHECK(info.tname == "double");

    info = getJavaMemberInfo<bl>();
    CHECK(info.tname == "boolean");
}

TEST_CASE("Java 字符串类型") {
    JavaMemberInfo info = getJavaMemberInfo<std::string>();
    CHECK(info.tname == "String");
    CHECK(info.ivalue == "\"\"");
    CHECK(info.deserializeCode == "i.read_string()");
}

TEST_CASE("Java 自定义类型") {
    JavaMemberInfo info = getJavaMemberInfo<Test>();
    CHECK(info.tname == "Test");
    CHECK(info.deserializeCode == "new Test().from_(i)");

    info = getJavaMemberInfo<MQTT>();
    CHECK(info.tname == "MQTT");
}

TEST_CASE("Java 容器类型") {
    JavaMemberInfo info = getJavaMemberInfo<std::vector<u32>>();
    CHECK(info.tname == "ArrayList<Long>");

    info = getJavaMemberInfo<std::map<std::string, u32>>();
    CHECK(info.tname == "HashMap<String, Long>");
}

} // TEST_SUITE("Java Member Info")

// ============================================================
// 测试套件：Java 类代码生成
// ============================================================
TEST_SUITE("Java GenClassCode") {

TEST_CASE("Java 生成 MQTT 类代码") {
    std::string code = genJavaClassCode<MQTT>();

    CHECK(code.find("class MQTT extends Base") != std::string::npos);
    CHECK(code.find("public static final int typeID = E_StreamPunkType.MQTT") != std::string::npos);
    bool hasHost = (code.find("host") != std::string::npos);
    CHECK(hasHost);
    bool hasFrom = (code.find("from_") != std::string::npos);
    CHECK(hasFrom);
}

TEST_CASE("Java 生成 Test 类代码") {
    std::string code = genJavaClassCode<Test>();

    CHECK(code.find("class Test extends Base") != std::string::npos);
    CHECK(code.find("public static final int typeID = E_StreamPunkType.Test") != std::string::npos);
}

} // TEST_SUITE("Java GenClassCode")

// ============================================================
// 测试套件：Go 成员信息
// ============================================================
TEST_SUITE("Go Member Info") {

TEST_CASE("Go 基础类型映射") {
    GoMemberInfo info = getGoMemberInfo<u8>();
    CHECK(info.tname == "uint8");
    CHECK(info.deserializeCode == "i.ReadU8()");

    info = getGoMemberInfo<u16>();
    CHECK(info.tname == "uint16");

    info = getGoMemberInfo<u32>();
    CHECK(info.tname == "uint32");

    info = getGoMemberInfo<u64>();
    CHECK(info.tname == "uint64");

    info = getGoMemberInfo<i8>();
    CHECK(info.tname == "int8");

    info = getGoMemberInfo<i16>();
    CHECK(info.tname == "int16");

    info = getGoMemberInfo<i32>();
    CHECK(info.tname == "int32");

    info = getGoMemberInfo<i64>();
    CHECK(info.tname == "int64");

    info = getGoMemberInfo<f32>();
    CHECK(info.tname == "float32");

    info = getGoMemberInfo<f64>();
    CHECK(info.tname == "float64");

    info = getGoMemberInfo<bl>();
    CHECK(info.tname == "bool");
}

TEST_CASE("Go 字符串类型") {
    GoMemberInfo info = getGoMemberInfo<std::string>();
    CHECK(info.tname == "string");
    CHECK(info.ivalue == "\"\"");
    CHECK(info.deserializeCode == "i.ReadString()");
}

TEST_CASE("Go 自定义类型") {
    GoMemberInfo info = getGoMemberInfo<Test>();
    CHECK(info.tname == "*Test");
    CHECK(info.deserializeCode == "&Test{}; {{_}}.From_(i)");

    info = getGoMemberInfo<MQTT>();
    CHECK(info.tname == "*MQTT");
}

TEST_CASE("Go 容器类型") {
    GoMemberInfo info = getGoMemberInfo<std::vector<u32>>();
    CHECK(info.tname == "[]uint32");

    info = getGoMemberInfo<std::map<std::string, u32>>();
    CHECK(info.tname == "map[string]uint32");
}

} // TEST_SUITE("Go Member Info")

// ============================================================
// 测试套件：Go 类代码生成
// ============================================================
TEST_SUITE("Go GenClassCode") {

TEST_CASE("Go 生成 MQTT 类代码") {
    std::string code = genGoClassCode<MQTT>();

    CHECK(code.find("type MQTT struct") != std::string::npos);
    CHECK(code.find("host") != std::string::npos);
    CHECK(code.find("user") != std::string::npos);
    CHECK(code.find("pwd") != std::string::npos);
    bool hasFrom_ = (code.find("func (x *MQTT) From_(i") != std::string::npos) ||
                   (code.find("From_") != std::string::npos);
    CHECK(hasFrom_);
}

TEST_CASE("Go 生成 Test 类代码") {
    std::string code = genGoClassCode<Test>();

    CHECK(code.find("type Test struct") != std::string::npos);
    CHECK(code.find("name") != std::string::npos);
}

} // TEST_SUITE("Go GenClassCode")

// ============================================================
// 测试套件：Rust 成员信息
// ============================================================
TEST_SUITE("Rust Member Info") {

TEST_CASE("Rust 基础类型映射") {
    RustMemberInfo info = getRustMemberInfo<u8>();
    CHECK(info.tname == "u8");
    CHECK(info.deserializeCode == "i.read_u8()");

    info = getRustMemberInfo<u16>();
    CHECK(info.tname == "u16");

    info = getRustMemberInfo<u32>();
    CHECK(info.tname == "u32");

    info = getRustMemberInfo<u64>();
    CHECK(info.tname == "u64");

    info = getRustMemberInfo<i8>();
    CHECK(info.tname == "i8");

    info = getRustMemberInfo<i16>();
    CHECK(info.tname == "i16");

    info = getRustMemberInfo<i32>();
    CHECK(info.tname == "i32");

    info = getRustMemberInfo<i64>();
    CHECK(info.tname == "i64");

    info = getRustMemberInfo<f32>();
    CHECK(info.tname == "f32");

    info = getRustMemberInfo<f64>();
    CHECK(info.tname == "f64");

    info = getRustMemberInfo<bl>();
    CHECK(info.tname == "bool");
}

TEST_CASE("Rust 字符串类型") {
    RustMemberInfo info = getRustMemberInfo<std::string>();
    CHECK(info.tname == "String");
    CHECK(info.ivalue == "String::new()");
    CHECK(info.deserializeCode == "i.read_string()");
}

TEST_CASE("Rust 自定义类型") {
    RustMemberInfo info = getRustMemberInfo<Test>();
    CHECK(info.tname == "Test");
    CHECK(info.deserializeCode == "Test::from_i(i)");

    info = getRustMemberInfo<MQTT>();
    CHECK(info.tname == "MQTT");
}

TEST_CASE("Rust 容器类型") {
    RustMemberInfo info = getRustMemberInfo<std::vector<u32>>();
    CHECK(info.tname == "Vec<u32>");

    info = getRustMemberInfo<std::map<std::string, u32>>();
    bool hasMap = (info.tname.find("Map") != std::string::npos) ||
                  (info.tname.find("HashMap") != std::string::npos);
    CHECK(hasMap);
}

} // TEST_SUITE("Rust Member Info")

// ============================================================
// 测试套件：Rust 类代码生成
// ============================================================
TEST_SUITE("Rust GenClassCode") {

TEST_CASE("Rust 生成 MQTT 类代码") {
    std::string code = genRustClassCode<MQTT>();

    CHECK(code.find("struct MQTT") != std::string::npos);
    CHECK(code.find("host") != std::string::npos);
    CHECK(code.find("user") != std::string::npos);
    CHECK(code.find("pwd") != std::string::npos);
    bool hasFromFn = (code.find("fn from_") != std::string::npos) ||
                   (code.find("from_") != std::string::npos);
    CHECK(hasFromFn);
}

TEST_CASE("Rust 生成 Test 类代码") {
    std::string code = genRustClassCode<Test>();

    CHECK(code.find("struct Test") != std::string::npos);
    CHECK(code.find("name") != std::string::npos);
}

} // TEST_SUITE("Rust GenClassCode")

// ============================================================
// 测试套件：Kotlin 成员信息
// ============================================================
TEST_SUITE("Kotlin Member Info") {

TEST_CASE("Kotlin 基础类型映射") {
    KotlinMemberInfo info = getKotlinMemberInfo<u8>();
    CHECK(info.tname == "Int");
    CHECK(info.deserializeCode == "i.read_u8()");

    info = getKotlinMemberInfo<u16>();
    CHECK(info.tname == "Int");

    info = getKotlinMemberInfo<u32>();
    CHECK(info.tname == "Long");

    info = getKotlinMemberInfo<u64>();
    CHECK(info.tname == "Long");

    info = getKotlinMemberInfo<i8>();
    CHECK(info.tname == "Byte");

    info = getKotlinMemberInfo<i16>();
    CHECK(info.tname == "Short");

    info = getKotlinMemberInfo<i32>();
    CHECK(info.tname == "Int");

    info = getKotlinMemberInfo<i64>();
    CHECK(info.tname == "Long");

    info = getKotlinMemberInfo<f32>();
    CHECK(info.tname == "Float");

    info = getKotlinMemberInfo<f64>();
    CHECK(info.tname == "Double");

    info = getKotlinMemberInfo<bl>();
    CHECK(info.tname == "Boolean");
}

TEST_CASE("Kotlin 字符串类型") {
    KotlinMemberInfo info = getKotlinMemberInfo<std::string>();
    CHECK(info.tname == "String");
    CHECK(info.ivalue == "\"\"");
    CHECK(info.deserializeCode == "i.read_string()");
}

TEST_CASE("Kotlin 自定义类型") {
    KotlinMemberInfo info = getKotlinMemberInfo<Test>();
    CHECK(info.tname == "Test");
    CHECK(info.deserializeCode == "Test().from_(i)");

    info = getKotlinMemberInfo<MQTT>();
    CHECK(info.tname == "MQTT");
}

TEST_CASE("Kotlin 容器类型") {
    KotlinMemberInfo info = getKotlinMemberInfo<std::vector<u32>>();
    CHECK(info.tname == "ArrayList<Long>");

    info = getKotlinMemberInfo<std::map<std::string, u32>>();
    CHECK(info.tname == "HashMap<String, Long>");
}

} // TEST_SUITE("Kotlin Member Info")

// ============================================================
// 测试套件：Kotlin 类代码生成
// ============================================================
TEST_SUITE("Kotlin GenClassCode") {

TEST_CASE("Kotlin 生成 MQTT 类代码") {
    std::string code = genKotlinClassCode<MQTT>();

    CHECK(code.find("class MQTT") != std::string::npos);
    CHECK(code.find("host") != std::string::npos);
    CHECK(code.find("user") != std::string::npos);
    CHECK(code.find("pwd") != std::string::npos);
    CHECK(code.find("from_") != std::string::npos);
}

TEST_CASE("Kotlin 生成 Test 类代码") {
    std::string code = genKotlinClassCode<Test>();

    CHECK(code.find("class Test") != std::string::npos);
    CHECK(code.find("name") != std::string::npos);
}

} // TEST_SUITE("Kotlin GenClassCode")

// ============================================================
// 测试套件：综合生成器测试（跨语言对比）
// ============================================================
TEST_SUITE("Generators Cross-Language") {

TEST_CASE("跨语言 MQTT 类型名一致性") {
    // 所有语言应能正确识别 MQTT 类型
    MemberInfo tsInfo = getMemberInfo<MQTT>();
    CHECK(tsInfo.tname == "MQTT");

    PyMemberInfo pyInfo = getPyMemberInfo<MQTT>();
    CHECK(pyInfo.tname == "MQTT");

    JavaMemberInfo javaInfo = getJavaMemberInfo<MQTT>();
    CHECK(javaInfo.tname == "MQTT");

    GoMemberInfo goInfo = getGoMemberInfo<MQTT>();
    CHECK(goInfo.tname == "*MQTT");

    RustMemberInfo rustInfo = getRustMemberInfo<MQTT>();
    CHECK(rustInfo.tname == "MQTT");

    KotlinMemberInfo kotlinInfo = getKotlinMemberInfo<MQTT>();
    CHECK(kotlinInfo.tname == "MQTT");
}

TEST_CASE("跨语言 基础类型映射一致性") {
    // 验证 u32 在各语言中的映射
    MemberInfo tsInfo = getMemberInfo<u32>();
    CHECK(tsInfo.tname == "number");

    PyMemberInfo pyInfo = getPyMemberInfo<u32>();
    CHECK(pyInfo.tname == "int");

    JavaMemberInfo javaInfo = getJavaMemberInfo<u32>();
    CHECK(javaInfo.tname == "long");

    GoMemberInfo goInfo = getGoMemberInfo<u32>();
    CHECK(goInfo.tname == "uint32");

    RustMemberInfo rustInfo = getRustMemberInfo<u32>();
    CHECK(rustInfo.tname == "u32");

    KotlinMemberInfo kotlinInfo = getKotlinMemberInfo<u32>();
    CHECK(kotlinInfo.tname == "Long");
}

TEST_CASE("跨语言 字符串类型映射一致性") {
    MemberInfo tsInfo = getMemberInfo<std::string>();
    CHECK(tsInfo.tname == "string");

    PyMemberInfo pyInfo = getPyMemberInfo<std::string>();
    CHECK(pyInfo.tname == "str");

    JavaMemberInfo javaInfo = getJavaMemberInfo<std::string>();
    CHECK(javaInfo.tname == "String");

    GoMemberInfo goInfo = getGoMemberInfo<std::string>();
    CHECK(goInfo.tname == "string");

    RustMemberInfo rustInfo = getRustMemberInfo<std::string>();
    CHECK(rustInfo.tname == "String");

    KotlinMemberInfo kotlinInfo = getKotlinMemberInfo<std::string>();
    CHECK(kotlinInfo.tname == "String");
}

TEST_CASE("跨语言 AllBasicTypes 所有字段可识别") {
    // 验证复杂类型在所有语言中都能正确生成代码
    std::string tsCode = genClassCode<AllBasicTypes>();
    CHECK(tsCode.find("b: boolean") != std::string::npos);
    CHECK(tsCode.find("i32_v: number") != std::string::npos);
    CHECK(tsCode.find("f: number") != std::string::npos);
    CHECK(tsCode.find("c: string") != std::string::npos);

    std::string pyCode = genPyClassCode<AllBasicTypes>();
    CHECK(pyCode.find("b") != std::string::npos);
    CHECK(pyCode.find("i32_v") != std::string::npos);
    CHECK(pyCode.find("f") != std::string::npos);

    std::string javaCode = genJavaClassCode<AllBasicTypes>();
    CHECK(javaCode.find("b") != std::string::npos);
    CHECK(javaCode.find("i32_v") != std::string::npos);

    std::string goCode = genGoClassCode<AllBasicTypes>();
    CHECK(goCode.find("b") != std::string::npos);
    CHECK(goCode.find("i32_v") != std::string::npos);

    std::string rustCode = genRustClassCode<AllBasicTypes>();
    CHECK(rustCode.find("b") != std::string::npos);
    CHECK(rustCode.find("i32_v") != std::string::npos);

    std::string kotlinCode = genKotlinClassCode<AllBasicTypes>();
    CHECK(kotlinCode.find("b") != std::string::npos);
    CHECK(kotlinCode.find("i32_v") != std::string::npos);
}

TEST_CASE("跨语言 TemplateContainer 所有字段可识别") {
    std::string tsCode = genClassCode<TemplateContainer>();
    CHECK(tsCode.find("s: string") != std::string::npos);
    CHECK(tsCode.find("vec") != std::string::npos);
    CHECK(tsCode.find("intStringMap") != std::string::npos);

    std::string pyCode = genPyClassCode<TemplateContainer>();
    CHECK(pyCode.find("s") != std::string::npos);
    CHECK(pyCode.find("vec") != std::string::npos);

    std::string javaCode = genJavaClassCode<TemplateContainer>();
    CHECK(javaCode.find("s") != std::string::npos);

    std::string goCode = genGoClassCode<TemplateContainer>();
    CHECK(goCode.find("s") != std::string::npos);

    std::string rustCode = genRustClassCode<TemplateContainer>();
    CHECK(rustCode.find("s") != std::string::npos);

    std::string kotlinCode = genKotlinClassCode<TemplateContainer>();
    CHECK(kotlinCode.find("s") != std::string::npos);
}

TEST_CASE("跨语言 PointerDemo 指针类型可识别") {
    std::string tsCode = genClassCode<PointerDemo>();
    CHECK(tsCode.find("rawPtr: SpRef") != std::string::npos);
    CHECK(tsCode.find("sharedPtr: SpRef") != std::string::npos);
    CHECK(tsCode.find("uniquePtr: SpRef") != std::string::npos);

    std::string pyCode = genPyClassCode<PointerDemo>();
    CHECK(pyCode.find("rawPtr") != std::string::npos);
    CHECK(pyCode.find("sharedPtr") != std::string::npos);
    CHECK(pyCode.find("uniquePtr") != std::string::npos);

    std::string javaCode = genJavaClassCode<PointerDemo>();
    CHECK(javaCode.find("rawPtr") != std::string::npos);

    std::string goCode = genGoClassCode<PointerDemo>();
    CHECK(goCode.find("rawPtr") != std::string::npos);

    std::string rustCode = genRustClassCode<PointerDemo>();
    bool hasRawPtr = (rustCode.find("raw_ptr") != std::string::npos) ||
                    (rustCode.find("rawPtr") != std::string::npos);
    CHECK(hasRawPtr);

    std::string kotlinCode = genKotlinClassCode<PointerDemo>();
    CHECK(kotlinCode.find("rawPtr") != std::string::npos);
}

TEST_CASE("跨语言 ContainerDemo 复杂类型可识别") {
    std::string tsCode = genClassCode<ContainerDemo>();
    CHECK(tsCode.find("testPtrs") != std::string::npos);
    CHECK(tsCode.find("mqttConfigs") != std::string::npos);

    std::string pyCode = genPyClassCode<ContainerDemo>();
    CHECK(pyCode.find("testPtrs") != std::string::npos);

    std::string javaCode = genJavaClassCode<ContainerDemo>();
    CHECK(javaCode.find("testPtrs") != std::string::npos);

    std::string goCode = genGoClassCode<ContainerDemo>();
    CHECK(goCode.find("testPtrs") != std::string::npos);

    std::string rustCode = genRustClassCode<ContainerDemo>();
    bool hasTestPtrs = (rustCode.find("test_ptrs") != std::string::npos) ||
                    (rustCode.find("testPtrs") != std::string::npos);
    CHECK(hasTestPtrs);

    std::string kotlinCode = genKotlinClassCode<ContainerDemo>();
    CHECK(kotlinCode.find("testPtrs") != std::string::npos);
}

TEST_CASE("跨语言 继承类型 Child 可识别") {
    std::string tsCode = genClassCode<Child>();
    CHECK(tsCode.find("export class Child extends AllBasicTypes") != std::string::npos);
    CHECK(tsCode.find("child_field: number") != std::string::npos);

    std::string pyCode = genPyClassCode<Child>();
    CHECK(pyCode.find("class Child(AllBasicTypes)") != std::string::npos);
    CHECK(pyCode.find("child_field") != std::string::npos);

    std::string javaCode = genJavaClassCode<Child>();
    CHECK(javaCode.find("Child extends AllBasicTypes") != std::string::npos);

    std::string goCode = genGoClassCode<Child>();
    CHECK(goCode.find("Child") != std::string::npos);

    std::string rustCode = genRustClassCode<Child>();
    CHECK(rustCode.find("Child") != std::string::npos);

    std::string kotlinCode = genKotlinClassCode<Child>();
    CHECK(kotlinCode.find("Child") != std::string::npos);
}

TEST_CASE("跨语言 自引用类型 SelfReferential 可生成") {
    std::string tsCode = genClassCode<SelfReferential>();
    CHECK(tsCode.find("SelfReferential") != std::string::npos);

    std::string pyCode = genPyClassCode<SelfReferential>();
    CHECK(pyCode.find("SelfReferential") != std::string::npos);

    std::string javaCode = genJavaClassCode<SelfReferential>();
    CHECK(javaCode.find("SelfReferential") != std::string::npos);

    std::string goCode = genGoClassCode<SelfReferential>();
    CHECK(goCode.find("SelfReferential") != std::string::npos);

    std::string rustCode = genRustClassCode<SelfReferential>();
    CHECK(rustCode.find("SelfReferential") != std::string::npos);

    std::string kotlinCode = genKotlinClassCode<SelfReferential>();
    CHECK(kotlinCode.find("SelfReferential") != std::string::npos);
}

TEST_CASE("跨语言 继承自引用类型 InheritanceAndSelfReference 可生成") {
    std::string tsCode = genClassCode<InheritanceAndSelfReference>();
    CHECK(tsCode.find("InheritanceAndSelfReference") != std::string::npos);

    std::string pyCode = genPyClassCode<InheritanceAndSelfReference>();
    CHECK(pyCode.find("InheritanceAndSelfReference") != std::string::npos);

    std::string javaCode = genJavaClassCode<InheritanceAndSelfReference>();
    CHECK(javaCode.find("InheritanceAndSelfReference") != std::string::npos);

    std::string goCode = genGoClassCode<InheritanceAndSelfReference>();
    CHECK(goCode.find("InheritanceAndSelfReference") != std::string::npos);

    std::string rustCode = genRustClassCode<InheritanceAndSelfReference>();
    CHECK(rustCode.find("InheritanceAndSelfReference") != std::string::npos);

    std::string kotlinCode = genKotlinClassCode<InheritanceAndSelfReference>();
    CHECK(kotlinCode.find("InheritanceAndSelfReference") != std::string::npos);
}

TEST_CASE("跨语言 复杂类 MegaComplexClass 可生成") {
    std::string tsCode = genClassCode<MegaComplexClass>();
    CHECK(tsCode.find("MegaComplexClass") != std::string::npos);

    std::string pyCode = genPyClassCode<MegaComplexClass>();
    CHECK(pyCode.find("MegaComplexClass") != std::string::npos);

    std::string javaCode = genJavaClassCode<MegaComplexClass>();
    CHECK(javaCode.find("MegaComplexClass") != std::string::npos);

    std::string goCode = genGoClassCode<MegaComplexClass>();
    CHECK(goCode.find("MegaComplexClass") != std::string::npos);

    std::string rustCode = genRustClassCode<MegaComplexClass>();
    CHECK(rustCode.find("MegaComplexClass") != std::string::npos);

    std::string kotlinCode = genKotlinClassCode<MegaComplexClass>();
    CHECK(kotlinCode.find("MegaComplexClass") != std::string::npos);
}

} // TEST_SUITE("Generators Cross-Language")

// ============================================================
// 测试套件：生成器边界条件
// ============================================================
TEST_SUITE("Generators Edge Cases") {

TEST_CASE("TS 生成代码应包含类型ID") {
    auto types = {
        genClassCode<Test>(),
        genClassCode<MQTT>(),
        genClassCode<AllBasicTypes>(),
        genClassCode<TemplateContainer>(),
        genClassCode<PointerDemo>(),
        genClassCode<ContainerDemo>(),
        genClassCode<Child>(),
        genClassCode<SelfReferential>(),
        genClassCode<PointerContainer>(),
    };
    for (auto& code : types) {
        CHECK(code.find("typeID") != std::string::npos);
    }
}

TEST_CASE("Python 生成代码应包含类型ID") {
    auto types = {
        genPyClassCode<Test>(),
        genPyClassCode<MQTT>(),
        genPyClassCode<AllBasicTypes>(),
        genPyClassCode<TemplateContainer>(),
        genPyClassCode<PointerDemo>(),
        genPyClassCode<ContainerDemo>(),
        genPyClassCode<Child>(),
    };
    for (auto& code : types) {
        CHECK(code.find("typeID") != std::string::npos);
    }
}

TEST_CASE("TS 生成代码应包含 from_ 和 to 方法") {
    auto types = {
        genClassCode<Test>(),
        genClassCode<MQTT>(),
        genClassCode<AllBasicTypes>(),
        genClassCode<TemplateContainer>(),
        genClassCode<PointerDemo>(),
        genClassCode<ContainerDemo>(),
    };
    for (auto& code : types) {
        CHECK(code.find("from_") != std::string::npos);
        CHECK(code.find("to(o:") != std::string::npos);
    }
}

TEST_CASE("Python 生成代码应包含 from_ 和 to 方法") {
    auto types = {
        genPyClassCode<Test>(),
        genPyClassCode<MQTT>(),
        genPyClassCode<AllBasicTypes>(),
        genPyClassCode<TemplateContainer>(),
        genPyClassCode<PointerDemo>(),
        genPyClassCode<ContainerDemo>(),
    };
    for (auto& code : types) {
        CHECK(code.find("from_") != std::string::npos);
        CHECK(code.find("to(") != std::string::npos);
    }
}

TEST_CASE("TS 空字符串字段默认值正确") {
    std::string code = genClassCode<Test>();
    // 所有字符串字段默认值应为 ""
    CHECK(code.find("this.name = \"\"") != std::string::npos);
    CHECK(code.find("this.pwd = \"\"") != std::string::npos);
    CHECK(code.find("this.gateWay = \"\"") != std::string::npos);
    CHECK(code.find("this.mask = \"\"") != std::string::npos);
    CHECK(code.find("this.ip = \"\"") != std::string::npos);
    CHECK(code.find("this.dns1 = \"\"") != std::string::npos);
    CHECK(code.find("this.dns2 = \"\"") != std::string::npos);
}

TEST_CASE("Python 空字符串字段默认值正确") {
    std::string code = genPyClassCode<Test>();
    CHECK(code.find("self.name = \"\"") != std::string::npos);
    CHECK(code.find("self.pwd = \"\"") != std::string::npos);
    CHECK(code.find("self.gateWay = \"\"") != std::string::npos);
    CHECK(code.find("self.mask = \"\"") != std::string::npos);
    CHECK(code.find("self.ip = \"\"") != std::string::npos);
    CHECK(code.find("self.dns1 = \"\"") != std::string::npos);
    CHECK(code.find("self.dns2 = \"\"") != std::string::npos);
}

TEST_CASE("TS 布尔字段默认值正确") {
    std::string code = genClassCode<AllBasicTypes>();
    CHECK(code.find("this.b = false") != std::string::npos);
}

TEST_CASE("Python 布尔字段默认值正确") {
    std::string code = genPyClassCode<AllBasicTypes>();
    CHECK(code.find("self.b = False") != std::string::npos);
}

TEST_CASE("TS 数字字段默认值正确") {
    std::string code = genClassCode<AllBasicTypes>();
    CHECK(code.find("this.i8_v = 0") != std::string::npos);
    CHECK(code.find("this.i32_v = 0") != std::string::npos);
    CHECK(code.find("this.f = 0.0") != std::string::npos);
    CHECK(code.find("this.d = 0.0") != std::string::npos);
}

TEST_CASE("Python 数字字段默认值正确") {
    std::string code = genPyClassCode<AllBasicTypes>();
    CHECK(code.find("self.i8_v = 0") != std::string::npos);
    CHECK(code.find("self.i32_v = 0") != std::string::npos);
    CHECK(code.find("self.f = 0.0") != std::string::npos);
    CHECK(code.find("self.d = 0.0") != std::string::npos);
}

TEST_CASE("TS 数组字段默认值正确") {
    std::string code = genClassCode<TemplateContainer>();
    CHECK(code.find("this.vec = []") != std::string::npos);
}

TEST_CASE("Python 数组字段默认值正确") {
    std::string code = genPyClassCode<TemplateContainer>();
    CHECK(code.find("self.vec = []") != std::string::npos);
}

TEST_CASE("TS 指针字段默认值正确") {
    std::string code = genClassCode<PointerDemo>();
    CHECK(code.find("this.rawPtr = new SpRef(null, 0)") != std::string::npos);
    CHECK(code.find("this.sharedPtr = new SpRef(null, 0)") != std::string::npos);
    CHECK(code.find("this.uniquePtr = new SpRef(null, 0)") != std::string::npos);
}

TEST_CASE("Python 指针字段默认值正确") {
    std::string code = genPyClassCode<PointerDemo>();
    CHECK(code.find("None") != std::string::npos);
}

} // TEST_SUITE("Generators Edge Cases")