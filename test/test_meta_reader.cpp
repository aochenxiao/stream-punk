#include "test_common.hpp"
#include "meta-reader.hpp"
#include "meta-reader-py.hpp"
#include "meta-reader-java.hpp"
#include "meta-reader-go.hpp"
#include "meta-reader-rust.hpp"
#include "meta-reader-kotlin.hpp"
#include "stream-punk/MetaData.hpp"
#include <span>

using namespace sp_meta;

// 辅助：构建 TypeDesc
using TD = std::vector<SpToken>;

// 辅助：从 TypeMeta 构建 typeMap
static std::map<uint32_t, const TypeMeta*> makeTypeMap(const std::vector<TypeMeta>& types) {
    std::map<uint32_t, const TypeMeta*> m;
    for (auto& t : types) {
        m[t.typeID] = &t;
    }
    return m;
}

static TypeMeta makeTestType(uint32_t id, const std::string& name) {
    TypeMeta tm;
    tm.typeID = id;
    tm.className = name;
    tm.baseName = "Base";
    return tm;
}

TEST_SUITE("MetaReader 基本类型") {

TEST_CASE("Python interpret 基本类型") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::u8) };
    auto info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "int");
    CHECK(info.deserializeCode == "i.read_u8()");
    CHECK(info.serializeCode == "o.write_u8({{_}})");

    desc = { static_cast<SpToken>(E_type::f64) };
    info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "float");
    CHECK(info.deserializeCode == "i.read_f64()");

    desc = { static_cast<SpToken>(E_type::bl) };
    info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "bool");
    CHECK(info.deserializeCode == "i.read_bl()");

    desc = { static_cast<SpToken>(E_type::string) };
    info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "str");
    CHECK(info.deserializeCode == "i.read_string()");
}

TEST_CASE("TS interpret 基本类型") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::u8) };
    auto info = interpretTsTypeDesc(desc, emptyMap);
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readU8()");

    desc = { static_cast<SpToken>(E_type::f64) };
    info = interpretTsTypeDesc(desc, emptyMap);
    CHECK(info.tname == "number");
    CHECK(info.deserializeCode == "i.readF64()");

    desc = { static_cast<SpToken>(E_type::bl) };
    info = interpretTsTypeDesc(desc, emptyMap);
    CHECK(info.tname == "boolean");
    CHECK(info.deserializeCode == "i.readBl()");

    desc = { static_cast<SpToken>(E_type::string) };
    info = interpretTsTypeDesc(desc, emptyMap);
    CHECK(info.tname == "string");
    CHECK(info.deserializeCode == "i.readString()");
}

TEST_CASE("Java interpret 基本类型") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::u8) };
    auto info = interpretJavaTypeDesc(desc, emptyMap);
    CHECK(info.tname == "int");
    CHECK(info.deserializeCode == "i.read_u8()");

    desc = { static_cast<SpToken>(E_type::string) };
    info = interpretJavaTypeDesc(desc, emptyMap);
    CHECK(info.tname == "String");
    CHECK(info.deserializeCode == "i.read_string()");
}

TEST_CASE("Go interpret 基本类型") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::u8) };
    auto info = interpretGoTypeDesc(desc, emptyMap);
    CHECK(info.tname == "uint8");
    CHECK(info.deserializeCode == "i.ReadU8()");

    desc = { static_cast<SpToken>(E_type::string) };
    info = interpretGoTypeDesc(desc, emptyMap);
    CHECK(info.tname == "string");
    CHECK(info.deserializeCode == "i.ReadString()");
}

TEST_CASE("Rust interpret 基本类型") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::u8) };
    auto info = interpretRustTypeDesc(desc, emptyMap);
    CHECK(info.tname == "u8");
    CHECK(info.deserializeCode == "i.read_u8()");

    desc = { static_cast<SpToken>(E_type::string) };
    info = interpretRustTypeDesc(desc, emptyMap);
    CHECK(info.tname == "String");
    CHECK(info.deserializeCode == "i.read_string()");
}

