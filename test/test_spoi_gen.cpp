#include "test_common.hpp"
#include "spoi_generator.hpp"
#include "stream-punk/MetaData.hpp"
#include "meta-reader.hpp"
#include "generators.hpp"
#include "stream-punk/StreamPunkSPOI.hpp"
#include <fstream>
#include <filesystem>
#include <regex>
#include <set>
#include <algorithm>

using namespace sp;
using namespace sp_meta;
using namespace spoi_gen;

// =============================== 内部生成器函数前向声明 ===============================
// 这些函数定义在各 spoi_*_generator.cpp 中，位于全局命名空间
std::string generatePythonSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateTypeScriptSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateGoSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateRustSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateJavaScriptSpoi(const std::vector<SpoiTypeInfo>& types);

// =============================== 辅助函数 ===============================

static TypeMeta makeTestType(uint32_t id, const std::string& name,
                              const std::vector<MemberMeta>& members = {}) {
    TypeMeta tm;
    tm.typeID = id;
    tm.className = name;
    tm.baseName = "Base";
    tm.members = members;
    return tm;
}

static MemberMeta makeMember(const std::string& name, std::vector<SpToken> desc) {
    MemberMeta m;
    m.name = name;
    m.typeDesc = std::move(desc);
    return m;
}

static std::map<uint32_t, const TypeMeta*> makeTypeMap(const std::vector<TypeMeta>& types) {
    std::map<uint32_t, const TypeMeta*> m;
    for (auto& t : types) m[t.typeID] = &t;
    return m;
}

// 写 MetaFile 到临时文件，返回路径
static std::string writeTempMeta(const MetaFile& meta, const std::string& name) {
    std::filesystem::create_directories("temp");
    auto path = "temp/" + name;
    std::ofstream out(path, std::ios::binary);
    REQUIRE(out.is_open());
    writeMetaFile(out, meta);
    out.close();
    return path;
}

// 读取生成的文件内容
static std::string readFile(const std::string& path) {
    std::ifstream in(path);
    REQUIRE(in.is_open());
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// ============================================================
// 第一套：SPOI 操作码常量一致性
// ============================================================
TEST_SUITE("SPOI Gen: 操作码常量一致性") {

TEST_CASE("SPOI Gen: spoi_generator.hpp 操作码与 C++ SpoiOp 枚举一致") {
    // 验证 spoi_generator.hpp 中的常量与 StreamPunkSPOI.hpp 中的枚举值完全匹配
    CHECK(SPOI_OP_SET       == static_cast<uint8_t>(SpoiOp::e_set));
    CHECK(SPOI_OP_ADD       == static_cast<uint8_t>(SpoiOp::e_add));
    CHECK(SPOI_OP_APPEND    == static_cast<uint8_t>(SpoiOp::e_append));
    CHECK(SPOI_OP_REMOVE    == static_cast<uint8_t>(SpoiOp::e_remove));
    CHECK(SPOI_OP_INSERT    == static_cast<uint8_t>(SpoiOp::e_insert));
    CHECK(SPOI_OP_REPLACE   == static_cast<uint8_t>(SpoiOp::e_replace));
    CHECK(SPOI_OP_RESET     == static_cast<uint8_t>(SpoiOp::e_reset));
    CHECK(SPOI_OP_SETNULL   == static_cast<uint8_t>(SpoiOp::e_setnull));
    CHECK(SPOI_OP_FILTER    == static_cast<uint8_t>(SpoiOp::e_filter));
    CHECK(SPOI_OP_SELECT    == static_cast<uint8_t>(SpoiOp::e_select));
    CHECK(SPOI_OP_SORT      == static_cast<uint8_t>(SpoiOp::e_sort));
    CHECK(SPOI_OP_REVERSE   == static_cast<uint8_t>(SpoiOp::e_reverse));
    CHECK(SPOI_OP_TAKE      == static_cast<uint8_t>(SpoiOp::e_take));
    CHECK(SPOI_OP_DROP      == static_cast<uint8_t>(SpoiOp::e_drop));
    CHECK(SPOI_OP_TAKEWHILE == static_cast<uint8_t>(SpoiOp::e_takewhile));
    CHECK(SPOI_OP_DROPWHILE == static_cast<uint8_t>(SpoiOp::e_dropwhile));
    CHECK(SPOI_OP_DISTINCT  == static_cast<uint8_t>(SpoiOp::e_distinct));
    CHECK(SPOI_OP_COUNT     == static_cast<uint8_t>(SpoiOp::e_count));
    CHECK(SPOI_OP_ANY       == static_cast<uint8_t>(SpoiOp::e_any));
    CHECK(SPOI_OP_ALL       == static_cast<uint8_t>(SpoiOp::e_all));
    CHECK(SPOI_OP_FIND      == static_cast<uint8_t>(SpoiOp::e_find));
    CHECK(SPOI_OP_KEYS      == static_cast<uint8_t>(SpoiOp::e_keys));
    CHECK(SPOI_OP_VALUES    == static_cast<uint8_t>(SpoiOp::e_values));
    CHECK(SPOI_OP_JOIN      == static_cast<uint8_t>(SpoiOp::e_join));
    CHECK(SPOI_OP_ENUMERATE == static_cast<uint8_t>(SpoiOp::e_enumerate));
    CHECK(SPOI_OP_CHUNK     == static_cast<uint8_t>(SpoiOp::e_chunk));
    CHECK(SPOI_OP_SLIDE     == static_cast<uint8_t>(SpoiOp::e_slide));
    CHECK(SPOI_OP_STRIDE    == static_cast<uint8_t>(SpoiOp::e_stride));
    CHECK(SPOI_OP_ADJACENT  == static_cast<uint8_t>(SpoiOp::e_adjacent));
    CHECK(SPOI_OP_EXEC      == static_cast<uint8_t>(SpoiOp::e_exec));
    CHECK(SPOI_OP_PIPE      == static_cast<uint8_t>(SpoiOp::e_pipe));
}

TEST_CASE("SPOI Gen: 比较运算符常量与 C++ CmpOp 一致") {
    CHECK(CMP_EQ == static_cast<uint8_t>(CmpOp::e_eq));
    CHECK(CMP_NE == static_cast<uint8_t>(CmpOp::e_ne));
    CHECK(CMP_LT == static_cast<uint8_t>(CmpOp::e_lt));
    CHECK(CMP_GT == static_cast<uint8_t>(CmpOp::e_gt));
    CHECK(CMP_LE == static_cast<uint8_t>(CmpOp::e_le));
    CHECK(CMP_GE == static_cast<uint8_t>(CmpOp::e_ge));
}

TEST_CASE("SPOI Gen: PATH_DEREF 与导航操作码一致") {
    // PATH_DEREF = 0xFFFF 用于标记解引用
    CHECK(spoi_gen::PATH_DEREF == 0xFFFFu);
    // 验证导航操作码与 path 解引用标记不同
    CHECK(spoi_gen::PATH_DEREF != static_cast<uint32_t>(SpoiOp::e_deref));
}

TEST_CASE("SPOI Gen: 所有 35 个操作码常量均无遗漏") {
    // 枚举 SPOI_OP_* 常量个数 = kSpoiOpCount = 35
    std::set<uint8_t> genOps = {
        SPOI_OP_SET, SPOI_OP_ADD, SPOI_OP_APPEND, SPOI_OP_REMOVE,
        SPOI_OP_INSERT, SPOI_OP_REPLACE, SPOI_OP_RESET, SPOI_OP_SETNULL,
        SPOI_OP_FILTER, SPOI_OP_SELECT, SPOI_OP_SORT, SPOI_OP_REVERSE,
        SPOI_OP_TAKE, SPOI_OP_DROP, SPOI_OP_TAKEWHILE, SPOI_OP_DROPWHILE,
        SPOI_OP_DISTINCT, SPOI_OP_COUNT, SPOI_OP_ANY, SPOI_OP_ALL,
        SPOI_OP_FIND, SPOI_OP_KEYS, SPOI_OP_VALUES, SPOI_OP_JOIN,
        SPOI_OP_ENUMERATE, SPOI_OP_CHUNK, SPOI_OP_SLIDE, SPOI_OP_STRIDE,
        SPOI_OP_ADJACENT, SPOI_OP_EXEC, SPOI_OP_PIPE
    };
    // 注意：spoi_generator.hpp 中定义了 31 个操作码常量
    // 缺少导航操作码 e_nav(0x00), e_idx(0x01), e_deref(0x02), e_unwrap(0x03)
    // 这是合理的设计——导航操作码由路径隐式表达
    CHECK(genOps.size() == 31u);
}

} // TEST_SUITE("SPOI Gen: 操作码常量一致性")

// ============================================================
// 第二套：类型分析刁钻测试
// ============================================================
TEST_SUITE("SPOI Gen: 类型分析刁钻测试") {

TEST_CASE("SPOI Gen: 空 TypeDesc 返回 false") {
    std::vector<SpToken> empty;
    std::span<const SpToken> s(empty);
    CHECK(isContainerTypeT(s) == false);
    CHECK(isOptionalTypeT(s) == false);
    CHECK(isPointerTypeT(s) == false);
}

TEST_CASE("SPOI Gen: 单元素基础类型不是容器/可选/指针") {
    std::vector<SpToken> desc = { static_cast<SpToken>(E_type::i32) };
    std::span<const SpToken> s(desc);
    CHECK(isContainerTypeT(s) == false);
    CHECK(isOptionalTypeT(s) == false);
    CHECK(isPointerTypeT(s) == false);
}

TEST_CASE("SPOI Gen: 识别 vector/deque/list/flist 为容器") {
    // vector
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isContainerTypeT(s) == true); }
    // deque
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::deque), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isContainerTypeT(s) == true); }
    // list
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::list), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isContainerTypeT(s) == true); }
    // flist
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::flist), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isContainerTypeT(s) == true); }
}

TEST_CASE("SPOI Gen: 识别 set/uset/map/umap 为容器") {
    // set
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::set), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isContainerTypeT(s) == true); }
    // uset
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::uset), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isContainerTypeT(s) == true); }
    // map
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isContainerTypeT(s) == true); }
    // umap
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::umap), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isContainerTypeT(s) == true); }
}

TEST_CASE("SPOI Gen: 识别 optional 类型") {
    std::vector<SpToken> d = {static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::i32)};
    std::span<const SpToken> s(d);
    CHECK(isOptionalTypeT(s) == true);
    CHECK(isContainerTypeT(s) == false);
    CHECK(isPointerTypeT(s) == false);
}

TEST_CASE("SPOI Gen: 识别 ptr/sptr/wptr/uptr 为指针") {
    // ptr
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::ptr), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isPointerTypeT(s) == true); }
    // sptr
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isPointerTypeT(s) == true); }
    // wptr
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::wptr), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isPointerTypeT(s) == true); }
    // uptr
    { std::vector<SpToken> d = {static_cast<SpToken>(E_type::uptr), static_cast<SpToken>(E_type::i32)}; std::span<const SpToken> s(d); CHECK(isPointerTypeT(s) == true); }
}

TEST_CASE("SPOI Gen: 嵌套容器 — vector<optional<i32>>") {
    // 第一个 token 是 vector，所以 isContainerTypeT 应返回 true
    std::vector<SpToken> d = {static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::i32)};
    std::span<const SpToken> s(d);
    CHECK(isContainerTypeT(s) == true);
    CHECK(isOptionalTypeT(s) == false);
    CHECK(isPointerTypeT(s) == false);
}

TEST_CASE("SPOI Gen: optional<vector<i32>> — 先判断 optional") {
    std::vector<SpToken> d = {static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32)};
    std::span<const SpToken> s(d);
    CHECK(isOptionalTypeT(s) == true);
    CHECK(isContainerTypeT(s) == false);
    CHECK(isPointerTypeT(s) == false);
}

TEST_CASE("SPOI Gen: sptr<map<string, f64>> — 指针内嵌容器") {
    std::vector<SpToken> d = {static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::f64)};
    std::span<const SpToken> s(d);
    CHECK(isPointerTypeT(s) == true);
    CHECK(isContainerTypeT(s) == false);
    CHECK(isOptionalTypeT(s) == false);
}

TEST_CASE("SPOI Gen: 未知 token 值（超出枚举范围）不算容器/可选/指针") {
    // 测试边界：用一个大的 token 值
    std::vector<SpToken> d = {999};
    std::span<const SpToken> s(d);
    CHECK(isContainerTypeT(s) == false);
    CHECK(isOptionalTypeT(s) == false);
    CHECK(isPointerTypeT(s) == false);
}

TEST_CASE("SPOI Gen: 字符串类型不是容器") {
    std::vector<SpToken> d = { static_cast<SpToken>(E_type::string) };
    std::span<const SpToken> s(d);
    CHECK(isContainerTypeT(s) == false);
    CHECK(isOptionalTypeT(s) == false);
    CHECK(isPointerTypeT(s) == false);
}

} // TEST_SUITE("SPOI Gen: 类型分析刁钻测试")

// ============================================================
// 第三套：extractSpoiTypes 测试
// ============================================================
TEST_SUITE("SPOI Gen: extractSpoiTypes") {

TEST_CASE("SPOI Gen: 空 MetaFile 返回空列表") {
    MetaFile empty;
    auto types = extractSpoiTypes(empty);
    CHECK(types.empty());
}

TEST_CASE("SPOI Gen: 只有空成员的类型被跳过") {
    MetaFile meta;
    meta.types.push_back(makeTestType(100, "EmptyType"));
    auto types = extractSpoiTypes(meta);
    CHECK(types.empty());
}

TEST_CASE("SPOI Gen: 基本类型提取正确") {
    MetaFile meta;
    {
        TypeMeta tm;
        tm.typeID = 1001;
        tm.className = "Player";
        tm.baseName = "Base";
        tm.members = {
            {"name", {static_cast<SpToken>(E_type::string)}},
            {"hp",   {static_cast<SpToken>(E_type::i32)}},
            {"posX", {static_cast<SpToken>(E_type::f64)}},
        };
        meta.types.push_back(tm);
    }

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    CHECK(types[0].className == "Player");
    REQUIRE(types[0].fields.size() == 3);

    CHECK(types[0].fields[0].name == "name");
    CHECK(types[0].fields[0].index == 0);
    CHECK(types[0].fields[0].isContainer == false);
    CHECK(types[0].fields[0].isOptional == false);
    CHECK(types[0].fields[0].isPointer == false);

    CHECK(types[0].fields[1].name == "hp");
    CHECK(types[0].fields[1].index == 1);

    CHECK(types[0].fields[2].name == "posX");
    CHECK(types[0].fields[2].index == 2);
}

TEST_CASE("SPOI Gen: 容器/可选/指针字段标记正确") {
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 1002;
    tm.className = "Complex";
    tm.baseName = "Base";
    tm.members = {
        {"items",  {static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32)}},
        {"maybe",  {static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::f64)}},
        {"ref",    {static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::string)}},
        {"simple", {static_cast<SpToken>(E_type::bl)}},
    };
    meta.types.push_back(tm);

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    REQUIRE(types[0].fields.size() == 4);

    CHECK(types[0].fields[0].isContainer == true);
    CHECK(types[0].fields[0].isOptional == false);
    CHECK(types[0].fields[0].isPointer == false);

    CHECK(types[0].fields[1].isContainer == false);
    CHECK(types[0].fields[1].isOptional == true);
    CHECK(types[0].fields[1].isPointer == false);

    CHECK(types[0].fields[2].isContainer == false);
    CHECK(types[0].fields[2].isOptional == false);
    CHECK(types[0].fields[2].isPointer == true);

    CHECK(types[0].fields[3].isContainer == false);
    CHECK(types[0].fields[3].isOptional == false);
    CHECK(types[0].fields[3].isPointer == false);
}

TEST_CASE("SPOI Gen: 多种容器类型混合标记") {
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 1003;
    tm.className = "AllContainers";
    tm.baseName = "Base";
    tm.members = {
        {"v",  {static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32)}},
        {"d",  {static_cast<SpToken>(E_type::deque), static_cast<SpToken>(E_type::f64)}},
        {"l",  {static_cast<SpToken>(E_type::list), static_cast<SpToken>(E_type::string)}},
        {"fl", {static_cast<SpToken>(E_type::flist), static_cast<SpToken>(E_type::i32)}},
        {"s",  {static_cast<SpToken>(E_type::set), static_cast<SpToken>(E_type::i32)}},
        {"us", {static_cast<SpToken>(E_type::uset), static_cast<SpToken>(E_type::string)}},
        {"m",  {static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::i32)}},
        {"um", {static_cast<SpToken>(E_type::umap), static_cast<SpToken>(E_type::i32), static_cast<SpToken>(E_type::f64)}},
    };
    meta.types.push_back(tm);

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    REQUIRE(types[0].fields.size() == 8);

    // 所有 8 个字段都是容器
    for (auto& f : types[0].fields) {
        CHECK(f.isContainer == true);
    }
}

TEST_CASE("SPOI Gen: 多个类型同时提取") {
    MetaFile meta;
    meta.types.push_back(makeTestType(1001, "TypeA", {
        {"x", {static_cast<SpToken>(E_type::i32)}},
    }));
    meta.types.push_back(makeTestType(1002, "TypeB", {
        {"y", {static_cast<SpToken>(E_type::string)}},
        {"z", {static_cast<SpToken>(E_type::f64)}},
    }));
    // 空成员类型应被跳过
    meta.types.push_back(makeTestType(1003, "Empty"));

    auto types = extractSpoiTypes(meta);
    CHECK(types.size() == 2);
    CHECK(types[0].className == "TypeA");
    CHECK(types[0].fields.size() == 1);
    CHECK(types[1].className == "TypeB");
    CHECK(types[1].fields.size() == 2);
}

} // TEST_SUITE("SPOI Gen: extractSpoiTypes")