TEST_CASE("Kotlin interpret 基本类型") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::u8) };
    auto info = interpretKotlinTypeDesc(desc, emptyMap);
    CHECK(info.tname == "Int");
    CHECK(info.deserializeCode == "i.read_u8()");

    desc = { static_cast<SpToken>(E_type::string) };
    info = interpretKotlinTypeDesc(desc, emptyMap);
    CHECK(info.tname == "String");
    CHECK(info.deserializeCode == "i.read_string()");
}

} // TEST_SUITE "MetaReader 基本类型"

TEST_SUITE("MetaReader 容器类型") {

TEST_CASE("Python vector<int>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32) };
    auto info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "list");
    CHECK(info.deserializeCode == "i.read_Array(lambda: i.read_i32())");
    CHECK(info.serializeCode == "o.write_Array({{_}}, lambda v: o.write_i32(v))");
}

TEST_CASE("Python map<string, f64>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::f64) };
    auto info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "dict");
    CHECK(info.deserializeCode == "i.read_map(lambda: i.read_string(), lambda: i.read_f64())");
    CHECK(info.serializeCode == "o.write_map({{_}}, lambda k: o.write_string(k), lambda v: o.write_f64(v))");
}

TEST_CASE("Python optional<i32>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::i32) };
    auto info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "int");
    CHECK(info.ivalue == "None");
    CHECK(info.deserializeCode == "i.read_optional(lambda: i.read_i32())");
}

TEST_CASE("Python set<string>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::set), static_cast<SpToken>(E_type::string) };
    auto info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "set");
    CHECK(info.deserializeCode == "i.read_set(lambda: i.read_string())");
}

TEST_CASE("TS vector<i32>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32) };
    auto info = interpretTsTypeDesc(desc, emptyMap);
    CHECK(info.tname == "Array<number>");
    CHECK(info.deserializeCode == "i.readArray(() => i.readI32())");
}

TEST_CASE("TS map<string, f64>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::f64) };
    auto info = interpretTsTypeDesc(desc, emptyMap);
    CHECK(info.tname == "Map<string, number>");
    CHECK(info.deserializeCode == "i.readMap(() => i.readString(), () => i.readF64())");
}

TEST_CASE("TS optional<i32>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::i32) };
    auto info = interpretTsTypeDesc(desc, emptyMap);
    CHECK(info.ivalue == "null");
    CHECK(info.deserializeCode == "i.readOptional(() => i.readI32())");
}

TEST_CASE("Java vector<i32>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32) };
    auto info = interpretJavaTypeDesc(desc, emptyMap);
    CHECK(info.tname == "ArrayList<Integer>");
    CHECK(info.deserializeCode == "i.read_Array(() -> i.read_i32())");
}

TEST_CASE("Java map<string, f64>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::f64) };
    auto info = interpretJavaTypeDesc(desc, emptyMap);
    CHECK(info.tname == "HashMap<String, Double>");
    CHECK(info.deserializeCode == "i.read_map(() -> i.read_string(), () -> i.read_f64())");
}

TEST_CASE("Go vector<i32>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32) };
    auto info = interpretGoTypeDesc(desc, emptyMap);
    CHECK(info.tname == "[]int32");
}

TEST_CASE("Go map<string, f64>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::f64) };
    auto info = interpretGoTypeDesc(desc, emptyMap);
    CHECK(info.tname == "map[string]float64");
}

TEST_CASE("Rust vector<i32>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32) };
    auto info = interpretRustTypeDesc(desc, emptyMap);
    CHECK(info.tname == "Vec<i32>");
}

TEST_CASE("Kotlin vector<i32>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32) };
    auto info = interpretKotlinTypeDesc(desc, emptyMap);
    CHECK(info.tname == "ArrayList<Int>");
}

TEST_CASE("Kotlin map<string, f64>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::f64) };
    auto info = interpretKotlinTypeDesc(desc, emptyMap);
    CHECK(info.tname == "HashMap<String, Double>");
}

} // TEST_SUITE "MetaReader 容器类型"

TEST_SUITE("MetaReader 指针类型") {

TEST_CASE("Python Sptr<custom>") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::Test) };
    auto info = interpretPyTypeDesc(desc, typeMap);
    CHECK(info.tname == "SpRef");
    CHECK(info.deserializeCode == "i.read_ptr_with_typeID()");
    CHECK(info.serializeCode == "o.write_ptr_with_typeID({{_}}.value)");
}

TEST_CASE("Python Sptr<int>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::i32) };
    auto info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "SpRef");
    CHECK(info.deserializeCode == "i.read_ptr(lambda: i.read_i32())");
}

TEST_CASE("TS Sptr<custom>") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::Test) };
    auto info = interpretTsTypeDesc(desc, typeMap);
    CHECK(info.tname == "SpRef<Test | null>");
    CHECK(info.deserializeCode == "i.readPtrWithTypeID()");
    CHECK(info.serializeCode == "o.writePtrWithTypeID({{_}}.value)");
}

TEST_CASE("Java Sptr<custom>") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::Test) };
    auto info = interpretJavaTypeDesc(desc, typeMap);
    CHECK(info.tname == "SpRef<Base>");
    CHECK(info.deserializeCode == "i.read_ptr_with_typeID()");
}

TEST_CASE("Go Sptr<custom>") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::Test) };
    auto info = interpretGoTypeDesc(desc, typeMap);
    CHECK(info.tname == "SpRef");
    CHECK(info.deserializeCode == "i.ReadPtrWithTypeID()");
}

TEST_CASE("Rust Sptr<custom>") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::Test) };
    auto info = interpretRustTypeDesc(desc, typeMap);
    CHECK(info.tname == "SpRef<Arc<dyn SpBase>>");
    CHECK(info.deserializeCode == "i.read_ptr_with_typeID()");
}

TEST_CASE("Kotlin Sptr<custom>") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::Test) };
    auto info = interpretKotlinTypeDesc(desc, typeMap);
    CHECK(info.tname == "SpRef<Base?>");
    CHECK(info.deserializeCode == "i.read_ptr_with_typeID()");
}

} // TEST_SUITE "MetaReader 指针类型"

TEST_SUITE("MetaReader Tuple 类型") {

TEST_CASE("Python tuple<f64, string, bl>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::tuple),
        static_cast<SpToken>(E_type::f64),
        static_cast<SpToken>(E_type::string),
        static_cast<SpToken>(E_type::bl),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretPyTypeDesc(desc, emptyMap);
    CHECK(info.tname == "tuple");
    CHECK(info.ivalue == "()");
    CHECK(info.deserializeCode == "(i.read_f64(),i.read_string(),i.read_bl())");
    CHECK(info.serializeCode == "(o.write_f64({{_}}[0]),o.write_string({{_}}[1]),o.write_bl({{_}}[2]))");
}

TEST_CASE("TS tuple<f64, string, bl>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::tuple),
        static_cast<SpToken>(E_type::f64),
        static_cast<SpToken>(E_type::string),
        static_cast<SpToken>(E_type::bl),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretTsTypeDesc(desc, emptyMap);
    CHECK(info.tname == "[number, string, boolean]");
    CHECK(info.ivalue == "[0.0, \"\", false]");
    CHECK(info.deserializeCode == "[i.readF64(), i.readString(), i.readBl()]");
    CHECK(info.serializeCode == "o.writeF64({{_}}[0]); o.writeString({{_}}[1]); o.writeBl({{_}}[2]); ");
}

TEST_CASE("Java tuple<f64, string, bl>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::tuple),
        static_cast<SpToken>(E_type::f64),
        static_cast<SpToken>(E_type::string),
        static_cast<SpToken>(E_type::bl),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretJavaTypeDesc(desc, emptyMap);
    CHECK(info.tname == "Object[]");
    CHECK(info.deserializeCode == "new Object[]{i.read_f64(), i.read_string(), i.read_bl()}");
}

TEST_CASE("Go tuple<f64, string, bl>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::tuple),
        static_cast<SpToken>(E_type::f64),
        static_cast<SpToken>(E_type::string),
        static_cast<SpToken>(E_type::bl),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretGoTypeDesc(desc, emptyMap);
    CHECK(info.tname == "[]interface{}");
    CHECK(info.ivalue == "nil");
}

TEST_CASE("Rust tuple<f64, string, bl>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::tuple),
        static_cast<SpToken>(E_type::f64),
        static_cast<SpToken>(E_type::string),
        static_cast<SpToken>(E_type::bl),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretRustTypeDesc(desc, emptyMap);
    CHECK(info.tname == "(f64, String, bool)");
    CHECK(info.deserializeCode == "(i.read_f64(), i.read_string(), i.read_bl())");
}

TEST_CASE("Kotlin tuple<f64, string, bl>") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::tuple),
        static_cast<SpToken>(E_type::f64),
        static_cast<SpToken>(E_type::string),
        static_cast<SpToken>(E_type::bl),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretKotlinTypeDesc(desc, emptyMap);
    CHECK(info.tname == "Array<Any?>?");
    CHECK(info.deserializeCode == "null");
}

} // TEST_SUITE "MetaReader Tuple 类型"