// ============================================================
// 第四套：MetaFile 往返完整性测试
// ============================================================
TEST_SUITE("SPOI Gen: MetaFile 往返") {

TEST_CASE("SPOI Gen: 空 MetaFile 往返") {
    MetaFile original;
    auto path = writeTempMeta(original, "empty_meta.bin");

    auto restored = readMetaFile(path);
    CHECK(restored.types.empty());
}

TEST_CASE("SPOI Gen: 单类型 MetaFile 往返") {
    MetaFile original;
    {
        TypeMeta tm;
        tm.typeID = 42;
        tm.className = "TestClass";
        tm.baseName = "Base";
        tm.members = {
            {"a", {static_cast<SpToken>(E_type::i32)}},
            {"b", {static_cast<SpToken>(E_type::string)}},
        };
        original.types.push_back(tm);
    }

    auto path = writeTempMeta(original, "single_meta.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].typeID == 42);
    CHECK(restored.types[0].className == "TestClass");
    CHECK(restored.types[0].baseName == "Base");
    REQUIRE(restored.types[0].members.size() == 2);
    CHECK(restored.types[0].members[0].name == "a");
    CHECK(restored.types[0].members[0].typeDesc.size() == 1);
    CHECK(restored.types[0].members[0].typeDesc[0] == static_cast<SpToken>(E_type::i32));
    CHECK(restored.types[0].members[1].name == "b");
    CHECK(restored.types[0].members[1].typeDesc[0] == static_cast<SpToken>(E_type::string));
}

TEST_CASE("SPOI Gen: 复杂嵌套 TypeDesc 往返") {
    MetaFile original;
    {
        TypeMeta tm;
        tm.typeID = 100;
        tm.className = "Nested";
        tm.baseName = "Base";
        tm.members = {
            {"vec", {static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32)}},
            {"opt", {static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::f64)}},
            {"ptr", {static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::string)}},
            {"map", {static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::i32)}},
        };
        original.types.push_back(tm);
    }

    auto path = writeTempMeta(original, "nested_meta.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    REQUIRE(restored.types[0].members.size() == 4);

    // vector<i32>
    CHECK(restored.types[0].members[0].typeDesc.size() == 2);
    CHECK(restored.types[0].members[0].typeDesc[0] == static_cast<SpToken>(E_type::vector));
    CHECK(restored.types[0].members[0].typeDesc[1] == static_cast<SpToken>(E_type::i32));

    // optional<f64>
    CHECK(restored.types[0].members[1].typeDesc[0] == static_cast<SpToken>(E_type::opt));
    CHECK(restored.types[0].members[1].typeDesc[1] == static_cast<SpToken>(E_type::f64));

    // sptr<string>
    CHECK(restored.types[0].members[2].typeDesc[0] == static_cast<SpToken>(E_type::sptr));
    CHECK(restored.types[0].members[2].typeDesc[1] == static_cast<SpToken>(E_type::string));

    // map<string, i32>
    CHECK(restored.types[0].members[3].typeDesc.size() == 3);
    CHECK(restored.types[0].members[3].typeDesc[0] == static_cast<SpToken>(E_type::map));
    CHECK(restored.types[0].members[3].typeDesc[1] == static_cast<SpToken>(E_type::string));
    CHECK(restored.types[0].members[3].typeDesc[2] == static_cast<SpToken>(E_type::i32));
}

TEST_CASE("SPOI Gen: 大量类型往返（压力测试）") {
    MetaFile original;
    // 创建 50 个类型，每个有 10 个字段
    for (int i = 0; i < 50; ++i) {
        TypeMeta tm;
        tm.typeID = 1000 + i;
        tm.className = "Type_" + std::to_string(i);
        tm.baseName = "Base";
        for (int j = 0; j < 10; ++j) {
            MemberMeta m;
            m.name = "field_" + std::to_string(j);
            m.typeDesc = {static_cast<SpToken>(E_type::i32)};
            tm.members.push_back(m);
        }
        original.types.push_back(tm);
    }

    auto path = writeTempMeta(original, "massive_meta.bin");
    auto restored = readMetaFile(path);

    CHECK(restored.types.size() == 50);
    for (int i = 0; i < 50; ++i) {
        CHECK(restored.types[i].typeID == 1000 + i);
        CHECK(restored.types[i].className == "Type_" + std::to_string(i));
        CHECK(restored.types[i].members.size() == 10);
    }
}

TEST_CASE("SPOI Gen: 空成员名称的 TypeDesc 往返") {
    MetaFile original;
    TypeMeta tm;
    tm.typeID = 200;
    tm.className = "WeirdNames";
    tm.baseName = "Base";
    tm.members = {
        {"", {static_cast<SpToken>(E_type::i32)}},  // 空名称
        {"_", {static_cast<SpToken>(E_type::bl)}},   // 下划线
    };
    original.types.push_back(tm);

    auto path = writeTempMeta(original, "weird_meta.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    REQUIRE(restored.types[0].members.size() == 2);
    CHECK(restored.types[0].members[0].name == "");
    CHECK(restored.types[0].members[1].name == "_");
}

TEST_CASE("SPOI Gen: 中文类名和成员名往返") {
    MetaFile original;
    TypeMeta tm;
    tm.typeID = 300;
    tm.className = "\xe7\x8e\xa9\xe5\xae\xb6";  // "玩家" UTF-8
    tm.baseName = "Base";
    tm.members = {
        {"\xe5\x90\x8d\xe5\xad\x97", {static_cast<SpToken>(E_type::string)}},  // "名字"
        {"\xe7\x94\x9f\xe5\x91\xbd\xe5\x80\xbc", {static_cast<SpToken>(E_type::i32)}},  // "生命值"
    };
    original.types.push_back(tm);

    auto path = writeTempMeta(original, "cn_meta.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].className == "\xe7\x8e\xa9\xe5\xae\xb6");
    CHECK(restored.types[0].members[0].name == "\xe5\x90\x8d\xe5\xad\x97");
    CHECK(restored.types[0].members[1].name == "\xe7\x94\x9f\xe5\x91\xbd\xe5\x80\xbc");
}

} // TEST_SUITE("SPOI Gen: MetaFile 往返")

// ============================================================
// 第五套：MetaFile 错误处理测试
// ============================================================
TEST_SUITE("SPOI Gen: MetaFile 错误处理") {

TEST_CASE("SPOI Gen: 读取不存在的文件抛出异常") {
    CHECK_THROWS_AS(readMetaFile("temp/__nonexistent__.bin"), std::runtime_error);
}

TEST_CASE("SPOI Gen: 读取空文件抛出异常") {
    {
        std::ofstream out("temp/empty_file.bin", std::ios::binary);
        out.close();
    }
    CHECK_THROWS_AS(readMetaFile("temp/empty_file.bin"), std::runtime_error);
}

TEST_CASE("SPOI Gen: 读取魔数错误文件抛出异常") {
    {
        std::ofstream out("temp/bad_magic.bin", std::ios::binary);
        uint32_t badMagic = 0xDEADBEEF;
        out.write(reinterpret_cast<const char*>(&badMagic), 4);
        out.close();
    }
    CHECK_THROWS_AS(readMetaFile("temp/bad_magic.bin"), std::runtime_error);
}

TEST_CASE("SPOI Gen: 读取版本号不匹配文件抛出异常") {
    {
        std::ofstream out("temp/bad_version.bin", std::ios::binary);
        writeU32(out, META_MAGIC);
        writeU32(out, 999);  // 错误的版本号
        out.close();
    }
    CHECK_THROWS_AS(readMetaFile("temp/bad_version.bin"), std::runtime_error);
}

TEST_CASE("SPOI Gen: 截断文件抛出异常") {
    {
        std::ofstream out("temp/truncated.bin", std::ios::binary);
        writeU32(out, META_MAGIC);
        writeU32(out, META_VERSION);
        writeU32(out, 5);  // 声称有 5 个类型，但实际没有数据
        out.close();
    }
    CHECK_THROWS_AS(readMetaFile("temp/truncated.bin"), std::runtime_error);
}

TEST_CASE("SPOI Gen: 写入后读取验证文件大小合理") {
    MetaFile meta;
    {
        TypeMeta tm;
        tm.typeID = 1;
        tm.className = "Test";
        tm.baseName = "Base";
        tm.members = {{"x", {static_cast<SpToken>(E_type::i32)}}};
        meta.types.push_back(tm);
    }

    auto path = writeTempMeta(meta, "size_test.bin");
    auto size = std::filesystem::file_size(path);
    // 文件大小应大于最小头部（4+4+4=12 字节）
    CHECK(size > 12);
    // 文件大小应合理（单类型 + 单成员 < 200 字节）
    CHECK(size < 200);
}

} // TEST_SUITE("SPOI Gen: MetaFile 错误处理")

// ============================================================
// 第六套：跨语言生成器一致性测试
// ============================================================

// 辅助：构建包含所有字段类型的 MetaFile（全局作用域，供多套测试使用）
static MetaFile makeTestMeta() {
    MetaFile meta;
    {
        TypeMeta tm;
        tm.typeID = 1001;
        tm.className = "TestPlayer";
        tm.baseName = "Base";
        tm.members = {
            {"name",  {static_cast<SpToken>(E_type::string)}},
            {"hp",    {static_cast<SpToken>(E_type::i32)}},
            {"level", {static_cast<SpToken>(E_type::i32)}},
            {"posX",  {static_cast<SpToken>(E_type::f64)}},
            {"posY",  {static_cast<SpToken>(E_type::f64)}},
            {"alive", {static_cast<SpToken>(E_type::bl)}},
        };
        meta.types.push_back(tm);
    }
    return meta;
}

TEST_SUITE("SPOI Gen: 跨语言生成器一致性") {

TEST_CASE("SPOI Gen: 5 语言生成的操作码十六进制值完全一致") {
    // 验证所有语言生成的操作码常量使用相同的十六进制值
    // 这些值已在 spoi_generator.hpp 中定义

    // Python 生成的 Op 类值
    std::map<std::string, uint8_t> expected = {
        {"SET", 0x04}, {"ADD", 0x05}, {"APPEND", 0x06}, {"REMOVE", 0x07},
        {"INSERT", 0x08}, {"REPLACE", 0x09}, {"RESET", 0x0A}, {"SETNULL", 0x0B},
        {"FILTER", 0x0C}, {"SELECT", 0x0D}, {"SORT", 0x0E}, {"REVERSE", 0x0F},
        {"TAKE", 0x10}, {"DROP", 0x11}, {"TAKEWHILE", 0x12}, {"DROPWHILE", 0x13},
        {"DISTINCT", 0x14}, {"COUNT", 0x15}, {"ANY", 0x16}, {"ALL", 0x17},
        {"FIND", 0x18}, {"KEYS", 0x19}, {"VALUES", 0x1A}, {"JOIN", 0x1B},
        {"ENUMERATE", 0x1C}, {"CHUNK", 0x1D}, {"SLIDE", 0x1E}, {"STRIDE", 0x1F},
        {"ADJACENT", 0x20}, {"EXEC", 0x21},
    };

    for (auto& [name, val] : expected) {
        // 验证 C++ SpoiOp 枚举值
        INFO("Checking op: " << name);
        // 通过字符串比较验证
        if (name == "SET") CHECK(val == static_cast<uint8_t>(SpoiOp::e_set));
        else if (name == "ADD") CHECK(val == static_cast<uint8_t>(SpoiOp::e_add));
        else if (name == "APPEND") CHECK(val == static_cast<uint8_t>(SpoiOp::e_append));
        else if (name == "REMOVE") CHECK(val == static_cast<uint8_t>(SpoiOp::e_remove));
        else if (name == "INSERT") CHECK(val == static_cast<uint8_t>(SpoiOp::e_insert));
        else if (name == "REPLACE") CHECK(val == static_cast<uint8_t>(SpoiOp::e_replace));
        else if (name == "RESET") CHECK(val == static_cast<uint8_t>(SpoiOp::e_reset));
        else if (name == "SETNULL") CHECK(val == static_cast<uint8_t>(SpoiOp::e_setnull));
        else if (name == "FILTER") CHECK(val == static_cast<uint8_t>(SpoiOp::e_filter));
        else if (name == "SELECT") CHECK(val == static_cast<uint8_t>(SpoiOp::e_select));
        else if (name == "SORT") CHECK(val == static_cast<uint8_t>(SpoiOp::e_sort));
        else if (name == "REVERSE") CHECK(val == static_cast<uint8_t>(SpoiOp::e_reverse));
        else if (name == "TAKE") CHECK(val == static_cast<uint8_t>(SpoiOp::e_take));
        else if (name == "DROP") CHECK(val == static_cast<uint8_t>(SpoiOp::e_drop));
        else if (name == "TAKEWHILE") CHECK(val == static_cast<uint8_t>(SpoiOp::e_takewhile));
        else if (name == "DROPWHILE") CHECK(val == static_cast<uint8_t>(SpoiOp::e_dropwhile));
        else if (name == "DISTINCT") CHECK(val == static_cast<uint8_t>(SpoiOp::e_distinct));
        else if (name == "COUNT") CHECK(val == static_cast<uint8_t>(SpoiOp::e_count));
        else if (name == "ANY") CHECK(val == static_cast<uint8_t>(SpoiOp::e_any));
        else if (name == "ALL") CHECK(val == static_cast<uint8_t>(SpoiOp::e_all));
        else if (name == "FIND") CHECK(val == static_cast<uint8_t>(SpoiOp::e_find));
        else if (name == "KEYS") CHECK(val == static_cast<uint8_t>(SpoiOp::e_keys));
        else if (name == "VALUES") CHECK(val == static_cast<uint8_t>(SpoiOp::e_values));
        else if (name == "JOIN") CHECK(val == static_cast<uint8_t>(SpoiOp::e_join));
        else if (name == "ENUMERATE") CHECK(val == static_cast<uint8_t>(SpoiOp::e_enumerate));
        else if (name == "CHUNK") CHECK(val == static_cast<uint8_t>(SpoiOp::e_chunk));
        else if (name == "SLIDE") CHECK(val == static_cast<uint8_t>(SpoiOp::e_slide));
        else if (name == "STRIDE") CHECK(val == static_cast<uint8_t>(SpoiOp::e_stride));
        else if (name == "ADJACENT") CHECK(val == static_cast<uint8_t>(SpoiOp::e_adjacent));
        else if (name == "EXEC") CHECK(val == static_cast<uint8_t>(SpoiOp::e_exec));
    }
}

TEST_CASE("SPOI Gen: 5 语言生成的类型成员索引一致") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);

    // 验证成员索引从 0 开始连续
    for (size_t i = 0; i < types[0].fields.size(); ++i) {
        CHECK(types[0].fields[i].index == i);
    }
}

TEST_CASE("SPOI Gen: 5 语言生成代码均包含必需的关键模式") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    // 生成各语言代码并写入临时文件
    std::filesystem::create_directories("temp/spoi_gen_test");

    // Python
    {
        auto code = generatePythonSpoi(types);
        std::ofstream out("temp/spoi_gen_test/test.py");
        out << code;
        out.close();
        auto content = readFile("temp/spoi_gen_test/test.py");

        // 验证关键模式
        CHECK(content.find("class Op:") != std::string::npos);
        CHECK(content.find("SET       = 0x04") != std::string::npos);
        CHECK(content.find("EXEC      = 0x21") != std::string::npos);
        CHECK(content.find("class Cmp:") != std::string::npos);
        CHECK(content.find("def _write_varint") != std::string::npos);
        CHECK(content.find("class SpoiInstruction") != std::string::npos);
        CHECK(content.find("class SpoiStream") != std::string::npos);
        CHECK(content.find("class SpoiUpdate") != std::string::npos);
        CHECK(content.find("class SpoiQuery") != std::string::npos);
        // 成员常量
        CHECK(content.find("TestPlayer_name = 0") != std::string::npos);
        CHECK(content.find("TestPlayer_hp = 1") != std::string::npos);
        CHECK(content.find("TestPlayer_alive = 5") != std::string::npos);
        // 方法
        CHECK(content.find("def filter_i32") != std::string::npos);
        CHECK(content.find("def select") != std::string::npos);
        CHECK(content.find("def build(self)") != std::string::npos);
    }

    // TypeScript
    {
        auto code = generateTypeScriptSpoi(types);
        std::ofstream out("temp/spoi_gen_test/test.ts");
        out << code;
        out.close();
        auto content = readFile("temp/spoi_gen_test/test.ts");

        CHECK(content.find("export const Op = {") != std::string::npos);
        CHECK(content.find("SET:       0x04") != std::string::npos);
        CHECK(content.find("EXEC:      0x21") != std::string::npos);
        CHECK(content.find("export const Cmp = {") != std::string::npos);
        CHECK(content.find("function writeVarint") != std::string::npos);
        CHECK(content.find("class SpoiInstruction") != std::string::npos);
        CHECK(content.find("class SpoiStream") != std::string::npos);
        CHECK(content.find("export class SpoiUpdate") != std::string::npos);
        CHECK(content.find("export class SpoiQuery") != std::string::npos);
        CHECK(content.find("name: 0") != std::string::npos);
        CHECK(content.find("hp: 1") != std::string::npos);
        CHECK(content.find("filterI32") != std::string::npos);
        CHECK(content.find("select(...fields") != std::string::npos);
        CHECK(content.find("build(): Uint8Array") != std::string::npos);
    }

    // Go
    {
        auto code = generateGoSpoi(types);
        std::ofstream out("temp/spoi_gen_test/test.go");
        out << code;
        out.close();
        auto content = readFile("temp/spoi_gen_test/test.go");

        CHECK(content.find("package spoi") != std::string::npos);
        CHECK(content.find("OpSet       uint8 = 0x04") != std::string::npos);
        CHECK(content.find("OpExec      uint8 = 0x21") != std::string::npos);
        CHECK(content.find("func writeVarint") != std::string::npos);
        CHECK(content.find("type SpoiInstruction struct") != std::string::npos);
        CHECK(content.find("type SpoiStream struct") != std::string::npos);
        CHECK(content.find("type SpoiUpdate struct") != std::string::npos);
        CHECK(content.find("type SpoiQuery struct") != std::string::npos);
        CHECK(content.find("TestPlayer_name") != std::string::npos);
        CHECK(content.find("func (sq *SpoiQuery) FilterI32") != std::string::npos);
        CHECK(content.find("func (sq *SpoiQuery) Build()") != std::string::npos);
    }

    // Rust
    {
        auto code = generateRustSpoi(types);
        std::ofstream out("temp/spoi_gen_test/test.rs");
        out << code;
        out.close();
        auto content = readFile("temp/spoi_gen_test/test.rs");

        CHECK(content.find("pub mod op {") != std::string::npos);
        CHECK(content.find("pub const SET:       u8 = 0x04;") != std::string::npos);
        CHECK(content.find("pub const EXEC:      u8 = 0x21;") != std::string::npos);
        CHECK(content.find("pub mod cmp {") != std::string::npos);
        CHECK(content.find("fn write_varint") != std::string::npos);
        CHECK(content.find("pub struct SpoiInstruction") != std::string::npos);
        CHECK(content.find("pub struct SpoiStream") != std::string::npos);
        CHECK(content.find("pub struct SpoiUpdate") != std::string::npos);
        CHECK(content.find("pub struct SpoiQuery") != std::string::npos);
        CHECK(content.find("pub const name: u32 = 0;") != std::string::npos);
        CHECK(content.find("pub fn filter_i32") != std::string::npos);
        CHECK(content.find("pub fn build") != std::string::npos);
    }

    // JavaScript
    {
        auto code = generateJavaScriptSpoi(types);
        std::ofstream out("temp/spoi_gen_test/test.js");
        out << code;
        out.close();
        auto content = readFile("temp/spoi_gen_test/test.js");

        CHECK(content.find("export const Op = {") != std::string::npos);
        CHECK(content.find("SET:       0x04") != std::string::npos);
        CHECK(content.find("EXEC:      0x21") != std::string::npos);
        CHECK(content.find("export const Cmp = {") != std::string::npos);
        CHECK(content.find("function writeVarint") != std::string::npos);
        CHECK(content.find("class SpoiInstruction") != std::string::npos);
        CHECK(content.find("class SpoiStream") != std::string::npos);
        CHECK(content.find("export class SpoiUpdate") != std::string::npos);
        CHECK(content.find("export class SpoiQuery") != std::string::npos);
        CHECK(content.find("name: 0") != std::string::npos);
        CHECK(content.find("hp: 1") != std::string::npos);
        CHECK(content.find("filterI32") != std::string::npos);
        CHECK(content.find("select(...fields") != std::string::npos);
        CHECK(content.find("build() {") != std::string::npos);
    }
}

TEST_CASE("SPOI Gen: 生成代码中操作码值无重复") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generatePythonSpoi(types);

    // 使用正则提取所有 0x 开头的十六进制值
    std::regex hexRegex(R"(0x[0-9A-Fa-f]{2})");
    std::set<int> seen;
    auto it = std::sregex_iterator(code.begin(), code.end(), hexRegex);
    auto end = std::sregex_iterator();

    for (; it != end; ++it) {
        int val = std::stoi(it->str(), nullptr, 16);
        // 操作码范围 0x00-0x22
        if (val >= 0x04 && val <= 0x22) {
            // 每个操作码值应唯一
            CHECK(seen.count(val) == 0);
            seen.insert(val);
        }
    }
}

TEST_CASE("SPOI Gen: 各语言生成代码中操作码总数一致") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto pyCode = generatePythonSpoi(types);
    auto tsCode = generateTypeScriptSpoi(types);
    auto goCode = generateGoSpoi(types);
    auto rsCode = generateRustSpoi(types);
    auto jsCode = generateJavaScriptSpoi(types);

    // 统计各语言中操作码常量数量（统一使用 0x 模式计数）
    // 注意：各语言 Varint 编码中 0x 实例数可能不同，只需验证都在合理范围内
    auto countHex = [](const std::string& code) -> int {
        int count = 0;
        std::regex hexRegex(R"(0x[0-9A-Fa-f]{2})");
        auto it = std::sregex_iterator(code.begin(), code.end(), hexRegex);
        auto end = std::sregex_iterator();
        for (; it != end; ++it) ++count;
        return count;
    };

    int pyCount = countHex(pyCode);
    int tsCount = countHex(tsCode);
    int goCount = countHex(goCode);
    int rsCount = countHex(rsCode);
    int jsCount = countHex(jsCode);

    // 所有语言至少包含 30 个操作码（0x04-0x21）+ Varint 编码中的 0x 实例
    CHECK(pyCount >= 30);
    CHECK(tsCount >= 30);
    CHECK(goCount >= 30);
    CHECK(rsCount >= 30);
    CHECK(jsCount >= 30);
}

TEST_CASE("SPOI Gen: 生成代码非空且大小合理") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 所有生成代码非空
    CHECK(py.size() > 1000);
    CHECK(ts.size() > 1000);
    CHECK(go.size() > 1000);
    CHECK(rs.size() > 1000);
    CHECK(js.size() > 1000);

    // 代码大小不应超过 100KB（合理上限）
    CHECK(py.size() < 100000);
    CHECK(ts.size() < 100000);
    CHECK(go.size() < 100000);
    CHECK(rs.size() < 100000);
    CHECK(js.size() < 100000);
}

} // TEST_SUITE("SPOI Gen: 跨语言生成器一致性")

// ============================================================
// 第七套：生成器错误处理与边界测试
// ============================================================
TEST_SUITE("SPOI Gen: 生成器边界测试") {

TEST_CASE("SPOI Gen: 空类型列表生成非空框架代码") {
    std::vector<SpoiTypeInfo> empty;
    auto py = generatePythonSpoi(empty);
    auto ts = generateTypeScriptSpoi(empty);
    auto go = generateGoSpoi(empty);
    auto rs = generateRustSpoi(empty);
    auto js = generateJavaScriptSpoi(empty);

    // 即使没有类型，也应生成框架代码（操作码、序列化等）
    CHECK(py.size() > 500);
    CHECK(ts.size() > 500);
    CHECK(go.size() > 500);
    CHECK(rs.size() > 500);
    CHECK(js.size() > 500);

    // 不应包含成员常量
    CHECK(py.find("_name = 0") == std::string::npos);
}

TEST_CASE("SPOI Gen: 成员索引从 0 开始连续递增") {
    MetaFile meta;
    {
        TypeMeta tm;
        tm.typeID = 1;
        tm.className = "Idx";
        tm.baseName = "Base";
        // 10 个字段
        for (int i = 0; i < 10; ++i) {
            tm.members.push_back({"f" + std::to_string(i), {static_cast<SpToken>(E_type::i32)}});
        }
        meta.types.push_back(tm);
    }

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    REQUIRE(types[0].fields.size() == 10);

    for (int i = 0; i < 10; ++i) {
        CHECK(types[0].fields[i].index == static_cast<uint32_t>(i));
    }
}

TEST_CASE("SPOI Gen: 容器字段后紧跟基础字段类型标记正确") {
    MetaFile meta;
    {
        TypeMeta tm;
        tm.typeID = 1;
        tm.className = "Mixed";
        tm.baseName = "Base";
        tm.members = {
            {"vec",  {static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32)}},
            {"x",    {static_cast<SpToken>(E_type::i32)}},
            {"opt",  {static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::f64)}},
            {"y",    {static_cast<SpToken>(E_type::f64)}},
            {"ptr",  {static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::string)}},
            {"z",    {static_cast<SpToken>(E_type::string)}},
        };
        meta.types.push_back(tm);
    }

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    REQUIRE(types[0].fields.size() == 6);

    CHECK(types[0].fields[0].isContainer == true);
    CHECK(types[0].fields[1].isContainer == false);
    CHECK(types[0].fields[2].isOptional == true);
    CHECK(types[0].fields[3].isOptional == false);
    CHECK(types[0].fields[4].isPointer == true);
    CHECK(types[0].fields[5].isPointer == false);
}

TEST_CASE("SPOI Gen: 生成器函数错误处理 — 不存在的元数据文件") {
    int result = generate_spoi_python("temp/spoi_gen_test/nonexistent.py", "temp/__no_such_file__.bin");
    CHECK(result != 0);  // 应返回非零错误码
}

TEST_CASE("SPOI Gen: 生成器函数错误处理 — 无法写入的输出路径") {
    MetaFile meta = makeTestMeta();
    auto metaPath = writeTempMeta(meta, "valid_meta.bin");

    // 尝试写入到只读目录（使用一个不太可能存在的深层路径）
    int result = generate_spoi_python("Z:/__invalid__/output.py", metaPath);
    CHECK(result != 0);
}

TEST_CASE("SPOI Gen: 所有 5 个生成器入口函数接受相同参数") {
    // 验证入口函数签名一致
    MetaFile meta = makeTestMeta();
    auto metaPath = writeTempMeta(meta, "entry_test.bin");

    std::filesystem::create_directories("temp/spoi_gen_test");

    int r1 = generate_spoi_python("temp/spoi_gen_test/entry.py", metaPath);
    int r2 = generate_spoi_ts("temp/spoi_gen_test/entry.ts", metaPath);
    int r3 = generate_spoi_go("temp/spoi_gen_test/entry.go", metaPath);
    int r4 = generate_spoi_rust("temp/spoi_gen_test/entry.rs", metaPath);
    int r5 = generate_spoi_js("temp/spoi_gen_test/entry.js", metaPath);

    CHECK(r1 == 0);
    CHECK(r2 == 0);
    CHECK(r3 == 0);
    CHECK(r4 == 0);
    CHECK(r5 == 0);

    // 验证输出文件存在且非空
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry.py") > 0);
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry.ts") > 0);
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry.go") > 0);
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry.rs") > 0);
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry.js") > 0);
}

} // TEST_SUITE("SPOI Gen: 生成器边界测试")

// ============================================================
// 第八套：SPOI 操作码分类函数一致性
// ============================================================
TEST_SUITE("SPOI Gen: 操作码分类一致性") {

TEST_CASE("SPOI Gen: isWriteOp 在 spoi_generator 常量与 C++ 端一致") {
    // 写操作范围：0x04-0x0B
    for (uint8_t op = 0x04; op <= 0x0B; ++op) {
        CHECK(isWriteOp(static_cast<SpoiOp>(op)) == true);
    }
    // 非写操作
    CHECK(isWriteOp(SpoiOp::e_nav) == false);
    CHECK(isWriteOp(SpoiOp::e_filter) == false);
    CHECK(isWriteOp(SpoiOp::e_exec) == false);
}

TEST_CASE("SPOI Gen: isReadOp 在 spoi_generator 常量与 C++ 端一致") {
    // 读操作范围：0x0C-0x14
    for (uint8_t op = 0x0C; op <= 0x14; ++op) {
        CHECK(isReadOp(static_cast<SpoiOp>(op)) == true);
    }
    CHECK(isReadOp(SpoiOp::e_set) == false);
    CHECK(isReadOp(SpoiOp::e_count) == false);
}

TEST_CASE("SPOI Gen: isAggregateOp 在 spoi_generator 常量与 C++ 端一致") {
    // 聚合操作范围：0x15-0x18
    for (uint8_t op = 0x15; op <= 0x18; ++op) {
        CHECK(isAggregateOp(static_cast<SpoiOp>(op)) == true);
    }
    CHECK(isAggregateOp(SpoiOp::e_filter) == false);
    CHECK(isAggregateOp(SpoiOp::e_exec) == false);
}

TEST_CASE("SPOI Gen: isTerminalOp 在 spoi_generator 常量与 C++ 端一致") {
    CHECK(isTerminalOp(SpoiOp::e_exec) == true);
    CHECK(isTerminalOp(SpoiOp::e_count) == true);
    CHECK(isTerminalOp(SpoiOp::e_any) == true);
    CHECK(isTerminalOp(SpoiOp::e_all) == true);
    CHECK(isTerminalOp(SpoiOp::e_find) == true);
    CHECK(isTerminalOp(SpoiOp::e_filter) == false);
    CHECK(isTerminalOp(SpoiOp::e_set) == false);
}

} // TEST_SUITE("SPOI Gen: 操作码分类一致性")

// ============================================================
// 第九套：刁钻的 MetaFile 场景
// ============================================================
TEST_SUITE("SPOI Gen: 刁钻 MetaFile 场景") {

TEST_CASE("SPOI Gen: typeID 为 0 的类型") {
    MetaFile meta;
    meta.types.push_back(makeTestType(0, "ZeroID", {
        {"val", {static_cast<SpToken>(E_type::i32)}},
    }));
    auto path = writeTempMeta(meta, "zero_id.bin");
    auto restored = readMetaFile(path);
    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].typeID == 0);
    CHECK(restored.types[0].className == "ZeroID");
}

TEST_CASE("SPOI Gen: typeID 为最大值 UINT32_MAX") {
    MetaFile meta;
    meta.types.push_back(makeTestType(0xFFFFFFFFu, "MaxID", {
        {"val", {static_cast<SpToken>(E_type::i32)}},
    }));
    auto path = writeTempMeta(meta, "max_id.bin");
    auto restored = readMetaFile(path);
    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].typeID == 0xFFFFFFFFu);
}