TEST_SUITE("MetaReader Variant 类型") {

TEST_CASE("Python variant<i32, string, Sptr<Test>>") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::variant),
        static_cast<SpToken>(E_type::i32),
        static_cast<SpToken>(E_type::string),
        static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::Test),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretPyTypeDesc(desc, typeMap);
    CHECK(info.tname == "SpVariant");
    CHECK(info.ivalue == "SpVariant()");
    CHECK(info.deserializeCode == "i.read_variant([lambda: i.read_i32(),lambda: i.read_string(),lambda: i.read_ptr_with_typeID()])");
    CHECK(info.serializeCode == "o.write_variant({{_}}.value, {{_}}.type_index, [lambda v: o.write_i32(v),lambda v: o.write_string(v),lambda v: o.write_ptr_with_typeID(v.value)])");
}

TEST_CASE("TS variant<i32, string, Sptr<Test>>") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::variant),
        static_cast<SpToken>(E_type::i32),
        static_cast<SpToken>(E_type::string),
        static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::Test),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretTsTypeDesc(desc, typeMap);
    CHECK(info.tname == "SpVariant<[number | string | SpRef<Test | null>]>");
    CHECK(info.ivalue == "new SpVariant(0, 0)");
    CHECK(info.deserializeCode == "i.readVariant([() => i.readI32(), () => i.readString(), () => i.readPtrWithTypeID()])");
    CHECK(info.serializeCode == "o.writeVariant({{_}}.value, {{_}}.typeIndex, [(v: any) => o.writeI32(v), (v: any) => o.writeString(v), (v: any) => o.writePtrWithTypeID(v.value)])");
}

TEST_CASE("Java variant") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::variant),
        static_cast<SpToken>(E_type::i32),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretJavaTypeDesc(desc, emptyMap);
    CHECK(info.tname == "Object");
    CHECK(info.deserializeCode == "null");
}

TEST_CASE("Go variant") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::variant),
        static_cast<SpToken>(E_type::i32),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretGoTypeDesc(desc, emptyMap);
    CHECK(info.tname == "interface{}");
}

TEST_CASE("Rust variant") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::variant),
        static_cast<SpToken>(E_type::i32),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretRustTypeDesc(desc, emptyMap);
    CHECK(info.tname == "SpVariant");
}

TEST_CASE("Kotlin variant") {
    std::map<uint32_t, const TypeMeta*> emptyMap;
    TD desc = { static_cast<SpToken>(E_type::variant),
        static_cast<SpToken>(E_type::i32),
        static_cast<SpToken>(E_type::ed) };
    auto info = interpretKotlinTypeDesc(desc, emptyMap);
    CHECK(info.tname == "Any?");
}

} // TEST_SUITE "MetaReader Variant 类型"

TEST_SUITE("MetaReader 自定义类型") {

TEST_CASE("Python 自定义类型解读") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::Test) };
    auto info = interpretPyTypeDesc(desc, typeMap);
    CHECK(info.tname == "Test");
    CHECK(info.deserializeCode == "Test().from_(i)");
    CHECK(info.serializeCode == "value.to(o)");
}