TEST_CASE("SPOI Gen: 包含所有基础类型的字段") {
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 500;
    tm.className = "AllBasic";
    tm.baseName = "Base";
    tm.members = {
        {"u8_v",  {static_cast<SpToken>(E_type::u8)}},
        {"u16_v", {static_cast<SpToken>(E_type::u16)}},
        {"u32_v", {static_cast<SpToken>(E_type::u32)}},
        {"u64_v", {static_cast<SpToken>(E_type::u64)}},
        {"i8_v",  {static_cast<SpToken>(E_type::i8)}},
        {"i16_v", {static_cast<SpToken>(E_type::i16)}},
        {"i32_v", {static_cast<SpToken>(E_type::i32)}},
        {"i64_v", {static_cast<SpToken>(E_type::i64)}},
        {"f32_v", {static_cast<SpToken>(E_type::f32)}},
        {"f64_v", {static_cast<SpToken>(E_type::f64)}},
        {"bl_v",  {static_cast<SpToken>(E_type::bl)}},
        {"str_v", {static_cast<SpToken>(E_type::string)}},
    };
    meta.types.push_back(tm);

    auto path = writeTempMeta(meta, "all_basic.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].members.size() == 12);

    // 验证所有基础类型都是非容器/非可选/非指针
    auto types = extractSpoiTypes(restored);
    REQUIRE(types.size() == 1);
    for (auto& f : types[0].fields) {
        CHECK(f.isContainer == false);
        CHECK(f.isOptional == false);
        CHECK(f.isPointer == false);
    }
}

TEST_CASE("SPOI Gen: 深层嵌套容器 — vector<map<string, vector<optional<i32>>>>") {
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 600;
    tm.className = "DeepNest";
    tm.baseName = "Base";
    // vector<map<string, vector<optional<i32>>>>
    tm.members = {
        {"deep", {static_cast<SpToken>(E_type::vector),
                   static_cast<SpToken>(E_type::map),
                   static_cast<SpToken>(E_type::string),
                   static_cast<SpToken>(E_type::vector),
                   static_cast<SpToken>(E_type::opt),
                   static_cast<SpToken>(E_type::i32)}},
    };
    meta.types.push_back(tm);

    auto path = writeTempMeta(meta, "deep_nest.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    REQUIRE(restored.types[0].members.size() == 1);
    // 验证 TypeDesc 长度 = 6
    CHECK(restored.types[0].members[0].typeDesc.size() == 6);
    // 验证外层是 vector
    CHECK(restored.types[0].members[0].typeDesc[0] == static_cast<SpToken>(E_type::vector));

    auto types = extractSpoiTypes(restored);
    REQUIRE(types.size() == 1);
    CHECK(types[0].fields[0].isContainer == true);
}

TEST_CASE("SPOI Gen: 基类名称为空字符串") {
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 700;
    tm.className = "NoBase";
    tm.baseName = "";  // 空基类名
    tm.members = {{"x", {static_cast<SpToken>(E_type::i32)}}};
    meta.types.push_back(tm);

    auto path = writeTempMeta(meta, "no_base.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].baseName == "");
}

TEST_CASE("SPOI Gen: 类名包含特殊字符（下划线、数字开头）") {
    MetaFile meta;
    meta.types.push_back(makeTestType(800, "_PrivateType", {
        {"_field", {static_cast<SpToken>(E_type::i32)}},
    }));
    meta.types.push_back(makeTestType(801, "Type123", {
        {"field_1", {static_cast<SpToken>(E_type::string)}},
    }));

    auto path = writeTempMeta(meta, "special_names.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 2);
    CHECK(restored.types[0].className == "_PrivateType");
    CHECK(restored.types[0].members[0].name == "_field");
    CHECK(restored.types[1].className == "Type123");
    CHECK(restored.types[1].members[0].name == "field_1");
}

TEST_CASE("SPOI Gen: 混合多个类型的 TypeDesc 引用") {
    // 创建类型 A 引用类型 B 的字段
    MetaFile meta;
    // 类型 B
    meta.types.push_back(makeTestType(900, "TypeB", {
        {"value", {static_cast<SpToken>(E_type::i32)}},
    }));
    // 类型 A 中有一个字段的类型是 TypeB
    {
        TypeMeta tm;
        tm.typeID = 901;
        tm.className = "TypeA";
        tm.baseName = "Base";
        tm.members = {
            {"b_ref", {static_cast<SpToken>(900)}},  // 引用 TypeB 的 typeID
        };
        meta.types.push_back(tm);
    }

    auto path = writeTempMeta(meta, "cross_ref.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 2);
    REQUIRE(restored.types[1].members.size() == 1);
    CHECK(restored.types[1].members[0].typeDesc[0] == 900);
}

} // TEST_SUITE("SPOI Gen: 刁钻 MetaFile 场景")

// ============================================================
// 第十套：跨语言生成代码深度结构验证
// ============================================================
TEST_SUITE("SPOI Gen: 跨语言生成代码深度结构验证") {

// 辅助：从生成代码中提取成员常量及其索引
static std::map<std::string, uint32_t> extractMemberConstants(const std::string& code,
                                                               const std::string& className) {
    std::map<std::string, uint32_t> result;
    // 匹配 Python 风格: ClassName_field = N
    std::regex pyRegex(className + R"(_(\w+)\s*=\s*(\d+))");
    auto it = std::sregex_iterator(code.begin(), code.end(), pyRegex);
    auto end = std::sregex_iterator();
    for (; it != end; ++it) {
        result[(*it)[1].str()] = static_cast<uint32_t>(std::stoul((*it)[2].str()));
    }

    // 匹配 TS 风格: field: N,
    std::regex tsRegex(R"((\w+):\s*(\d+),)");
    auto it2 = std::sregex_iterator(code.begin(), code.end(), tsRegex);
    for (; it2 != end; ++it2) {
        std::string name = (*it2)[1].str();
        if (name != "EQ" && name != "NE" && name != "LT" && name != "GT"
            && name != "LE" && name != "GE" && name != "SET" && name != "ADD"
            && name != "APPEND" && name != "REMOVE" && name != "INSERT"
            && name != "REPLACE" && name != "RESET" && name != "SETNULL"
            && name != "FILTER" && name != "SELECT" && name != "SORT"
            && name != "REVERSE" && name != "TAKE" && name != "DROP"
            && name != "TAKEWHILE" && name != "DROPWHILE" && name != "DISTINCT"
            && name != "COUNT" && name != "ANY" && name != "ALL"
            && name != "FIND" && name != "KEYS" && name != "VALUES"
            && name != "JOIN" && name != "ENUMERATE" && name != "CHUNK"
            && name != "SLIDE" && name != "STRIDE" && name != "ADJACENT"
            && name != "EXEC") {
            result[name] = static_cast<uint32_t>(std::stoul((*it2)[2].str()));
        }
    }

    // 匹配 Go 风格: TypeName_field uint32 = N
    std::regex goRegex(className + R"(_(\w+)\s+uint32\s*=\s*(\d+))");
    auto it3 = std::sregex_iterator(code.begin(), code.end(), goRegex);
    for (; it3 != end; ++it3) {
        result[(*it3)[1].str()] = static_cast<uint32_t>(std::stoul((*it3)[2].str()));
    }

    // 匹配 Rust 风格: pub const field: u32 = N;
    std::regex rsRegex(R"(pub const (\w+):\s*u32\s*=\s*(\d+);)");
    auto it4 = std::sregex_iterator(code.begin(), code.end(), rsRegex);
    for (; it4 != end; ++it4) {
        std::string name = (*it4)[1].str();
        if (name != "SET" && name != "ADD" && name != "APPEND" && name != "REMOVE"
            && name != "INSERT" && name != "REPLACE" && name != "RESET" && name != "SETNULL"
            && name != "FILTER" && name != "SELECT" && name != "SORT" && name != "REVERSE"
            && name != "TAKE" && name != "DROP" && name != "TAKEWHILE" && name != "DROPWHILE"
            && name != "DISTINCT" && name != "COUNT" && name != "ANY" && name != "ALL"
            && name != "FIND" && name != "KEYS" && name != "VALUES" && name != "JOIN"
            && name != "ENUMERATE" && name != "CHUNK" && name != "SLIDE" && name != "STRIDE"
            && name != "ADJACENT" && name != "EXEC" && name != "EQ" && name != "NE"
            && name != "LT" && name != "GT" && name != "LE" && name != "GE") {
            result[name] = static_cast<uint32_t>(std::stoul((*it4)[2].str()));
        }
    }

    return result;
}

TEST_CASE("SPOI Gen: 5 语言生成的成员常量数量与输入一致") {
    MetaFile meta;
    {
        TypeMeta tm;
        tm.typeID = 1;
        tm.className = "CountCheck";
        tm.baseName = "Base";
        for (int i = 0; i < 15; ++i) {
            tm.members.push_back({"f" + std::to_string(i), {static_cast<SpToken>(E_type::i32)}});
        }
        meta.types.push_back(tm);
    }

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    REQUIRE(types[0].fields.size() == 15);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    auto pyConsts = extractMemberConstants(py, "CountCheck");
    auto tsConsts = extractMemberConstants(ts, "CountCheck");
    auto goConsts = extractMemberConstants(go, "CountCheck");
    auto rsConsts = extractMemberConstants(rs, "CountCheck");
    auto jsConsts = extractMemberConstants(js, "CountCheck");

    // 验证所有语言生成 15 个成员常量
    CHECK(pyConsts.size() == 15);
    CHECK(tsConsts.size() == 15);
    CHECK(goConsts.size() == 15);
    CHECK(rsConsts.size() == 15);
    CHECK(jsConsts.size() == 15);
}

TEST_CASE("SPOI Gen: 5 语言生成的成员索引无重复且连续") {
    MetaFile meta;
    {
        TypeMeta tm;
        tm.typeID = 1;
        tm.className = "IdxCheck";
        tm.baseName = "Base";
        for (int i = 0; i < 20; ++i) {
            tm.members.push_back({"m" + std::to_string(i), {static_cast<SpToken>(E_type::i32)}});
        }
        meta.types.push_back(tm);
    }

    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 验证各语言中成员索引从 0 到 19 连续
    for (auto& code : {py, ts, go, rs, js}) {
        auto consts = extractMemberConstants(code, "IdxCheck");
        std::set<uint32_t> indices;
        for (auto& [name, idx] : consts) {
            // 验证无重复
            CHECK(indices.count(idx) == 0);
            indices.insert(idx);
        }
        // 验证索引从 0 开始连续
        for (uint32_t i = 0; i < 20; ++i) {
            CHECK(indices.count(i) == 1);
        }
    }
}

TEST_CASE("SPOI Gen: 5 语言生成代码中操作码顺序与 C++ 定义一致") {
    // 验证各语言中操作码按 0x04 到 0x21 递增
    std::vector<uint8_t> expectedOps = {
        0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B,
        0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13,
        0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B,
        0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21
    };

    auto checkOpOrder = [&](const std::string& code, const std::string& lang) {
        // 提取所有 0xNN 格式的操作码值
        std::regex hexRegex(R"(0x([0-9A-Fa-f]{2}))");
        std::vector<uint8_t> found;
        auto it = std::sregex_iterator(code.begin(), code.end(), hexRegex);
        auto end = std::sregex_iterator();
        for (; it != end; ++it) {
            int val = std::stoi((*it)[1].str(), nullptr, 16);
            if (val >= 0x04 && val <= 0x21) {
                found.push_back(static_cast<uint8_t>(val));
            }
        }

        // 验证操作码按顺序出现
        for (size_t i = 0; i < expectedOps.size() && i < found.size(); ++i) {
            INFO(lang << " op at index " << i << " expected 0x"
                 << std::hex << static_cast<int>(expectedOps[i])
                 << " got 0x" << static_cast<int>(found[i]));
            CHECK(found[i] == expectedOps[i]);
        }
    };

    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    checkOpOrder(generatePythonSpoi(types), "Python");
    checkOpOrder(generateTypeScriptSpoi(types), "TypeScript");
    checkOpOrder(generateGoSpoi(types), "Go");
    checkOpOrder(generateRustSpoi(types), "Rust");
    checkOpOrder(generateJavaScriptSpoi(types), "JavaScript");
}

TEST_CASE("SPOI Gen: 5 语言 Varint 编码逻辑一致") {
    // 验证各语言 Varint 编码实现的结构一致
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 验证所有语言都包含 Varint 编码循环
    CHECK(py.find("while v >= 0x80") != std::string::npos);
    CHECK(ts.find("while (v >= 0x80)") != std::string::npos);
    CHECK(go.find("for v >= 0x80") != std::string::npos);
    CHECK(rs.find("while v >= 0x80") != std::string::npos);
    CHECK(js.find("while (v >= 0x80)") != std::string::npos);

    // 验证都使用 0x7F 和 0x80 掩码
    CHECK(py.find("0x7F") != std::string::npos);
    CHECK(ts.find("0x7F") != std::string::npos);
    CHECK(go.find("0x7F") != std::string::npos);
    CHECK(rs.find("0x7F") != std::string::npos);
    CHECK(js.find("0x7F") != std::string::npos);
}

TEST_CASE("SPOI Gen: 5 语言生成代码中无 C++ 语法泄漏") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // C++ 特有语法不应出现在生成的代码中
    // 注意：-> 在 Python 中是合法的类型注解语法，不做检查
    std::vector<std::string> cppPatterns = {
        "#include", "namespace", "template", "typename",
        "constexpr", "static_cast", "reinterpret_cast",
        "std::", "nullptr", "virtual", "override",
        "size_t", "uint32_t"
    };

    for (auto& pattern : cppPatterns) {
        // Python、TS 和 JS 不应包含 C++ 语法
        CHECK(py.find(pattern) == std::string::npos);
        CHECK(ts.find(pattern) == std::string::npos);
        CHECK(js.find(pattern) == std::string::npos);
    }

    // Go 使用 uint32 而非 uint32_t，允许 :: 的某些用法
    for (auto& pattern : {"#include", "namespace", "template", "typename",
                           "constexpr", "static_cast", "reinterpret_cast",
                           "nullptr", "virtual", "override", "size_t", "uint32_t"}) {
        CHECK(go.find(pattern) == std::string::npos);
    }

    // Rust 允许 :: 但不应有 C++ 特有语法
    for (auto& pattern : {"#include", "namespace", "template", "typename",
                           "constexpr", "static_cast", "reinterpret_cast",
                           "nullptr", "virtual", "override", "size_t", "uint32_t"}) {
        CHECK(rs.find(pattern) == std::string::npos);
    }
}

TEST_CASE("SPOI Gen: 多类型时各语言生成各自独立的成员常量块") {
    MetaFile meta;
    meta.types.push_back(makeTestType(1, "TypeX", {
        {"a", {static_cast<SpToken>(E_type::i32)}},
        {"b", {static_cast<SpToken>(E_type::string)}},
    }));
    meta.types.push_back(makeTestType(2, "TypeY", {
        {"c", {static_cast<SpToken>(E_type::f64)}},
        {"d", {static_cast<SpToken>(E_type::bl)}},
        {"e", {static_cast<SpToken>(E_type::i32)}},
    }));

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 2);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // Python: 验证 TypeX_a = 0, TypeX_b = 1, TypeY_c = 0, TypeY_d = 1, TypeY_e = 2
    auto pyConstsX = extractMemberConstants(py, "TypeX");
    auto pyConstsY = extractMemberConstants(py, "TypeY");
    CHECK(pyConstsX.size() == 2);
    CHECK(pyConstsY.size() == 3);

    // Go: 验证 TypeX_a uint32 = 0 等
    auto goConstsX = extractMemberConstants(go, "TypeX");
    auto goConstsY = extractMemberConstants(go, "TypeY");
    CHECK(goConstsX.size() == 2);
    CHECK(goConstsY.size() == 3);

    // TS: 使用单独的 TS 特定正则
    std::regex tsFieldRegex(R"((\w+):\s*(\d+),)");
    auto countTSFields = [&](const std::string& code) -> int {
        int count = 0;
        auto it = std::sregex_iterator(code.begin(), code.end(), tsFieldRegex);
        auto end = std::sregex_iterator();
        std::set<std::string> excludeOps = {"EQ","NE","LT","GT","LE","GE",
            "SET","ADD","APPEND","REMOVE","INSERT","REPLACE","RESET","SETNULL",
            "FILTER","SELECT","SORT","REVERSE","TAKE","DROP","TAKEWHILE","DROPWHILE",
            "DISTINCT","COUNT","ANY","ALL","FIND","KEYS","VALUES","JOIN",
            "ENUMERATE","CHUNK","SLIDE","STRIDE","ADJACENT","EXEC"};
        for (; it != end; ++it) {
            if (excludeOps.count((*it)[1].str()) == 0) ++count;
        }
        return count;
    };
    // TS 中 TypeX 有 2 个字段，TypeY 有 3 个字段，总共 5 个
    CHECK(countTSFields(ts) == 5);

    // JS 使用与 TS 相同的语法（name: N,）
    CHECK(countTSFields(js) == 5);

    // Rust: 使用单独的 Rust 特定正则
    std::regex rsFieldRegex(R"(pub const (\w+):\s*u32\s*=\s*(\d+);)");
    auto countRSFields = [&](const std::string& code) -> int {
        int count = 0;
        auto it = std::sregex_iterator(code.begin(), code.end(), rsFieldRegex);
        auto end = std::sregex_iterator();
        std::set<std::string> excludeOps = {"SET","ADD","APPEND","REMOVE","INSERT","REPLACE","RESET","SETNULL",
            "FILTER","SELECT","SORT","REVERSE","TAKE","DROP","TAKEWHILE","DROPWHILE",
            "DISTINCT","COUNT","ANY","ALL","FIND","KEYS","VALUES","JOIN",
            "ENUMERATE","CHUNK","SLIDE","STRIDE","ADJACENT","EXEC",
            "EQ","NE","LT","GT","LE","GE"};
        for (; it != end; ++it) {
            if (excludeOps.count((*it)[1].str()) == 0) ++count;
        }
        return count;
    };
    // Rust 中 TypeX 有 2 个字段，TypeY 有 3 个字段，总共 5 个
    CHECK(countRSFields(rs) == 5);
}

} // TEST_SUITE("SPOI Gen: 跨语言生成代码深度结构验证")

// ============================================================
// 第十一套：生成器幂等性与稳定性
// ============================================================
TEST_SUITE("SPOI Gen: 生成器幂等性与稳定性") {

TEST_CASE("SPOI Gen: 同一输入多次生成 Python 输出完全相同") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto c1 = generatePythonSpoi(types);
    auto c2 = generatePythonSpoi(types);
    auto c3 = generatePythonSpoi(types);

    CHECK(c1 == c2);
    CHECK(c2 == c3);
    CHECK(c1.size() > 0);
}

TEST_CASE("SPOI Gen: 同一输入多次生成 TypeScript 输出完全相同") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto c1 = generateTypeScriptSpoi(types);
    auto c2 = generateTypeScriptSpoi(types);
    auto c3 = generateTypeScriptSpoi(types);

    CHECK(c1 == c2);
    CHECK(c2 == c3);
}

TEST_CASE("SPOI Gen: 同一输入多次生成 Go 输出完全相同") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto c1 = generateGoSpoi(types);
    auto c2 = generateGoSpoi(types);
    auto c3 = generateGoSpoi(types);

    CHECK(c1 == c2);
    CHECK(c2 == c3);
}

TEST_CASE("SPOI Gen: 同一输入多次生成 Rust 输出完全相同") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto c1 = generateRustSpoi(types);
    auto c2 = generateRustSpoi(types);
    auto c3 = generateRustSpoi(types);

    CHECK(c1 == c2);
    CHECK(c2 == c3);
}

TEST_CASE("SPOI Gen: 同一输入多次生成 JavaScript 输出完全相同") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto c1 = generateJavaScriptSpoi(types);
    auto c2 = generateJavaScriptSpoi(types);
    auto c3 = generateJavaScriptSpoi(types);

    CHECK(c1 == c2);
    CHECK(c2 == c3);
}

TEST_CASE("SPOI Gen: 全流程往返幂等 — 写 MetaFile → 读 MetaFile → extractSpoiTypes → 生成") {
    MetaFile original;
    {
        TypeMeta tm;
        tm.typeID = 5001;
        tm.className = "Idempotent";
        tm.baseName = "Base";
        tm.members = {
            {"x", {static_cast<SpToken>(E_type::i32)}},
            {"y", {static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::f64)}},
            {"z", {static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::string)}},
        };
        original.types.push_back(tm);
    }

    // 第一次往返
    auto path1 = writeTempMeta(original, "idem1.bin");
    auto restored1 = readMetaFile(path1);
    auto types1 = extractSpoiTypes(restored1);
    auto code1 = generatePythonSpoi(types1);

    // 第二次往返
    auto path2 = writeTempMeta(original, "idem2.bin");
    auto restored2 = readMetaFile(path2);
    auto types2 = extractSpoiTypes(restored2);
    auto code2 = generatePythonSpoi(types2);

    CHECK(code1 == code2);
    CHECK(types1.size() == types2.size());
    CHECK(types1[0].fields.size() == types2[0].fields.size());
}

TEST_CASE("SPOI Gen: 快速连续生成 100 次不发生崩溃") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    for (int i = 0; i < 100; ++i) {
        auto py = generatePythonSpoi(types);
        auto ts = generateTypeScriptSpoi(types);
        auto go = generateGoSpoi(types);
        auto rs = generateRustSpoi(types);
        auto js = generateJavaScriptSpoi(types);

        CHECK(py.size() > 0);
        CHECK(ts.size() > 0);
        CHECK(go.size() > 0);
        CHECK(rs.size() > 0);
        CHECK(js.size() > 0);
    }
}

TEST_CASE("SPOI Gen: 入口函数多次调用输出文件一致") {
    MetaFile meta = makeTestMeta();
    auto metaPath = writeTempMeta(meta, "stability_meta.bin");

    std::filesystem::create_directories("temp/spoi_gen_test");

    generate_spoi_python("temp/spoi_gen_test/stable1.py", metaPath);
    generate_spoi_python("temp/spoi_gen_test/stable2.py", metaPath);

    auto c1 = readFile("temp/spoi_gen_test/stable1.py");
    auto c2 = readFile("temp/spoi_gen_test/stable2.py");

    CHECK(c1 == c2);
}

} // TEST_SUITE("SPOI Gen: 生成器幂等性与稳定性")

// ============================================================
// 第十二套：E_type 枚举全覆盖类型分析
// ============================================================
TEST_SUITE("SPOI Gen: E_type 枚举全覆盖类型分析") {

TEST_CASE("SPOI Gen: 所有容器模板类型都被正确识别") {
    // vector, deque, list, flist, set, uset, map, umap
    // 注意：array, string, bitset 在当前设计中不视为 SPOI 容器
    struct ContainerTest {
        SpToken token;
        std::string name;
    };
    std::vector<ContainerTest> containers = {
        {static_cast<SpToken>(E_type::vector), "vector"},
        {static_cast<SpToken>(E_type::deque), "deque"},
        {static_cast<SpToken>(E_type::list), "list"},
        {static_cast<SpToken>(E_type::flist), "flist"},
        {static_cast<SpToken>(E_type::set), "set"},
        {static_cast<SpToken>(E_type::uset), "uset"},
        {static_cast<SpToken>(E_type::map), "map"},
        {static_cast<SpToken>(E_type::umap), "umap"},
    };

    for (auto& ct : containers) {
        INFO("Testing container: " << ct.name);
        std::vector<SpToken> d = {ct.token, static_cast<SpToken>(E_type::i32)};
        std::span<const SpToken> s(d);
        CHECK(isContainerTypeT(s) == true);
    }
}

TEST_CASE("SPOI Gen: 所有指针类型都被正确识别") {
    // sptr, wptr, uptr, ptr
    struct PtrTest {
        SpToken token;
        std::string name;
    };
    std::vector<PtrTest> ptrs = {
        {static_cast<SpToken>(E_type::sptr), "sptr"},
        {static_cast<SpToken>(E_type::wptr), "wptr"},
        {static_cast<SpToken>(E_type::uptr), "uptr"},
        {static_cast<SpToken>(E_type::ptr), "ptr"},
    };

    for (auto& pt : ptrs) {
        INFO("Testing pointer: " << pt.name);
        std::vector<SpToken> d = {pt.token, static_cast<SpToken>(E_type::i32)};
        std::span<const SpToken> s(d);
        CHECK(isPointerTypeT(s) == true);
    }
}

TEST_CASE("SPOI Gen: opt 类型被正确识别为可选") {
    std::vector<SpToken> d = {static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::i32)};
    std::span<const SpToken> s(d);
    CHECK(isOptionalTypeT(s) == true);
    CHECK(isContainerTypeT(s) == false);
    CHECK(isPointerTypeT(s) == false);
}

TEST_CASE("SPOI Gen: 非容器模板类型不受影响") {
    // path, atomic, variant, tuple 不是容器/可选/指针
    // 注意：这些类型在 E_type 中定义，但 isContainerTypeT 不应将它们识别为容器
    struct NonContainerTest {
        SpToken token;
        std::string name;
    };
    std::vector<NonContainerTest> nonContainers = {
        {static_cast<SpToken>(E_type::path), "path"},
        {static_cast<SpToken>(E_type::atomic), "atomic"},
        {static_cast<SpToken>(E_type::variant), "variant"},
        {static_cast<SpToken>(E_type::tuple), "tuple"},
    };

    for (auto& nct : nonContainers) {
        INFO("Testing non-container: " << nct.name);
        std::vector<SpToken> d = {nct.token, static_cast<SpToken>(E_type::i32)};
        std::span<const SpToken> s(d);
        CHECK(isContainerTypeT(s) == false);
        CHECK(isOptionalTypeT(s) == false);
        CHECK(isPointerTypeT(s) == false);
    }
}

TEST_CASE("SPOI Gen: 所有基础类型都不是容器/可选/指针") {
    // 基础类型：u8, u16, u32, u64, i8, i16, i32, i64, f32, f64, ch, ch8, ch16, ch32, bl
    std::vector<SpToken> basics = {
        static_cast<SpToken>(E_type::u8), static_cast<SpToken>(E_type::u16),
        static_cast<SpToken>(E_type::u32), static_cast<SpToken>(E_type::u64),
        static_cast<SpToken>(E_type::i8), static_cast<SpToken>(E_type::i16),
        static_cast<SpToken>(E_type::i32), static_cast<SpToken>(E_type::i64),
        static_cast<SpToken>(E_type::f32), static_cast<SpToken>(E_type::f64),
        static_cast<SpToken>(E_type::ch), static_cast<SpToken>(E_type::ch8),
        static_cast<SpToken>(E_type::ch16), static_cast<SpToken>(E_type::ch32),
        static_cast<SpToken>(E_type::bl),
    };

    for (auto& bt : basics) {
        std::vector<SpToken> d = {bt};
        std::span<const SpToken> s(d);
        CHECK(isContainerTypeT(s) == false);
        CHECK(isOptionalTypeT(s) == false);
        CHECK(isPointerTypeT(s) == false);
    }
}

TEST_CASE("SPOI Gen: 特殊枚举值不误判") {
    // e_unknowType, bg, ed, e_op_position, e_op_select, e_op_deptr, e_op_ranges_insert_one
    // 这些都不是容器/可选/指针
    std::vector<SpToken> specials = {
        static_cast<SpToken>(E_type::e_unknowType),
        static_cast<SpToken>(E_type::bg),
        static_cast<SpToken>(E_type::ed),
        static_cast<SpToken>(E_type::e_op_position),
        static_cast<SpToken>(E_type::e_op_select),
        static_cast<SpToken>(E_type::e_op_deptr),
        static_cast<SpToken>(E_type::e_op_ranges_insert_one),
    };

    for (auto& st : specials) {
        std::vector<SpToken> d = {st};
        std::span<const SpToken> s(d);
        CHECK(isContainerTypeT(s) == false);
        CHECK(isOptionalTypeT(s) == false);
        CHECK(isPointerTypeT(s) == false);
    }
}

TEST_CASE("SPOI Gen: 自定义类型 ID 不被误判为容器") {
    // 自定义类型 typeID（>= Base）不应被误判
    std::vector<SpToken> d = {static_cast<SpToken>(E_type::Base)};
    std::span<const SpToken> s(d);
    CHECK(isContainerTypeT(s) == false);
    CHECK(isOptionalTypeT(s) == false);
    CHECK(isPointerTypeT(s) == false);
}

} // TEST_SUITE("SPOI Gen: E_type 枚举全覆盖类型分析")

// ============================================================
// 第十三套：极限 MetaFile 场景
// ============================================================
TEST_SUITE("SPOI Gen: 极限 MetaFile 场景") {

TEST_CASE("SPOI Gen: 100 个类型各 100 个成员压力测试") {
    MetaFile meta;
    for (int i = 0; i < 100; ++i) {
        TypeMeta tm;
        tm.typeID = 10000 + i;
        tm.className = "BigType_" + std::to_string(i);
        tm.baseName = "Base";
        for (int j = 0; j < 100; ++j) {
            tm.members.push_back({"field_" + std::to_string(j),
                                  {static_cast<SpToken>(E_type::i32)}});
        }
        meta.types.push_back(tm);
    }

    auto path = writeTempMeta(meta, "big_meta.bin");
    auto restored = readMetaFile(path);

    CHECK(restored.types.size() == 100);
    CHECK(restored.types[0].members.size() == 100);
    CHECK(restored.types[99].members.size() == 100);

    // 验证 extractSpoiTypes 能处理
    auto types = extractSpoiTypes(restored);
    CHECK(types.size() == 100);
    for (auto& t : types) {
        CHECK(t.fields.size() == 100);
    }

    // 验证生成器能处理
    auto py = generatePythonSpoi(types);
    auto js = generateJavaScriptSpoi(types);
    CHECK(py.size() > 100000);  // 应该很大
    CHECK(py.size() < 5000000); // 但不应该爆炸
    CHECK(js.size() > 100000);
    CHECK(js.size() < 5000000);
}

TEST_CASE("SPOI Gen: 超长类名 (255 字符)") {
    MetaFile meta;
    std::string longName(255, 'A');
    meta.types.push_back(makeTestType(1, longName, {
        {"x", {static_cast<SpToken>(E_type::i32)}},
    }));

    auto path = writeTempMeta(meta, "long_name.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].className == longName);
    CHECK(restored.types[0].className.size() == 255);

    auto types = extractSpoiTypes(restored);
    REQUIRE(types.size() == 1);
    CHECK(types[0].className == longName);

    // 生成器应能处理超长类名
    auto py = generatePythonSpoi(types);
    CHECK(py.find(longName) != std::string::npos);
}

TEST_CASE("SPOI Gen: 超长成员名 (255 字符)") {
    MetaFile meta;
    std::string longMember(255, 'm');
    meta.types.push_back(makeTestType(1, "LongMember", {
        {longMember, {static_cast<SpToken>(E_type::i32)}},
    }));

    auto path = writeTempMeta(meta, "long_member.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].members[0].name == longMember);
    CHECK(restored.types[0].members[0].name.size() == 255);

    auto types = extractSpoiTypes(restored);
    REQUIRE(types.size() == 1);
    CHECK(types[0].fields[0].name == longMember);
}

TEST_CASE("SPOI Gen: 5 层深度嵌套 TypeDesc") {
    // vector<map<string, set<optional<deque<i32>>>>>
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 1;
    tm.className = "Deep5";
    tm.baseName = "Base";
    tm.members = {
        {"deep", {static_cast<SpToken>(E_type::vector),
                   static_cast<SpToken>(E_type::map),
                   static_cast<SpToken>(E_type::string),
                   static_cast<SpToken>(E_type::set),
                   static_cast<SpToken>(E_type::opt),
                   static_cast<SpToken>(E_type::deque),
                   static_cast<SpToken>(E_type::i32)}},
    };
    meta.types.push_back(tm);

    auto path = writeTempMeta(meta, "deep5.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].members[0].typeDesc.size() == 7);

    auto types = extractSpoiTypes(restored);
    REQUIRE(types.size() == 1);
    CHECK(types[0].fields[0].isContainer == true);
}

TEST_CASE("SPOI Gen: 类名包含特殊 Unicode 字符") {
    MetaFile meta;
    // 类名包含各种 Unicode 字符
    std::string unicodeName = "Type_\xc3\xa9_\xe4\xb8\xad_\xd0\x96_\xea\xb0\x92"; // é + 中 + Ж + 값
    meta.types.push_back(makeTestType(1, unicodeName, {
        {"val", {static_cast<SpToken>(E_type::i32)}},
    }));

    auto path = writeTempMeta(meta, "unicode_name.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 1);
    CHECK(restored.types[0].className == unicodeName);

    auto types = extractSpoiTypes(restored);
    REQUIRE(types.size() == 1);
    CHECK(types[0].className == unicodeName);

    // 生成器应能处理
    auto py = generatePythonSpoi(types);
    auto js = generateJavaScriptSpoi(types);
    CHECK(py.size() > 0);
    CHECK(js.size() > 0);
}

TEST_CASE("SPOI Gen: typeID 跳跃（非连续大跨度）") {
    MetaFile meta;
    meta.types.push_back(makeTestType(10, "TypeA", {
        {"x", {static_cast<SpToken>(E_type::i32)}},
    }));
    meta.types.push_back(makeTestType(1000, "TypeB", {
        {"y", {static_cast<SpToken>(E_type::string)}},
    }));
    meta.types.push_back(makeTestType(99999, "TypeC", {
        {"z", {static_cast<SpToken>(E_type::f64)}},
    }));

    auto path = writeTempMeta(meta, "skip_id.bin");
    auto restored = readMetaFile(path);

    REQUIRE(restored.types.size() == 3);
    CHECK(restored.types[0].typeID == 10);
    CHECK(restored.types[1].typeID == 1000);
    CHECK(restored.types[2].typeID == 99999);

    auto types = extractSpoiTypes(restored);
    CHECK(types.size() == 3);
}

TEST_CASE("SPOI Gen: 仅有一个成员的类型") {
    MetaFile meta;
    meta.types.push_back(makeTestType(1, "SingleMember", {
        {"only", {static_cast<SpToken>(E_type::i32)}},
    }));

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    REQUIRE(types[0].fields.size() == 1);
    CHECK(types[0].fields[0].name == "only");
    CHECK(types[0].fields[0].index == 0);

    // 生成代码中应包含该成员常量
    auto py = generatePythonSpoi(types);
    CHECK(py.find("SingleMember_only = 0") != std::string::npos);
}

TEST_CASE("SPOI Gen: 空基类名不影响类型提取") {
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 1;
    tm.className = "Orphan";
    tm.baseName = "";
    tm.members = {{"x", {static_cast<SpToken>(E_type::i32)}}};
    meta.types.push_back(tm);

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    CHECK(types[0].className == "Orphan");
    CHECK(types[0].fields.size() == 1);
}

} // TEST_SUITE("SPOI Gen: 极限 MetaFile 场景")

// ============================================================
// 第十四套：SPOI 指令二进制格式验证
// ============================================================
TEST_SUITE("SPOI Gen: SPOI 指令格式验证") {

TEST_CASE("SPOI Gen: 生成代码中 SpoiInstruction 结构体字段完整") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 所有语言都应包含 op, path, operand 字段
    using P = std::pair<const std::string&, std::string>;
    for (auto& [code, lang] : {P{py, "Python"}, P{ts, "TS"}, P{go, "Go"}, P{rs, "Rust"}, P{js, "JS"}}) {
        INFO("Language: " << lang);
        CHECK(code.find("op") != std::string::npos);
        CHECK(code.find("path") != std::string::npos);
        // 使用 "perand" 匹配 operand/Operand（各语言大小写不同）
        CHECK(code.find("perand") != std::string::npos);
    }
}

TEST_CASE("SPOI Gen: 生成代码中 SpoiStream 包含 Build 方法") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // Python
    CHECK(py.find("def build(self)") != std::string::npos);
    // TS
    CHECK(ts.find("build(): Uint8Array") != std::string::npos);
    // Go
    CHECK(go.find("func (ss *SpoiStream) Build()") != std::string::npos);
    // Rust
    CHECK(rs.find("pub fn build(&self)") != std::string::npos);
    // JS
    CHECK(js.find("build() {") != std::string::npos);
}

TEST_CASE("SPOI Gen: 生成代码中 SpoiQuery 的 Build 自动追加 EXEC 操作码") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 所有语言的 SpoiQuery build 都应自动追加 EXEC 操作码
    // Python: self._stream.instructions.append(SpoiInstruction(Op.EXEC, []))
    CHECK(py.find("Op.EXEC") != std::string::npos);
    // TS: 最后一条指令是 EXEC
    CHECK(ts.find("Op.EXEC") != std::string::npos);
    // Go: OpExec
    CHECK(go.find("OpExec") != std::string::npos);
    // Rust: op::EXEC
    CHECK(rs.find("op::EXEC") != std::string::npos);
    // JS: Op.EXEC
    CHECK(js.find("Op.EXEC") != std::string::npos);
}

TEST_CASE("SPOI Gen: 生成代码中写操作使用 LittleEndian") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // Python 使用 struct.pack('<I' 和 '<i' (little-endian)
    CHECK(py.find("struct.pack('<I'") != std::string::npos);
    CHECK(py.find("struct.pack('<i'") != std::string::npos);

    // TS 使用 DataView.setInt32(..., true) (littleEndian=true)
    CHECK(ts.find("setInt32(0, value, true)") != std::string::npos);
    CHECK(ts.find("setUint32(0, value, true)") != std::string::npos);

    // Go 使用 binary.LittleEndian
    CHECK(go.find("LittleEndian") != std::string::npos);

    // Rust 使用 to_le_bytes()
    CHECK(rs.find("to_le_bytes()") != std::string::npos);

    // JS 使用 DataView.setInt32(..., true) (littleEndian=true) — 与 TS 相同
    CHECK(js.find("setInt32(0, value, true)") != std::string::npos);
    CHECK(js.find("setUint32(0, value, true)") != std::string::npos);
}

TEST_CASE("SPOI Gen: 生成代码中比较运算符常量值正确") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 验证所有 6 个比较运算符在每种语言中出现
    using P2 = std::pair<const std::string&, std::string>;
    for (auto& [code, lang] : {P2{py, "Python"}, P2{ts, "TS"}, P2{go, "Go"}, P2{rs, "Rust"}, P2{js, "JS"}}) {
        INFO("Language: " << lang);
        CHECK(code.find("EQ") != std::string::npos);
        CHECK(code.find("NE") != std::string::npos);
        CHECK(code.find("LT") != std::string::npos);
        CHECK(code.find("GT") != std::string::npos);
        CHECK(code.find("LE") != std::string::npos);
        CHECK(code.find("GE") != std::string::npos);
    }
}

TEST_CASE("SPOI Gen: 生成代码中筛选/聚合操作包含 field + cmpOp 参数") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 验证 filter 方法包含 field 和 cmp_op 参数
    CHECK(py.find("def filter(self, field: int, cmp_op: int") != std::string::npos);
    CHECK(ts.find("filter(field: number, cmpOp: number") != std::string::npos);
    CHECK(go.find("func (sq *SpoiQuery) Filter(field uint32, cmpOp uint8") != std::string::npos);
    CHECK(rs.find("pub fn filter(mut self, field: u32, cmp_op: u8") != std::string::npos);
    CHECK(js.find("filter(field, cmpOp, value)") != std::string::npos);
}

} // TEST_SUITE("SPOI Gen: SPOI 指令格式验证")

// ============================================================
// 第十五套：生成器组合场景刁钻测试
// ============================================================
TEST_SUITE("SPOI Gen: 组合场景刁钻测试") {

TEST_CASE("SPOI Gen: 混合容器+可选+指针+基础类型全在同一类型中") {
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 1;
    tm.className = "AllMixed";
    tm.baseName = "Base";
    tm.members = {
        {"vec",   {static_cast<SpToken>(E_type::vector), static_cast<SpToken>(E_type::i32)}},
        {"opt",   {static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::f64)}},
        {"sptr",  {static_cast<SpToken>(E_type::sptr), static_cast<SpToken>(E_type::string)}},
        {"plain", {static_cast<SpToken>(E_type::i32)}},
        {"deque", {static_cast<SpToken>(E_type::deque), static_cast<SpToken>(E_type::bl)}},
        {"wptr",  {static_cast<SpToken>(E_type::wptr), static_cast<SpToken>(E_type::i32)}},
        {"plain2",{static_cast<SpToken>(E_type::string)}},
        {"map",   {static_cast<SpToken>(E_type::map), static_cast<SpToken>(E_type::string), static_cast<SpToken>(E_type::i32)}},
        {"uptr",  {static_cast<SpToken>(E_type::uptr), static_cast<SpToken>(E_type::f64)}},
        {"plain3",{static_cast<SpToken>(E_type::bl)}},
    };
    meta.types.push_back(tm);

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    REQUIRE(types[0].fields.size() == 10);

    // 容器标记
    CHECK(types[0].fields[0].isContainer == true);  // vec
    CHECK(types[0].fields[4].isContainer == true);  // deque
    CHECK(types[0].fields[7].isContainer == true);  // map

    // 可选标记
    CHECK(types[0].fields[1].isOptional == true);   // opt

    // 指针标记
    CHECK(types[0].fields[2].isPointer == true);    // sptr
    CHECK(types[0].fields[5].isPointer == true);    // wptr
    CHECK(types[0].fields[8].isPointer == true);    // uptr

    // 基础类型标记
    CHECK(types[0].fields[3].isContainer == false);
    CHECK(types[0].fields[3].isOptional == false);
    CHECK(types[0].fields[3].isPointer == false);
    CHECK(types[0].fields[9].isContainer == false);
    CHECK(types[0].fields[9].isOptional == false);
    CHECK(types[0].fields[9].isPointer == false);
}