TEST_CASE("TS 自定义类型解读") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::Test) };
    auto info = interpretTsTypeDesc(desc, typeMap);
    CHECK(info.tname == "Test");
    CHECK(info.deserializeCode == "new Test().from(i)");
}

TEST_CASE("Java 自定义类型解读") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::Test) };
    auto info = interpretJavaTypeDesc(desc, typeMap);
    CHECK(info.tname == "Test");
    CHECK(info.deserializeCode == "new Test().from_(i)");
}

TEST_CASE("Go 自定义类型解读") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::Test) };
    auto info = interpretGoTypeDesc(desc, typeMap);
    CHECK(info.tname == "*Test");
    CHECK(info.deserializeCode == "&Test{}; {{_}}.From_(i)");
}

TEST_CASE("Rust 自定义类型解读") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::Test) };
    auto info = interpretRustTypeDesc(desc, typeMap);
    CHECK(info.tname == "Test");
    CHECK(info.deserializeCode == "Test::from_i(i)");
}

TEST_CASE("Kotlin 自定义类型解读") {
    auto types = std::vector<TypeMeta>{ makeTestType(static_cast<uint32_t>(E_type::Test), "Test") };
    auto typeMap = makeTypeMap(types);
    TD desc = { static_cast<SpToken>(E_type::Test) };
    auto info = interpretKotlinTypeDesc(desc, typeMap);
    CHECK(info.tname == "Test");
    CHECK(info.deserializeCode == "Test().from_(i)");
}

} // TEST_SUITE "MetaReader 自定义类型"

TEST_SUITE("MetaReader 基于元数据生成类代码") {

TEST_CASE("TS 从元数据生成类代码") {
    TypeMeta typeMeta;
    typeMeta.typeID = static_cast<uint32_t>(E_type::MQTT);
    typeMeta.className = "MQTT";
    typeMeta.baseName = "Base";

    MemberMeta m1;
    m1.name = "host";
    m1.typeDesc = { static_cast<SpToken>(E_type::string) };
    typeMeta.members.push_back(m1);

    MemberMeta m2;
    m2.name = "port";
    m2.typeDesc = { static_cast<SpToken>(E_type::u32) };
    typeMeta.members.push_back(m2);

    std::map<uint32_t, const TypeMeta*> typeMap;
    typeMap[typeMeta.typeID] = &typeMeta;

    std::string code = genTsClassCodeFromMeta(typeMeta, typeMap);

    CHECK(code.find("export class MQTT extends Base") != std::string::npos);
    CHECK(code.find("host: string") != std::string::npos);
    CHECK(code.find("port: number") != std::string::npos);
    CHECK(code.find("static typeID = E_StreamPunkType.MQTT") != std::string::npos);
}

TEST_CASE("Python 从元数据生成类代码") {
    TypeMeta typeMeta;
    typeMeta.typeID = static_cast<uint32_t>(E_type::MQTT);
    typeMeta.className = "MQTT";
    typeMeta.baseName = "Base";

    MemberMeta m1;
    m1.name = "host";
    m1.typeDesc = { static_cast<SpToken>(E_type::string) };
    typeMeta.members.push_back(m1);

    MemberMeta m2;
    m2.name = "port";
    m2.typeDesc = { static_cast<SpToken>(E_type::u32) };
    typeMeta.members.push_back(m2);

    std::map<uint32_t, const TypeMeta*> typeMap;
    typeMap[typeMeta.typeID] = &typeMeta;

    std::string code = genPyClassCodeFromMeta(typeMeta, typeMap);

    CHECK(code.find("class MQTT(Base):") != std::string::npos);
    CHECK(code.find("self.host") != std::string::npos);
    CHECK(code.find("self.port") != std::string::npos);
    CHECK(code.find("typeID = E_StreamPunkType.MQTT") != std::string::npos);
}

} // TEST_SUITE "MetaReader 基于元数据生成类代码"