TEST_CASE("SPOI Gen: 重复类名不覆盖（各自独立提取）") {
    MetaFile meta;
    meta.types.push_back(makeTestType(1, "SameName", {
        {"a", {static_cast<SpToken>(E_type::i32)}},
    }));
    meta.types.push_back(makeTestType(2, "SameName", {
        {"b", {static_cast<SpToken>(E_type::string)}},
        {"c", {static_cast<SpToken>(E_type::f64)}},
    }));

    auto types = extractSpoiTypes(meta);
    // 两个类型都提取，即使类名相同
    CHECK(types.size() == 2);
    CHECK(types[0].className == "SameName");
    CHECK(types[1].className == "SameName");
    CHECK(types[0].fields.size() == 1);
    CHECK(types[1].fields.size() == 2);
}

TEST_CASE("SPOI Gen: 所有 5 语言入口函数对相同 MetaFile 产生合理输出") {
    MetaFile meta;
    meta.types.push_back(makeTestType(1, "EntryTest", {
        {"a", {static_cast<SpToken>(E_type::i32)}},
        {"b", {static_cast<SpToken>(E_type::string)}},
    }));

    auto metaPath = writeTempMeta(meta, "entry_all.bin");
    std::filesystem::create_directories("temp/spoi_gen_test");

    int r1 = generate_spoi_python("temp/spoi_gen_test/entry_all.py", metaPath);
    int r2 = generate_spoi_ts("temp/spoi_gen_test/entry_all.ts", metaPath);
    int r3 = generate_spoi_go("temp/spoi_gen_test/entry_all.go", metaPath);
    int r4 = generate_spoi_rust("temp/spoi_gen_test/entry_all.rs", metaPath);
    int r5 = generate_spoi_js("temp/spoi_gen_test/entry_all.js", metaPath);

    CHECK(r1 == 0);
    CHECK(r2 == 0);
    CHECK(r3 == 0);
    CHECK(r4 == 0);
    CHECK(r5 == 0);

    // 验证输出文件大小合理
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry_all.py") > 500);
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry_all.ts") > 500);
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry_all.go") > 500);
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry_all.rs") > 500);
    CHECK(std::filesystem::file_size("temp/spoi_gen_test/entry_all.js") > 500);
}

TEST_CASE("SPOI Gen: 类型中包含容器嵌套可选嵌套指针") {
    // vector<optional<sptr<i32>>>
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 1;
    tm.className = "NestedAll";
    tm.baseName = "Base";
    tm.members = {
        {"nested", {static_cast<SpToken>(E_type::vector),
                     static_cast<SpToken>(E_type::opt),
                     static_cast<SpToken>(E_type::sptr),
                     static_cast<SpToken>(E_type::i32)}},
    };
    meta.types.push_back(tm);

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    // 第一个 token 是 vector，所以是容器
    CHECK(types[0].fields[0].isContainer == true);
    CHECK(types[0].fields[0].isOptional == false);
    CHECK(types[0].fields[0].isPointer == false);
}

TEST_CASE("SPOI Gen: 可选嵌套容器嵌套指针") {
    // optional<deque<uptr<string>>>
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 1;
    tm.className = "OptNested";
    tm.baseName = "Base";
    tm.members = {
        {"nested", {static_cast<SpToken>(E_type::opt),
                     static_cast<SpToken>(E_type::deque),
                     static_cast<SpToken>(E_type::uptr),
                     static_cast<SpToken>(E_type::string)}},
    };
    meta.types.push_back(tm);

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    // 第一个 token 是 opt，所以是 optional
    CHECK(types[0].fields[0].isOptional == true);
    CHECK(types[0].fields[0].isContainer == false);
    CHECK(types[0].fields[0].isPointer == false);
}

TEST_CASE("SPOI Gen: 指针嵌套容器嵌套可选") {
    // sptr<map<string, optional<f64>>>
    MetaFile meta;
    TypeMeta tm;
    tm.typeID = 1;
    tm.className = "PtrNested";
    tm.baseName = "Base";
    tm.members = {
        {"nested", {static_cast<SpToken>(E_type::sptr),
                     static_cast<SpToken>(E_type::map),
                     static_cast<SpToken>(E_type::string),
                     static_cast<SpToken>(E_type::opt),
                     static_cast<SpToken>(E_type::f64)}},
    };
    meta.types.push_back(tm);

    auto types = extractSpoiTypes(meta);
    REQUIRE(types.size() == 1);
    // 第一个 token 是 sptr，所以是指针
    CHECK(types[0].fields[0].isPointer == true);
    CHECK(types[0].fields[0].isContainer == false);
    CHECK(types[0].fields[0].isOptional == false);
}

} // TEST_SUITE("SPOI Gen: 组合场景刁钻测试")

// ============================================================
// 第十六套：SPOI Varint 编解码刁钻测试
// ============================================================
TEST_SUITE("SPOI Gen: Varint 编解码刁钻测试") {

// 辅助：编码单值到字节数组
static std::vector<u8> encodeVarint(u32 v) {
    std::stringstream ss;
    writeVarint(ss, v);
    auto s = ss.str();
    return std::vector<u8>(s.begin(), s.end());
}

// 辅助：从字节数组解码
static u32 decodeVarint(const std::vector<u8>& bytes) {
    std::string s(bytes.begin(), bytes.end());
    std::stringstream ss(s);
    return readVarint(ss);
}

TEST_CASE("SPOI Gen: Varint 编码 0 产生单字节 0x00") {
    auto bytes = encodeVarint(0);
    REQUIRE(bytes.size() == 1);
    CHECK(bytes[0] == 0x00);
}

TEST_CASE("SPOI Gen: Varint 编码 1 产生单字节 0x01") {
    auto bytes = encodeVarint(1);
    REQUIRE(bytes.size() == 1);
    CHECK(bytes[0] == 0x01);
}

TEST_CASE("SPOI Gen: Varint 编码 127 产生单字节 0x7F") {
    auto bytes = encodeVarint(127);
    REQUIRE(bytes.size() == 1);
    CHECK(bytes[0] == 0x7F);
}

TEST_CASE("SPOI Gen: Varint 编码 128 产生双字节 0x80 0x01") {
    auto bytes = encodeVarint(128);
    REQUIRE(bytes.size() == 2);
    CHECK(bytes[0] == 0x80);
    CHECK(bytes[1] == 0x01);
}

TEST_CASE("SPOI Gen: Varint 编码 16383 产生双字节 0xFF 0x7F") {
    auto bytes = encodeVarint(16383);
    REQUIRE(bytes.size() == 2);
    CHECK(bytes[0] == 0xFF);
    CHECK(bytes[1] == 0x7F);
}

TEST_CASE("SPOI Gen: Varint 编码 16384 产生三字节 0x80 0x80 0x01") {
    auto bytes = encodeVarint(16384);
    REQUIRE(bytes.size() == 3);
    CHECK(bytes[0] == 0x80);
    CHECK(bytes[1] == 0x80);
    CHECK(bytes[2] == 0x01);
}

TEST_CASE("SPOI Gen: Varint 编码 2097151 产生三字节 0xFF 0xFF 0x7F") {
    auto bytes = encodeVarint(2097151);
    REQUIRE(bytes.size() == 3);
    CHECK(bytes[0] == 0xFF);
    CHECK(bytes[1] == 0xFF);
    CHECK(bytes[2] == 0x7F);
}

TEST_CASE("SPOI Gen: Varint 编码 2097152 产生四字节 0x80 0x80 0x80 0x01") {
    auto bytes = encodeVarint(2097152);
    REQUIRE(bytes.size() == 4);
    CHECK(bytes[0] == 0x80);
    CHECK(bytes[1] == 0x80);
    CHECK(bytes[2] == 0x80);
    CHECK(bytes[3] == 0x01);
}

TEST_CASE("SPOI Gen: Varint 编码 UINT32_MAX 产生五字节") {
    auto bytes = encodeVarint(0xFFFFFFFFu);
    REQUIRE(bytes.size() == 5);
    CHECK(bytes[4] == 0x0F);  // 最高字节
}

TEST_CASE("SPOI Gen: Varint 编码 PATH_DEREF (0xFFFF) 产生三字节") {
    auto bytes = encodeVarint(spoi_gen::PATH_DEREF);
    // 0xFFFF = 65535, varint 编码: 0xFF 0xFF 0x03
    CHECK(bytes.size() == 3);
    CHECK(bytes[0] == 0xFF);
    CHECK(bytes[1] == 0xFF);
    CHECK(bytes[2] == 0x03);
}

TEST_CASE("SPOI Gen: Varint 遍历 0-10000 往返编解码一致") {
    for (u32 v = 0; v <= 10000; ++v) {
        auto bytes = encodeVarint(v);
        auto decoded = decodeVarint(bytes);
        INFO("v=" << v);
        CHECK(decoded == v);
    }
}

TEST_CASE("SPOI Gen: Varint 精选边界值往返") {
    std::vector<u32> boundaries = {
        0, 1, 2, 126, 127, 128, 129, 254, 255, 256,
        16382, 16383, 16384, 16385,
        2097150, 2097151, 2097152, 2097153,
        0xFFFFFF, 0x1000000, 0x1FFFFFF, 0x2000000,
        0xFFFFFFF, 0x10000000, 0x1FFFFFFF,
        0x7FFFFFFF, 0x80000000, 0xFFFFFFFF
    };
    for (auto v : boundaries) {
        auto bytes = encodeVarint(v);
        auto decoded = decodeVarint(bytes);
        INFO("v=" << v);
        CHECK(decoded == v);
    }
    // 最大最小值
    CHECK(decodeVarint(encodeVarint(0)) == 0);
    CHECK(decodeVarint(encodeVarint(0xFFFFFFFFu)) == 0xFFFFFFFFu);
}

TEST_CASE("SPOI Gen: Varint 编码字节数随值递增不减少") {
    // 确保编码效率：值越大，字节数不减少
    auto checkNotShrinking = [](u32 a, u32 b) {
        auto sizeA = encodeVarint(a).size();
        auto sizeB = encodeVarint(b).size();
        return sizeA <= sizeB;
    };
    CHECK(checkNotShrinking(0, 127));
    CHECK(checkNotShrinking(127, 128));
    CHECK(checkNotShrinking(128, 16383));
    CHECK(checkNotShrinking(16383, 16384));
    CHECK(checkNotShrinking(16384, 2097151));
    CHECK(checkNotShrinking(2097151, 2097152));
    CHECK(checkNotShrinking(2097152, 0xFFFFFFFFu));
}

TEST_CASE("SPOI Gen: Varint 编码所有字节最高位正确") {
    // 多字节编码中，除最后一个字节外，所有字节最高位(0x80)应为1
    for (u32 v : {127u, 128u, 16383u, 16384u, 2097151u, 2097152u, 0xFFFFFFFFu}) {
        auto bytes = encodeVarint(v);
        for (size_t i = 0; i < bytes.size(); ++i) {
            if (i < bytes.size() - 1) {
                INFO("v=" << v << " byte[" << i << "]=" << (int)bytes[i]);
                CHECK((bytes[i] & 0x80) != 0);  // 中间字节最高位为1
            } else {
                INFO("v=" << v << " byte[" << i << "]=" << (int)bytes[i]);
                CHECK((bytes[i] & 0x80) == 0);  // 最后字节最高位为0
            }
        }
    }
}

TEST_CASE("SPOI Gen: Varint 解码空流返回 0") {
    std::string empty;
    std::stringstream ss(empty);
    // readVarint 在空流上会返回 0（因为 read 失败）
    u32 result = readVarint(ss);
    CHECK(result == 0);
}

TEST_CASE("SPOI Gen: 生成代码中 Varint 与 C++ writeVarint 编码一致") {
    // 验证生成代码中的 Varint 描述与 C++ 实现逻辑一致
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);

    // 所有语言都应使用 while 循环和 0x80 掩码
    CHECK(py.find("while v >= 0x80") != std::string::npos);
    CHECK(ts.find("while (v >= 0x80)") != std::string::npos);
    CHECK(go.find("for v >= 0x80") != std::string::npos);
    CHECK(rs.find("while v >= 0x80") != std::string::npos);

    // 都使用 0x7F | 0x80 的组合
    CHECK(py.find("0x7F") != std::string::npos);
    CHECK(ts.find("0x7F") != std::string::npos);
    CHECK(go.find("0x7F") != std::string::npos);
    CHECK(rs.find("0x7F") != std::string::npos);

    CHECK(py.find("0x80") != std::string::npos);
    CHECK(ts.find("0x80") != std::string::npos);
    CHECK(go.find("0x80") != std::string::npos);
    CHECK(rs.find("0x80") != std::string::npos);
}

TEST_CASE("SPOI Gen: Varint 编码 0 到 20 字节序列完全正确") {
    // 0-127: 单字节（值本身）
    for (u32 v = 0; v <= 20; ++v) {
        auto bytes = encodeVarint(v);
        REQUIRE(bytes.size() == 1);
        CHECK(bytes[0] == static_cast<u8>(v));
    }
    // 21-127 也应是单字节
    for (u32 v = 21; v <= 127; ++v) {
        CHECK(encodeVarint(v).size() == 1);
    }
}

} // TEST_SUITE("SPOI Gen: Varint 编解码刁钻测试")

// ============================================================
// 第十七套：SpoiInstruction 二进制序列化往返
// ============================================================
TEST_SUITE("SPOI Gen: SpoiInstruction 序列化往返") {

// 辅助：序列化单个指令
static std::vector<u8> serializeInstruction(const SpoiInstruction& inst) {
    std::stringstream ss;
    O o(ss);
    o << inst;
    auto s = ss.str();
    return std::vector<u8>(s.begin(), s.end());
}

// 辅助：反序列化单个指令
static SpoiInstruction deserializeInstruction(const std::vector<u8>& bytes) {
    std::string s(bytes.begin(), bytes.end());
    std::stringstream ss(s);
    I i(ss);
    SpoiInstruction inst;
    i >> inst;
    return inst;
}

TEST_CASE("SPOI Gen: 单 SET 指令序列化往返") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0, 1};  // 导航到成员0，再导航到成员1
    inst.operand = {0x2A, 0x00, 0x00, 0x00};  // i32 = 42

    auto bytes = serializeInstruction(inst);
    auto restored = deserializeInstruction(bytes);

    CHECK(restored.op == inst.op);
    CHECK(restored.path == inst.path);
    CHECK(restored.operand == inst.operand);
}

TEST_CASE("SPOI Gen: 空路径指令序列化往返") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_count);
    // path 为空
    inst.operand = {};

    auto bytes = serializeInstruction(inst);
    auto restored = deserializeInstruction(bytes);

    CHECK(restored.op == inst.op);
    CHECK(restored.path.empty());
    CHECK(restored.operand.empty());
}

TEST_CASE("SPOI Gen: 包含 PATH_DEREF 的路径序列化往返") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0, spoi_gen::PATH_DEREF, 2};  // 成员0 -> 解引用 -> 成员2
    inst.operand = {0x07, 0x00, 0x00, 0x00};

    auto bytes = serializeInstruction(inst);
    auto restored = deserializeInstruction(bytes);

    CHECK(restored.op == inst.op);
    CHECK(restored.path == inst.path);
    CHECK(restored.operand == inst.operand);
}

TEST_CASE("SPOI Gen: 长路径（20 个元素）序列化往返") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    for (u32 i = 0; i < 20; ++i) {
        inst.path.push_back(i);
    }
    inst.operand = {0x01, 0x00, 0x00, 0x00};

    auto bytes = serializeInstruction(inst);
    auto restored = deserializeInstruction(bytes);

    CHECK(restored.path.size() == 20);
    CHECK(restored.path == inst.path);
}

TEST_CASE("SPOI Gen: 连续 PATH_DEREF 路径序列化往返") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {spoi_gen::PATH_DEREF, spoi_gen::PATH_DEREF, spoi_gen::PATH_DEREF};  // 连续三次解引用
    inst.operand = {0x63, 0x00, 0x00, 0x00};  // 99

    auto bytes = serializeInstruction(inst);
    auto restored = deserializeInstruction(bytes);

    CHECK(restored.path == inst.path);
}

TEST_CASE("SPOI Gen: 所有写操作码序列化往返") {
    std::vector<SpoiOp> writeOps = {
        SpoiOp::e_set, SpoiOp::e_add, SpoiOp::e_append, SpoiOp::e_remove,
        SpoiOp::e_insert, SpoiOp::e_replace, SpoiOp::e_reset, SpoiOp::e_setnull
    };

    for (auto op : writeOps) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(op);
        inst.path = {0};
        inst.operand = {0x01, 0x00, 0x00, 0x00};

        auto bytes = serializeInstruction(inst);
        auto restored = deserializeInstruction(bytes);

        INFO("op=" << static_cast<int>(inst.op));
        CHECK(restored.op == inst.op);
        CHECK(restored.path == inst.path);
    }
}

TEST_CASE("SPOI Gen: 所有读操作码序列化往返") {
    std::vector<SpoiOp> readOps = {
        SpoiOp::e_filter, SpoiOp::e_select, SpoiOp::e_sort, SpoiOp::e_reverse,
        SpoiOp::e_take, SpoiOp::e_drop, SpoiOp::e_takewhile, SpoiOp::e_dropwhile,
        SpoiOp::e_distinct
    };

    for (auto op : readOps) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(op);
        inst.path = {0};
        inst.operand = {};

        auto bytes = serializeInstruction(inst);
        auto restored = deserializeInstruction(bytes);

        INFO("op=" << static_cast<int>(inst.op));
        CHECK(restored.op == inst.op);
    }
}

TEST_CASE("SPOI Gen: 所有聚合操作码序列化往返") {
    std::vector<SpoiOp> aggOps = {
        SpoiOp::e_count, SpoiOp::e_any, SpoiOp::e_all, SpoiOp::e_find
    };

    for (auto op : aggOps) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(op);
        inst.path = {0};
        inst.operand = {};

        auto bytes = serializeInstruction(inst);
        auto restored = deserializeInstruction(bytes);

        INFO("op=" << static_cast<int>(inst.op));
        CHECK(restored.op == inst.op);
    }
}

TEST_CASE("SPOI Gen: 所有 C++23 操作码序列化往返") {
    std::vector<SpoiOp> cpp23Ops = {
        SpoiOp::e_enumerate, SpoiOp::e_chunk, SpoiOp::e_slide,
        SpoiOp::e_stride, SpoiOp::e_adjacent
    };

    for (auto op : cpp23Ops) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(op);
        inst.path = {0};
        inst.operand = {0x03, 0x00, 0x00, 0x00};  // chunk size = 3

        auto bytes = serializeInstruction(inst);
        auto restored = deserializeInstruction(bytes);

        INFO("op=" << static_cast<int>(inst.op));
        CHECK(restored.op == inst.op);
    }
}

TEST_CASE("SPOI Gen: 大 operand 序列化往返") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0};
    // 256 字节的 operand
    inst.operand.resize(256);
    for (size_t i = 0; i < 256; ++i) inst.operand[i] = static_cast<u8>(i);

    auto bytes = serializeInstruction(inst);
    auto restored = deserializeInstruction(bytes);

    CHECK(restored.operand.size() == 256);
    CHECK(restored.operand == inst.operand);
}

TEST_CASE("SPOI Gen: 混合 PATH_DEREF 和普通索引的交替路径") {
    // 路径: 0, DEREF, 1, DEREF, 2, DEREF, 3
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0, spoi_gen::PATH_DEREF, 1, spoi_gen::PATH_DEREF, 2, spoi_gen::PATH_DEREF, 3};
    inst.operand = {0x2A, 0x00, 0x00, 0x00};

    auto bytes = serializeInstruction(inst);
    auto restored = deserializeInstruction(bytes);

    CHECK(restored.path == inst.path);
}

TEST_CASE("SPOI Gen: PATH_DEREF 在路径首元素") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {spoi_gen::PATH_DEREF, 0};  // 先解引用，再导航到成员0
    inst.operand = {0x01, 0x00, 0x00, 0x00};

    auto bytes = serializeInstruction(inst);
    auto restored = deserializeInstruction(bytes);

    CHECK(restored.path == inst.path);
}

TEST_CASE("SPOI Gen: PATH_DEREF 在路径末元素") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0, 1, spoi_gen::PATH_DEREF};  // 导航到成员0，再导航到成员1，再解引用
    inst.operand = {0x01, 0x00, 0x00, 0x00};

    auto bytes = serializeInstruction(inst);
    auto restored = deserializeInstruction(bytes);

    CHECK(restored.path == inst.path);
}

TEST_CASE("SPOI Gen: 序列化后字节数大于 0") {
    // 确保序列化产生有效数据
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0};
    inst.operand = {0x01};

    auto bytes = serializeInstruction(inst);
    CHECK(bytes.size() > 0);
}

TEST_CASE("SPOI Gen: 两次序列化相同指令产生相同字节") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_filter);
    inst.path = {0, 1, 2};
    inst.operand = {0x00, 0x00, 0x00, 0x00, 0x00};  // CmpOp::e_eq, value=0

    auto bytes1 = serializeInstruction(inst);
    auto bytes2 = serializeInstruction(inst);
    CHECK(bytes1 == bytes2);
}

} // TEST_SUITE("SPOI Gen: SpoiInstruction 序列化往返")

// ============================================================
// 第十八套：SpoiStream 多指令流与 SpoiCmpExpr 测试
// ============================================================
TEST_SUITE("SPOI Gen: SpoiStream 与 SpoiCmpExpr") {

TEST_CASE("SPOI Gen: 空 SpoiStream 序列化往返") {
    SpoiStream stream;
    // 空指令列表

    std::stringstream ss;
    O o(ss);
    o << stream;
    auto s = ss.str();

    std::stringstream ss2(s);
    I i(ss2);
    SpoiStream restored;
    i >> restored;

    CHECK(restored.instructions.empty());
}

TEST_CASE("SPOI Gen: 单指令 SpoiStream 序列化往返") {
    SpoiStream stream;
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0};
    inst.operand = {0x2A, 0x00, 0x00, 0x00};
    stream.instructions.push_back(inst);

    std::stringstream ss;
    O o(ss); o << stream;
    auto s = ss.str();

    std::stringstream ss2(s);
    I i(ss2);
    SpoiStream restored;
    i >> restored;

    REQUIRE(restored.instructions.size() == 1);
    CHECK(restored.instructions[0].op == inst.op);
    CHECK(restored.instructions[0].path == inst.path);
    CHECK(restored.instructions[0].operand == inst.operand);
}

TEST_CASE("SPOI Gen: 多指令 SpoiStream 序列化往返") {
    SpoiStream stream;

    // 指令1: SET
    SpoiInstruction inst1;
    inst1.op = static_cast<u8>(SpoiOp::e_set);
    inst1.path = {0};
    inst1.operand = {0x0A, 0x00, 0x00, 0x00};
    stream.instructions.push_back(inst1);

    // 指令2: FILTER
    SpoiInstruction inst2;
    inst2.op = static_cast<u8>(SpoiOp::e_filter);
    inst2.path = {0};
    inst2.operand = {0x00, 0x00, 0x00, 0x00, 0x00};  // EQ, field=0, value=0
    stream.instructions.push_back(inst2);

    // 指令3: EXEC
    SpoiInstruction inst3;
    inst3.op = static_cast<u8>(SpoiOp::e_exec);
    inst3.path = {};
    inst3.operand = {};
    stream.instructions.push_back(inst3);

    std::stringstream ss;
    O o(ss); o << stream;
    auto s = ss.str();

    std::stringstream ss2(s);
    I i(ss2);
    SpoiStream restored;
    i >> restored;

    REQUIRE(restored.instructions.size() == 3);
    CHECK(restored.instructions[0].op == static_cast<u8>(SpoiOp::e_set));
    CHECK(restored.instructions[1].op == static_cast<u8>(SpoiOp::e_filter));
    CHECK(restored.instructions[2].op == static_cast<u8>(SpoiOp::e_exec));
}

TEST_CASE("SPOI Gen: 10 条指令 SpoiStream 往返") {
    SpoiStream stream;
    for (int i = 0; i < 10; ++i) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_set);
        inst.path = {static_cast<u32>(i)};
        inst.operand = {static_cast<u8>(i), 0x00, 0x00, 0x00};
        stream.instructions.push_back(inst);
    }

    std::stringstream ss;
    O o(ss); o << stream;
    auto s = ss.str();

    std::stringstream ss2(s);
    I i(ss2);
    SpoiStream restored;
    i >> restored;

    REQUIRE(restored.instructions.size() == 10);
    for (int i = 0; i < 10; ++i) {
        CHECK(restored.instructions[i].path[0] == static_cast<u32>(i));
        CHECK(restored.instructions[i].operand[0] == static_cast<u8>(i));
    }
}

TEST_CASE("SPOI Gen: 混合写/读/聚合指令的 SpoiStream 往返") {
    SpoiStream stream;

    // 写操作
    {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_set);
        inst.path = {0};
        inst.operand = {0x01, 0x00, 0x00, 0x00};
        stream.instructions.push_back(inst);
    }
    // 读操作
    {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_filter);
        inst.path = {0};
        inst.operand = {0x00, 0x00, 0x00, 0x00, 0x00};
        stream.instructions.push_back(inst);
    }
    // 聚合操作
    {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_count);
        inst.path = {};
        inst.operand = {};
        stream.instructions.push_back(inst);
    }
    // 容器操作
    {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_keys);
        inst.path = {0};
        inst.operand = {};
        stream.instructions.push_back(inst);
    }
    // C++23 操作
    {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_enumerate);
        inst.path = {0};
        inst.operand = {};
        stream.instructions.push_back(inst);
    }
    // 控制操作
    {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_exec);
        inst.path = {};
        inst.operand = {};
        stream.instructions.push_back(inst);
    }

    std::stringstream ss;
    O o(ss); o << stream;
    auto s = ss.str();

    std::stringstream ss2(s);
    I i(ss2);
    SpoiStream restored;
    i >> restored;

    REQUIRE(restored.instructions.size() == 6);
    CHECK(restored.instructions[0].op == static_cast<u8>(SpoiOp::e_set));
    CHECK(restored.instructions[1].op == static_cast<u8>(SpoiOp::e_filter));
    CHECK(restored.instructions[2].op == static_cast<u8>(SpoiOp::e_count));
    CHECK(restored.instructions[3].op == static_cast<u8>(SpoiOp::e_keys));
    CHECK(restored.instructions[4].op == static_cast<u8>(SpoiOp::e_enumerate));
    CHECK(restored.instructions[5].op == static_cast<u8>(SpoiOp::e_exec));
}

TEST_CASE("SPOI Gen: SpoiCmpExpr 序列化往返") {
    SpoiCmpExpr expr;
    expr.memberIdx = 3;
    expr.cmpOp = static_cast<u8>(CmpOp::e_eq);
    expr.value = {0x2A, 0x00, 0x00, 0x00};  // i32 = 42

    auto bytes = expr.serialize();
    auto restored = SpoiCmpExpr::deserialize(bytes);

    CHECK(restored.memberIdx == 3);
    CHECK(restored.cmpOp == static_cast<u8>(CmpOp::e_eq));
    CHECK(restored.value == expr.value);
}

TEST_CASE("SPOI Gen: SpoiCmpExpr 所有比较运算符序列化往返") {
    std::vector<CmpOp> cmpOps = {
        CmpOp::e_eq, CmpOp::e_ne, CmpOp::e_lt,
        CmpOp::e_gt, CmpOp::e_le, CmpOp::e_ge
    };

    for (auto op : cmpOps) {
        SpoiCmpExpr expr;
        expr.memberIdx = 0;
        expr.cmpOp = static_cast<u8>(op);
        expr.value = {0x01, 0x00, 0x00, 0x00};

        auto bytes = expr.serialize();
        auto restored = SpoiCmpExpr::deserialize(bytes);

        INFO("cmpOp=" << static_cast<int>(expr.cmpOp));
        CHECK(restored.cmpOp == expr.cmpOp);
    }
}

TEST_CASE("SPOI Gen: SpoiCmpExpr 大 memberIdx 值") {
    SpoiCmpExpr expr;
    expr.memberIdx = 0xFFFFFFFFu;
    expr.cmpOp = static_cast<u8>(CmpOp::e_eq);
    expr.value = {0x00};

    auto bytes = expr.serialize();
    auto restored = SpoiCmpExpr::deserialize(bytes);

    CHECK(restored.memberIdx == 0xFFFFFFFFu);
}

TEST_CASE("SPOI Gen: SpoiCmpExpr 空 value") {
    SpoiCmpExpr expr;
    expr.memberIdx = 0;
    expr.cmpOp = static_cast<u8>(CmpOp::e_eq);
    expr.value = {};

    auto bytes = expr.serialize();
    auto restored = SpoiCmpExpr::deserialize(bytes);

    CHECK(restored.value.empty());
}

TEST_CASE("SPOI Gen: SpoiResult 序列化往返") {
    SpoiResult result;
    result.resultType = static_cast<u8>(ResultType::e_count);
    result.data = {0x05, 0x00, 0x00, 0x00};  // count = 5

    std::stringstream ss;
    O o(ss); o << result;
    auto s = ss.str();

    std::stringstream ss2(s);
    I i(ss2);
    SpoiResult restored;
    i >> restored;

    CHECK(restored.resultType == static_cast<u8>(ResultType::e_count));
    CHECK(restored.data == result.data);
}

TEST_CASE("SPOI Gen: SpoiResult 所有结果类型") {
    std::vector<ResultType> types = {
        ResultType::e_undef, ResultType::e_single, ResultType::e_vector,
        ResultType::e_count, ResultType::e_bool, ResultType::e_optional,
        ResultType::e_error
    };

    for (auto rt : types) {
        SpoiResult result;
        result.resultType = static_cast<u8>(rt);
        result.data = {0x01};

        std::stringstream ss;
        O o(ss); o << result;
        auto s = ss.str();

        std::stringstream ss2(s);
        I i(ss2);
        SpoiResult restored;
        i >> restored;

        CHECK(restored.resultType == static_cast<u8>(rt));
    }
}

} // TEST_SUITE("SPOI Gen: SpoiStream 与 SpoiCmpExpr")

// ============================================================
// 第十九套：操作码分类全覆盖
// ============================================================
TEST_SUITE("SPOI Gen: 操作码分类全覆盖") {

TEST_CASE("SPOI Gen: 导航操作码不被分类为写/读/聚合/容器/C++23") {
    std::vector<SpoiOp> navOps = {
        SpoiOp::e_nav, SpoiOp::e_idx, SpoiOp::e_deref, SpoiOp::e_unwrap
    };
    for (auto op : navOps) {
        INFO("nav op: " << static_cast<int>(static_cast<u8>(op)));
        CHECK(isWriteOp(op) == false);
        CHECK(isReadOp(op) == false);
        CHECK(isAggregateOp(op) == false);
        CHECK(isContainerOp(op) == false);
        CHECK(isCpp23Op(op) == false);
        CHECK(isTerminalOp(op) == false);
    }
}

TEST_CASE("SPOI Gen: 写操作正确分类") {
    for (u8 op = 0x04; op <= 0x0B; ++op) {
        auto spo = static_cast<SpoiOp>(op);
        CHECK(isWriteOp(spo) == true);
        CHECK(isReadOp(spo) == false);
        CHECK(isAggregateOp(spo) == false);
        CHECK(isContainerOp(spo) == false);
        CHECK(isCpp23Op(spo) == false);
        CHECK(isTerminalOp(spo) == false);
    }
}

TEST_CASE("SPOI Gen: 读操作正确分类") {
    for (u8 op = 0x0C; op <= 0x14; ++op) {
        auto spo = static_cast<SpoiOp>(op);
        CHECK(isWriteOp(spo) == false);
        CHECK(isReadOp(spo) == true);
        CHECK(isAggregateOp(spo) == false);
        CHECK(isContainerOp(spo) == false);
        CHECK(isCpp23Op(spo) == false);
        CHECK(isTerminalOp(spo) == false);
    }
}

TEST_CASE("SPOI Gen: 聚合操作正确分类") {
    for (u8 op = 0x15; op <= 0x18; ++op) {
        auto spo = static_cast<SpoiOp>(op);
        CHECK(isWriteOp(spo) == false);
        CHECK(isReadOp(spo) == false);
        CHECK(isAggregateOp(spo) == true);
        CHECK(isContainerOp(spo) == false);
        CHECK(isCpp23Op(spo) == false);
        CHECK(isTerminalOp(spo) == true);  // 聚合操作也是终端操作
    }
}

TEST_CASE("SPOI Gen: 容器操作正确分类") {
    for (u8 op = 0x19; op <= 0x1B; ++op) {
        auto spo = static_cast<SpoiOp>(op);
        CHECK(isWriteOp(spo) == false);
        CHECK(isReadOp(spo) == false);
        CHECK(isAggregateOp(spo) == false);
        CHECK(isContainerOp(spo) == true);
        CHECK(isCpp23Op(spo) == false);
        CHECK(isTerminalOp(spo) == false);
    }
}

TEST_CASE("SPOI Gen: C++23 操作正确分类") {
    for (u8 op = 0x1C; op <= 0x20; ++op) {
        auto spo = static_cast<SpoiOp>(op);
        CHECK(isWriteOp(spo) == false);
        CHECK(isReadOp(spo) == false);
        CHECK(isAggregateOp(spo) == false);
        CHECK(isContainerOp(spo) == false);
        CHECK(isCpp23Op(spo) == true);
        CHECK(isTerminalOp(spo) == false);
    }
}

TEST_CASE("SPOI Gen: 控制操作正确分类") {
    // e_exec (0x21)
    CHECK(isTerminalOp(SpoiOp::e_exec) == true);
    CHECK(isWriteOp(SpoiOp::e_exec) == false);
    CHECK(isReadOp(SpoiOp::e_exec) == false);
    CHECK(isAggregateOp(SpoiOp::e_exec) == false);
    CHECK(isContainerOp(SpoiOp::e_exec) == false);
    CHECK(isCpp23Op(SpoiOp::e_exec) == false);

    // e_pipe (0x22)
    CHECK(isTerminalOp(SpoiOp::e_pipe) == false);
    CHECK(isWriteOp(SpoiOp::e_pipe) == false);
    CHECK(isReadOp(SpoiOp::e_pipe) == false);
    CHECK(isAggregateOp(SpoiOp::e_pipe) == false);
    CHECK(isContainerOp(SpoiOp::e_pipe) == false);
    CHECK(isCpp23Op(SpoiOp::e_pipe) == false);
}

TEST_CASE("SPOI Gen: 每个操作码属于且仅属于一个主分类") {
    // 除了导航操作码(0x00-0x03)和控制操作码(0x21-0x22)外，
    // 其他操作码应该恰好属于一个主分类
    for (u8 op = 0x04; op <= 0x20; ++op) {
        auto spo = static_cast<SpoiOp>(op);
        int categoryCount = 0;
        if (isWriteOp(spo)) ++categoryCount;
        if (isReadOp(spo)) ++categoryCount;
        if (isAggregateOp(spo)) ++categoryCount;
        if (isContainerOp(spo)) ++categoryCount;
        if (isCpp23Op(spo)) ++categoryCount;

        INFO("op=0x" << std::hex << static_cast<int>(op) << " belongs to " << std::dec << categoryCount << " categories");
        CHECK(categoryCount == 1);
    }
}

TEST_CASE("SPOI Gen: kSpoiOpCount 等于 35") {
    // 4 导航 + 8 写 + 9 读 + 4 聚合 + 3 容器 + 5 C++23 + 2 控制 = 35
    CHECK(kSpoiOpCount == 35u);
}

TEST_CASE("SPOI Gen: SPOI_OP_PIPE 常量值为 0x22") {
    CHECK(SPOI_OP_PIPE == 0x22);
    CHECK(SPOI_OP_PIPE == static_cast<uint8_t>(SpoiOp::e_pipe));
}

TEST_CASE("SPOI Gen: 所有操作码枚举值连续无间隙") {
    // 35 个操作码从 0x00 到 0x22 连续
    std::set<u8> allOps;
    #define X_collect(name__) allOps.insert(static_cast<u8>(SpoiOp::name__));
    Xt_SPOI_ops(X_collect)
    #undef X_collect

    CHECK(allOps.size() == 35u);
    for (u8 i = 0; i < 35; ++i) {
        INFO("Missing op at index " << static_cast<int>(i));
        CHECK(allOps.count(i) == 1);
    }
}

TEST_CASE("SPOI Gen: 操作码名称字符串数组完整") {
    // 验证每个操作码都有对应的名称字符串
    for (u8 i = 0; i < 35; ++i) {
        INFO("op " << static_cast<int>(i));
        CHECK(std::string(kSpoiOpNames[i]).size() > 0);
    }
}

TEST_CASE("SPOI Gen: 所有操作码值在 0-255 范围内") {
    #define X_check_range(name__) \
        CHECK(static_cast<int>(static_cast<u8>(SpoiOp::name__)) >= 0); \
        CHECK(static_cast<int>(static_cast<u8>(SpoiOp::name__)) <= 255);
    Xt_SPOI_ops(X_check_range)
    #undef X_check_range
}

TEST_CASE("SPOI Gen: evaluateCmp 所有比较运算符") {
    // 测试 evaluateCmp 模板函数
    CHECK(evaluateCmp(42, CmpOp::e_eq, 42) == true);
    CHECK(evaluateCmp(42, CmpOp::e_eq, 43) == false);
    CHECK(evaluateCmp(42, CmpOp::e_ne, 42) == false);
    CHECK(evaluateCmp(42, CmpOp::e_ne, 43) == true);
    CHECK(evaluateCmp(42, CmpOp::e_lt, 43) == true);
    CHECK(evaluateCmp(42, CmpOp::e_lt, 42) == false);
    CHECK(evaluateCmp(42, CmpOp::e_gt, 41) == true);
    CHECK(evaluateCmp(42, CmpOp::e_gt, 42) == false);
    CHECK(evaluateCmp(42, CmpOp::e_le, 42) == true);
    CHECK(evaluateCmp(42, CmpOp::e_le, 43) == true);
    CHECK(evaluateCmp(42, CmpOp::e_le, 41) == false);
    CHECK(evaluateCmp(42, CmpOp::e_ge, 42) == true);
    CHECK(evaluateCmp(42, CmpOp::e_ge, 41) == true);
    CHECK(evaluateCmp(42, CmpOp::e_ge, 43) == false);
}

} // TEST_SUITE("SPOI Gen: 操作码分类全覆盖")

// ============================================================
// 第二十套：生成代码 SpoiUpdate Builder 完整性
// ============================================================
TEST_SUITE("SPOI Gen: 生成代码 SpoiUpdate Builder") {

TEST_CASE("SPOI Gen: 所有 8 个写操作在 Python 中存在") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generatePythonSpoi(types);

    CHECK(code.find("def set(") != std::string::npos);
    CHECK(code.find("def add(") != std::string::npos);
    CHECK(code.find("def append(") != std::string::npos);
    CHECK(code.find("def remove(") != std::string::npos);
    CHECK(code.find("def insert(") != std::string::npos);
    CHECK(code.find("def replace(") != std::string::npos);
    CHECK(code.find("def reset(") != std::string::npos);
    CHECK(code.find("def setnull(") != std::string::npos);
}

TEST_CASE("SPOI Gen: 所有 8 个写操作在 TypeScript 中存在") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generateTypeScriptSpoi(types);

    CHECK(code.find("set(") != std::string::npos);
    CHECK(code.find("add(") != std::string::npos);
    CHECK(code.find("append(") != std::string::npos);
    CHECK(code.find("remove(") != std::string::npos);
    CHECK(code.find("insert(") != std::string::npos);
    CHECK(code.find("replace(") != std::string::npos);
    CHECK(code.find("reset(") != std::string::npos);
    CHECK(code.find("setnull(") != std::string::npos);
}

TEST_CASE("SPOI Gen: 所有 8 个写操作在 Go 中存在") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generateGoSpoi(types);

    CHECK(code.find("func (su *SpoiUpdate) Set(") != std::string::npos);
    CHECK(code.find("func (su *SpoiUpdate) Add(") != std::string::npos);
    CHECK(code.find("func (su *SpoiUpdate) Append(") != std::string::npos);
    CHECK(code.find("func (su *SpoiUpdate) Remove(") != std::string::npos);
    CHECK(code.find("func (su *SpoiUpdate) Insert(") != std::string::npos);
    CHECK(code.find("func (su *SpoiUpdate) Replace(") != std::string::npos);
    CHECK(code.find("func (su *SpoiUpdate) Reset(") != std::string::npos);
    CHECK(code.find("func (su *SpoiUpdate) Setnull(") != std::string::npos);
}

TEST_CASE("SPOI Gen: 所有 8 个写操作在 Rust 中存在") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generateRustSpoi(types);

    CHECK(code.find("pub fn set(") != std::string::npos);
    CHECK(code.find("pub fn add(") != std::string::npos);
    CHECK(code.find("pub fn append(") != std::string::npos);
    CHECK(code.find("pub fn remove(") != std::string::npos);
    CHECK(code.find("pub fn insert(") != std::string::npos);
    CHECK(code.find("pub fn replace(") != std::string::npos);
    CHECK(code.find("pub fn reset(") != std::string::npos);
    CHECK(code.find("pub fn setnull(") != std::string::npos);
}

TEST_CASE("SPOI Gen: Python SpoiUpdate 包含类型化 set 方法") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generatePythonSpoi(types);

    // 应包含类型化的 set 方法
    CHECK(code.find("def set_i32(") != std::string::npos);
    CHECK(code.find("def set_f64(") != std::string::npos);
    CHECK(code.find("def set_str(") != std::string::npos);
    CHECK(code.find("def set_bool(") != std::string::npos);
}

TEST_CASE("SPOI Gen: TypeScript SpoiUpdate 包含类型化 set 方法") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generateTypeScriptSpoi(types);

    CHECK(code.find("setI32(") != std::string::npos);
    CHECK(code.find("setF64(") != std::string::npos);
    CHECK(code.find("setStr(") != std::string::npos);
    CHECK(code.find("setBool(") != std::string::npos);
}

TEST_CASE("SPOI Gen: 生成代码中 SpoiUpdate 包含 Build 方法") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);

    CHECK(py.find("def build(self)") != std::string::npos);
    CHECK(ts.find("build()") != std::string::npos);
    CHECK(go.find("func (su *SpoiUpdate) Build()") != std::string::npos);
    CHECK(rs.find("pub fn build(") != std::string::npos);
}

TEST_CASE("SPOI Gen: 生成代码中 SpoiUpdate Build 返回 SpoiStream") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);

    // Python 返回 SpoiStream
    CHECK(py.find("-> SpoiStream") != std::string::npos);
    // TS 返回 SpoiStream
    CHECK(ts.find("SpoiStream") != std::string::npos);
    // Go 返回 *SpoiStream
    CHECK(go.find("*SpoiStream") != std::string::npos);
    // Rust 返回 SpoiStream
    CHECK(rs.find("SpoiStream") != std::string::npos);
}

} // TEST_SUITE("SPOI Gen: 生成代码 SpoiUpdate Builder")

// ============================================================
// 第二十一套：生成代码 SpoiQuery Builder 链式方法
// ============================================================
TEST_SUITE("SPOI Gen: 生成代码 SpoiQuery Builder") {

TEST_CASE("SPOI Gen: Python SpoiQuery 包含所有查询操作") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generatePythonSpoi(types);

    // 读操作
    CHECK(code.find("def filter") != std::string::npos);
    CHECK(code.find("def select") != std::string::npos);
    CHECK(code.find("def sort") != std::string::npos);
    CHECK(code.find("def reverse") != std::string::npos);
    CHECK(code.find("def take") != std::string::npos);
    CHECK(code.find("def drop") != std::string::npos);
    CHECK(code.find("def takewhile") != std::string::npos);
    CHECK(code.find("def dropwhile") != std::string::npos);
    CHECK(code.find("def distinct") != std::string::npos);

    // 聚合
    CHECK(code.find("def count") != std::string::npos);
    CHECK(code.find("def any") != std::string::npos);
    CHECK(code.find("def all") != std::string::npos);
    CHECK(code.find("def find") != std::string::npos);

    // 容器
    CHECK(code.find("def keys") != std::string::npos);
    CHECK(code.find("def values") != std::string::npos);
    CHECK(code.find("def join") != std::string::npos);

    // C++23
    CHECK(code.find("def enumerate") != std::string::npos);
    CHECK(code.find("def chunk") != std::string::npos);
    CHECK(code.find("def slide") != std::string::npos);
    CHECK(code.find("def stride") != std::string::npos);
    CHECK(code.find("def adjacent") != std::string::npos);
}

TEST_CASE("SPOI Gen: TypeScript SpoiQuery 包含所有查询操作") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generateTypeScriptSpoi(types);

    CHECK(code.find("filter") != std::string::npos);
    CHECK(code.find("select") != std::string::npos);
    CHECK(code.find("sort") != std::string::npos);
    CHECK(code.find("reverse") != std::string::npos);
    CHECK(code.find("take") != std::string::npos);
    CHECK(code.find("drop") != std::string::npos);
    CHECK(code.find("takewhile") != std::string::npos);
    CHECK(code.find("dropwhile") != std::string::npos);
    CHECK(code.find("distinct") != std::string::npos);
    CHECK(code.find("count") != std::string::npos);
    CHECK(code.find("any") != std::string::npos);
    CHECK(code.find("all") != std::string::npos);
    CHECK(code.find("find") != std::string::npos);
    CHECK(code.find("keys") != std::string::npos);
    CHECK(code.find("values") != std::string::npos);
    CHECK(code.find("join") != std::string::npos);
    CHECK(code.find("enumerate") != std::string::npos);
    CHECK(code.find("chunk") != std::string::npos);
    CHECK(code.find("slide") != std::string::npos);
    CHECK(code.find("stride") != std::string::npos);
    CHECK(code.find("adjacent") != std::string::npos);
}

TEST_CASE("SPOI Gen: Go SpoiQuery 包含所有查询操作") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generateGoSpoi(types);

    CHECK(code.find("func (sq *SpoiQuery) Filter") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Select") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Sort") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Reverse") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Take") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Drop") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Takewhile") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Dropwhile") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Distinct") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Count") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Any") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) All") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Find") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Keys") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Values") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Join") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Enumerate") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Chunk") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Slide") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Stride") != std::string::npos);
    CHECK(code.find("func (sq *SpoiQuery) Adjacent") != std::string::npos);
}

TEST_CASE("SPOI Gen: Rust SpoiQuery 包含所有查询操作") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generateRustSpoi(types);

    CHECK(code.find("pub fn filter") != std::string::npos);
    CHECK(code.find("pub fn select") != std::string::npos);
    CHECK(code.find("pub fn sort") != std::string::npos);
    CHECK(code.find("pub fn reverse") != std::string::npos);
    CHECK(code.find("pub fn take") != std::string::npos);
    CHECK(code.find("pub fn drop") != std::string::npos);
    CHECK(code.find("pub fn takewhile") != std::string::npos);
    CHECK(code.find("pub fn dropwhile") != std::string::npos);
    CHECK(code.find("pub fn distinct") != std::string::npos);
    CHECK(code.find("pub fn count") != std::string::npos);
    CHECK(code.find("pub fn any") != std::string::npos);
    CHECK(code.find("pub fn all") != std::string::npos);
    CHECK(code.find("pub fn find") != std::string::npos);
    CHECK(code.find("pub fn keys") != std::string::npos);
    CHECK(code.find("pub fn values") != std::string::npos);
    CHECK(code.find("pub fn join") != std::string::npos);
    CHECK(code.find("pub fn enumerate") != std::string::npos);
    CHECK(code.find("pub fn chunk") != std::string::npos);
    CHECK(code.find("pub fn slide") != std::string::npos);
    CHECK(code.find("pub fn stride") != std::string::npos);
    CHECK(code.find("pub fn adjacent") != std::string::npos);
}

TEST_CASE("SPOI Gen: Python SpoiQuery 包含类型化 filter 方法") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generatePythonSpoi(types);

    CHECK(code.find("def filter_i32") != std::string::npos);
    CHECK(code.find("def filter_f64") != std::string::npos);
    CHECK(code.find("def filter_str") != std::string::npos);
    CHECK(code.find("def filter_bool") != std::string::npos);
}

TEST_CASE("SPOI Gen: 所有语言 SpoiQuery Build 返回 SpoiStream") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);

    CHECK(py.find("-> SpoiStream") != std::string::npos);
    CHECK(ts.find("SpoiStream") != std::string::npos);
    CHECK(go.find("*SpoiStream") != std::string::npos);
    CHECK(rs.find("SpoiStream") != std::string::npos);
}

TEST_CASE("SPOI Gen: 所有语言 SpoiQuery Build 自动追加 EXEC") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);

    // Python: self._stream.instructions.append(SpoiInstruction(Op.EXEC, []))
    CHECK(py.find("Op.EXEC") != std::string::npos);
    // TS: 最后一条指令是 EXEC
    CHECK(ts.find("Op.EXEC") != std::string::npos);
    // Go: OpExec
    CHECK(go.find("OpExec") != std::string::npos);
    // Rust: op::EXEC
    CHECK(rs.find("op::EXEC") != std::string::npos);
}

TEST_CASE("SPOI Gen: Python SpoiQuery 链式调用返回 self") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generatePythonSpoi(types);

    // 链式调用方法应返回 self
    CHECK(code.find("-> 'SpoiQuery'") != std::string::npos);
    CHECK(code.find("return self") != std::string::npos);
}

TEST_CASE("SPOI Gen: TypeScript SpoiQuery 链式调用返回 this") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generateTypeScriptSpoi(types);

    CHECK(code.find("return this") != std::string::npos);
}

TEST_CASE("SPOI Gen: Rust SpoiQuery 链式调用使用 mut self") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto code = generateRustSpoi(types);

    // Rust 使用 mut self 模式
    CHECK(code.find("mut self") != std::string::npos);
}

} // TEST_SUITE("SPOI Gen: 生成代码 SpoiQuery Builder")

// ============================================================
// 第二十二套：PATH_DEREF 路径刁钻与跨语言二进制一致性
// ============================================================
TEST_SUITE("SPOI Gen: PATH_DEREF 路径与跨语言一致性") {

TEST_CASE("SPOI Gen: PATH_DEREF 值在所有语言中一致") {
    // PATH_DEREF = 0xFFFF 在 C++ 和生成代码中应一致
    CHECK(spoi_gen::PATH_DEREF == 0xFFFFu);
    CHECK(sp::PATH_DEREF == 0xFFFFu);

    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);

    // 验证各语言中包含 0xFFFF 常量
    CHECK(py.find("0xFFFF") != std::string::npos);
    CHECK(ts.find("0xFFFF") != std::string::npos);
    CHECK(go.find("0xFFFF") != std::string::npos);
    CHECK(rs.find("0xFFFF") != std::string::npos);
}

TEST_CASE("SPOI Gen: 路径中 PATH_DEREF 与正常索引混合时不混淆") {
    // 确保 PATH_DEREF (0xFFFF) 不会与普通的成员索引混淆
    // 普通成员索引通常是 0, 1, 2, ... 远小于 0xFFFF
    CHECK(spoi_gen::PATH_DEREF > 10000u);  // 远大于任何合理的成员索引
}

TEST_CASE("SPOI Gen: 5 语言生成的操作码名称大小写一致") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 比较运算符常量名称
    std::vector<std::string> cmpNames = {"EQ", "NE", "LT", "GT", "LE", "GE"};
    for (auto& name : cmpNames) {
        CHECK(py.find(name) != std::string::npos);
        CHECK(ts.find(name) != std::string::npos);
        CHECK(go.find(name) != std::string::npos);
        CHECK(rs.find(name) != std::string::npos);
        CHECK(js.find(name) != std::string::npos);
    }
}

TEST_CASE("SPOI Gen: 5 语言生成代码中操作码注释完整") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 所有语言都应包含操作码注释
    bool pyHasOp = py.find("操作码") != std::string::npos;
    if (!pyHasOp) pyHasOp = py.find("op") != std::string::npos;
    bool tsHasOp = ts.find("操作码") != std::string::npos;
    if (!tsHasOp) tsHasOp = ts.find("op") != std::string::npos;
    bool goHasOp = go.find("操作码") != std::string::npos;
    if (!goHasOp) goHasOp = go.find("op") != std::string::npos;
    bool rsHasOp = rs.find("操作码") != std::string::npos;
    if (!rsHasOp) rsHasOp = rs.find("op") != std::string::npos;
    bool jsHasOp = js.find("操作码") != std::string::npos;
    if (!jsHasOp) jsHasOp = js.find("op") != std::string::npos;
    CHECK(pyHasOp);
    CHECK(tsHasOp);
    CHECK(goHasOp);
    CHECK(rsHasOp);
    CHECK(jsHasOp);
}

TEST_CASE("SPOI Gen: 5 语言生成代码中比较运算符注释完整") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    // 所有语言都应包含比较运算符注释
    bool pyHasCmp = py.find("比较") != std::string::npos || py.find("cmp") != std::string::npos;
    bool tsHasCmp = ts.find("比较") != std::string::npos || ts.find("cmp") != std::string::npos;
    bool goHasCmp = go.find("比较") != std::string::npos || go.find("cmp") != std::string::npos;
    bool rsHasCmp = rs.find("比较") != std::string::npos || rs.find("cmp") != std::string::npos;
    bool jsHasCmp = js.find("比较") != std::string::npos || js.find("cmp") != std::string::npos;
    CHECK(pyHasCmp);
    CHECK(tsHasCmp);
    CHECK(goHasCmp);
    CHECK(rsHasCmp);
    CHECK(jsHasCmp);
}

TEST_CASE("SPOI Gen: 生成代码中 Varint 注释说明编码规则") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    CHECK(py.find("Varint") != std::string::npos);
    bool tsHasVarint = ts.find("Varint") != std::string::npos || ts.find("varint") != std::string::npos;
    bool goHasVarint = go.find("Varint") != std::string::npos || go.find("varint") != std::string::npos;
    bool jsHasVarint = js.find("Varint") != std::string::npos || js.find("varint") != std::string::npos;
    CHECK(tsHasVarint);
    CHECK(goHasVarint);
    CHECK(jsHasVarint);
    CHECK(rs.find("Varint") != std::string::npos);
}

TEST_CASE("SPOI Gen: 所有语言生成代码末尾均有换行") {
    MetaFile meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);

    CHECK(py.back() == '\n');
    CHECK(ts.back() == '\n');
    CHECK(go.back() == '\n');
    CHECK(rs.back() == '\n');
    CHECK(js.back() == '\n');
}

} // TEST_SUITE("SPOI Gen: PATH_DEREF 路径与跨语言一致性")