// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-50 测试：描述符 B1（词汇表 + R1–R5）、field add --opaque、export-meta、check 集成
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（同既有 sp-type 测试做法）。
// 端到端用例走临时目录 + 直接调用 run_cli()，不 fork 进程；
// main() 由 SP_TYPE_CLI_NO_MAIN 关掉（见 tools/sp-type/CMakeLists.txt 末尾）。

#include "sp_type/cli.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/descriptor.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"
#include "sp_type/version_store.hpp"

#include "sp_migrate/sp_migrate.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace sp_type;

// ============================== 最小断言框架 ==============================

static int g_checks = 0;
static int g_failed = 0;

static void report(bool ok, char const* expr, std::string const& what, int line) {
    ++g_checks;
    if (ok) return;
    ++g_failed;
    std::cerr << "  FAIL (line " << line << "): " << (what.empty() ? expr : what.c_str())
              << "   <- " << expr << "\n";
}

#define CHECK(expr) report((expr), #expr, "", __LINE__)
#define CHECK_MSG(expr, what) report((expr), #expr, (what), __LINE__)

static bool contains(std::string const& hay, std::string const& needle) {
    return hay.find(needle) != std::string::npos;
}

static std::string join_args(std::vector<std::string> const& args) {
    std::string s;
    for (std::size_t i = 0; i < args.size(); ++i) s += (i ? " " : "") + args[i];
    return s;
}

// ============================== 临时目录 ==============================

struct TempDir {
    fs::path p;
    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-t50-" + std::to_string(std::random_device{}()) +
                                          "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
    fs::path types_dir() const { return p / "registry" / "types"; }
    fs::path versions_dir() const { return p / "registry" / "versions"; }
    TypeRecord type_of(std::string const& key) const {
        return load_type_file(types_dir() / (key + ".json"));
    }
};

// ============================== 运行一条命令 ==============================

struct RunResult {
    int         code = 0;
    std::string out;
    std::string err;
};

static RunResult run(fs::path const& root, std::vector<std::string> const& args) {
    std::ostringstream o, e;
    RunResult          r;
    r.code = run_cli(args, root, o, e);
    r.out  = o.str();
    r.err  = e.str();
    return r;
}

static RunResult ok_run(fs::path const& root, std::vector<std::string> const& args) {
    RunResult r = run(root, args);
    CHECK_MSG(r.code == kExitOk, "应成功: sp-type " + join_args(args) + "  -> exit " +
                                     std::to_string(r.code) + " / " + r.err);
    return r;
}

// ============================== 构造 TypeRecord（R1–R5 直接调用） ==============================

static TypeRecord make_type(std::string key, std::uint32_t id, std::string cls,
                            std::vector<std::string> aliases = {}) {
    TypeRecord r;
    r.key          = std::move(key);
    r.typeId       = id;
    r.className    = std::move(cls);
    r.aliases      = std::move(aliases);
    r.currentVersion = 1;
    return r;
}

static FieldRecord fld(std::string name, std::string type, bool opaque = false) {
    FieldRecord f;
    f.name      = std::move(name);
    f.type      = std::move(type);
    f.opaqueCpp = opaque;
    return f;
}

// T-42：带稳定字段身份（objectId）的字段，用于 compute_renames 直接调用。
static FieldRecord fld_id(std::string name, std::string type, std::uint32_t objectId) {
    FieldRecord f;
    f.name      = std::move(name);
    f.type      = std::move(type);
    f.objectId  = objectId;
    return f;
}

using RenamePair = std::pair<std::string, std::string>;

static std::string renames_to_string(std::vector<RenamePair> const& rs) {
    std::string s = "{";
    for (std::size_t i = 0; i < rs.size(); ++i) {
        if (i) s += ", ";
        s += "(" + rs[i].first + "->" + rs[i].second + ")";
    }
    return s + "}";
}

// 断言 renames 的完整序列（含顺序，顺序即旧名升序契约）。
static void expect_renames(std::vector<FieldRecord> const& prev,
                           std::vector<FieldRecord> const& curr,
                           std::vector<RenamePair> const& want, std::string const& what) {
    std::vector<RenamePair> const got = compute_renames(prev, curr);
    CHECK_MSG(got == want, what + "：期望 " + renames_to_string(want) + "，实际 " +
                               renames_to_string(got));
}

// T-42：旧快照（无 objectId 键）按 T-11 之前的格式手写落盘。
static void write_legacy_snapshot(fs::path const& file, std::string const& key,
                                  std::uint32_t version, std::uint32_t parentVersion,
                                  std::uint32_t typeId, std::string const& className,
                                  std::uint32_t index,
                                  std::vector<std::pair<std::string, std::string>> const& fields) {
    std::ostringstream js;
    js << "{\"key\":\"" << key << "\",\"version\":" << version
       << ",\"parentVersion\":" << parentVersion << ",\"typeId\":" << typeId
       << ",\"className\":\"" << className << "\",\"index\":" << index << ",\"fields\":[";
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i) js << ",";
        js << "{\"name\":\"" << fields[i].first << "\",\"type\":\"" << fields[i].second
           << "\",\"defaultValue\":\"\",\"opaqueCpp\":false}";
    }
    js << "],\"allowDrop\":[],\"converts\":{}}";
    fs::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << js.str();
}

static sp_migrate::TypeVersionMetaData const* find_meta(
    std::vector<sp_migrate::TypeVersionMetaData> const& metas, std::uint32_t typeId,
    std::uint32_t structVer) {
    for (auto const& m : metas) {
        if (m.typeID == typeId && m.structVer == structVer) return &m;
    }
    return nullptr;
}

static std::vector<TypeRecord> const kNoTypes{};

// 断言「类型字面 -> 期望 desc」
static void expect_desc(std::string const& cpp, std::string const& want,
                        std::vector<TypeRecord> const& types = kNoTypes) {
    DescriptorResult r = describe_cpp_type(cpp, types);
    CHECK_MSG(r.ok(), "应可解析: \"" + cpp + "\" -> " + std::string(to_string(r.error)) + " / " +
                          r.message);
    CHECK_MSG(r.desc == want, "期望 \"" + cpp + "\" -> \"" + want + "\"，实际 \"" + r.desc + "\"");
}

// 断言「类型字面 -> 指定错误」
static void expect_error(std::string const& cpp, DescriptorError want,
                         std::vector<TypeRecord> const& types = kNoTypes) {
    DescriptorResult r = describe_cpp_type(cpp, types);
    CHECK_MSG(r.error == want, "期望 \"" + cpp + "\" -> " + std::string(to_string(want)) +
                                   "，实际 " + std::string(to_string(r.error)) + " / " + r.message);
    CHECK_MSG(!r.message.empty(), "\"" + cpp + "\" 的错误必须带原因文本");
    CHECK_MSG(r.desc.empty(), "失败时不得返回部分 desc（实际 \"" + r.desc + "\"）");
}
// ============================== 测试用例 ==============================

// 1. field add --opaque：落盘 opaqueCpp=true；不带 flag 为 false；--json 可见
static void test_field_add_opaque() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "level", "--type", "i32", "--opaque"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});

    TypeRecord rec = t.type_of("player");
    CHECK(rec.fields.size() == 2);
    if (rec.fields.size() == 2) {
        CHECK_MSG(rec.fields[0].opaqueCpp, "带 --opaque 的字段必须落盘 opaqueCpp=true");
        CHECK_MSG(!rec.fields[1].opaqueCpp, "不带 --opaque 的字段必须保持 false");
    }

    RunResult j = ok_run(t.p, {"field", "list", "player", "--json"});
    CHECK_MSG(contains(j.out, "\"opaqueCpp\": true"), "field list --json 必须可见 opaqueCpp=true");
    CHECK_MSG(contains(j.out, "\"opaqueCpp\": false"), "field list --json 必须可见 opaqueCpp=false");

    // 帮助文本必须提到 --opaque
    RunResult h = run(t.p, {"field", "--help"});
    CHECK(h.code == kExitOk);
    CHECK(contains(h.out, "--opaque"));
}

// 2. §2.1 原子别名逐项断言（含 int、std::uint64_t）
static void test_atom_aliases() {
    struct Case {
        char const* cpp;
        char const* desc;
    } const cases[] = {
        {"u8", "u8"}, {"u16", "u16"}, {"u32", "u32"}, {"u64", "u64"},
        {"sp::u8", "u8"}, {"sp::u16", "u16"}, {"sp::u32", "u32"}, {"sp::u64", "u64"},
        {"std::uint8_t", "u8"}, {"std::uint16_t", "u16"}, {"std::uint32_t", "u32"},
        {"std::uint64_t", "u64"},
        {"i8", "i8"}, {"i16", "i16"}, {"i32", "i32"}, {"i64", "i64"},
        {"sp::i8", "i8"}, {"sp::i16", "i16"}, {"sp::i32", "i32"}, {"sp::i64", "i64"},
        {"std::int8_t", "i8"}, {"std::int16_t", "i16"}, {"std::int32_t", "i32"},
        {"std::int64_t", "i64"}, {"int", "i32"},
        {"f32", "f32"}, {"f64", "f64"}, {"sp::f32", "f32"}, {"sp::f64", "f64"},
        {"float", "f32"}, {"double", "f64"},
        {"bl", "bl"}, {"sp::bl", "bl"}, {"bool", "bl"},
        {"ch", "ch"}, {"ch8", "ch8"}, {"ch16", "ch16"}, {"ch32", "ch32"},
        {"sp::ch", "ch"}, {"sp::ch8", "ch8"}, {"sp::ch16", "ch16"}, {"sp::ch32", "ch32"},
        {"char", "ch"},
        {"std::string", "string"}, {"sp::string", "string"},
        {"sp::path", "path"}, {"std::filesystem::path", "path"},
    };
    for (auto const& c : cases) expect_desc(c.cpp, c.desc);
}

// 3. §2.2 一层容器逐项断言（含空白规范化）
static void test_one_level_containers() {
    expect_desc("std::vector<i32>", "vector:i32");
    expect_desc("std::deque<i32>", "deque:i32");
    expect_desc("std::list<i32>", "list:i32");
    expect_desc("std::forward_list<i32>", "flist:i32");
    expect_desc("std::set<i32>", "set:i32");
    expect_desc("std::unordered_set<i32>", "uset:i32");
    expect_desc("std::optional<i32>", "opt:i32");
    expect_desc("std::atomic<i32>", "atomic:i32");
    expect_desc("std::array<i32,3>", "array:3:i32");
    expect_desc("std::map<std::string,i64>", "map:string,i64");
    expect_desc("std::unordered_map<std::string,i64>", "umap:string,i64");

    // 元素可以是原子别名
    expect_desc("std::vector<std::string>", "vector:string");
    expect_desc("std::vector<bool>", "vector:bl");
    expect_desc("std::optional<std::filesystem::path>", "opt:path");

    // 空白规范化
    expect_desc("std::vector< sp::i32 >", "vector:i32");
    expect_desc(" std::map< std::string , sp::i64 > ", "map:string,i64");
    expect_desc("\tstd::array< i32 , 3 >\n", "array:3:i32");
}

// 4. 嵌套容器 -> UNSUPPORTED_DESCRIPTOR
static void test_nested_containers_unsupported() {
    expect_error("std::vector<std::vector<int>>", DescriptorError::Unsupported);
    expect_error("std::list<std::deque<i32>>", DescriptorError::Unsupported);
    expect_error("std::optional<std::array<i32,2>>", DescriptorError::Unsupported);
    expect_error("std::map<std::string,std::vector<i32>>", DescriptorError::Unsupported);
    // 其它任何模板/类型表达式一律不支持，不得猜测
    expect_error("std::variant<i32,i64>", DescriptorError::Unsupported);
    expect_error("std::pair<i32,i32>", DescriptorError::Unsupported);
}

// 5. 自定义精确匹配 className 与 aliases -> custom:<typeId>
static void test_custom_lookup_exact() {
    std::vector<TypeRecord> types{
        make_type("inv", 42, "game::Inventory", {"Inventory", "Inv"}),
        make_type("player", 7, "Player"),
    };
    expect_desc("game::Inventory", "custom:42", types);
    expect_desc("Inventory", "custom:42", types);
    expect_desc("Inv", "custom:42", types);
    expect_desc("Player", "custom:7", types);
    // 容器元素内同样执行 R1
    expect_desc("std::vector<game::Inventory>", "vector:custom:42", types);
    expect_desc("std::optional<Inv>", "opt:custom:42", types);
    expect_desc("std::map<std::string,game::Inventory>", "map:string,custom:42", types);

    // 精确匹配：trim 后相等，不接受前缀/后缀/大小写变体
    expect_error("game::Inventor", DescriptorError::UnresolvedCustomType, types);
    expect_error("inventory", DescriptorError::UnresolvedCustomType, types);
}

// 6. 两个类型同 className -> AMBIGUOUS_CUSTOM_TYPE（直接构造 TypeRecord 调用函数）
static void test_ambiguous_custom() {
    std::vector<TypeRecord> types{
        make_type("a", 1, "Dup"),
        make_type("b", 2, "Dup"),
    };
    expect_error("Dup", DescriptorError::AmbiguousCustomType, types);

    // className 与另一个类型的 alias 撞名同样歧义（不得取第一个）
    std::vector<TypeRecord> types2{
        make_type("a", 1, "Alpha", {"Beta"}),
        make_type("b", 2, "Beta"),
    };
    expect_error("Beta", DescriptorError::AmbiguousCustomType, types2);

    // 同一类型内部 className 与 alias 相同不算歧义（命中同一记录只算一次）
    std::vector<TypeRecord> types3{make_type("a", 1, "Same", {"Same"})};
    expect_desc("Same", "custom:1", types3);
}
// 7. 未知类型名 -> UNRESOLVED_CUSTOM_TYPE
static void test_unresolved_custom() {
    expect_error("Unknown", DescriptorError::UnresolvedCustomType);
    expect_error("std::vector<Unknown>", DescriptorError::UnresolvedCustomType);
    expect_error("std::map<Unknown,i32>", DescriptorError::UnresolvedCustomType);

    std::vector<TypeRecord> types{make_type("player", 1, "Player")};
    expect_error("Monster", DescriptorError::UnresolvedCustomType, types);
}

// 8. const / & / * -> UNPARSABLE_TYPE_EXPR（R4）
static void test_unparsable_expr() {
    std::vector<TypeRecord> types{make_type("inv", 42, "game::Inventory")};
    expect_error("const game::Inventory&", DescriptorError::UnparsableTypeExpr, types);
    expect_error("game::Inventory*", DescriptorError::UnparsableTypeExpr, types);
    expect_error("const std::string", DescriptorError::UnparsableTypeExpr);
    expect_error("std::vector<const i32>", DescriptorError::UnparsableTypeExpr);
    expect_error("i32&", DescriptorError::UnparsableTypeExpr);
}

// 9. 导出：2 个类型（含 opaque 与 custom 字段）-> 文件存在、可被 sp-migrate 读取
static void test_export_two_types() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"add", "inventory", "--class", "game::Inventory"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    ok_run(t.p, {"field", "add", "player", "inv", "--type", "game::Inventory"});
    ok_run(t.p, {"field", "add", "player", "bag", "--type", "std::vector<game::Inventory>"});
    ok_run(t.p, {"field", "add", "player", "cos", "--type", "i32", "--opaque"});
    ok_run(t.p, {"field", "add", "inventory", "slots", "--type", "i32"});

    fs::path out = t.p / "out" / "versions.dat";
    RunResult r = ok_run(t.p, {"export-meta", "--out", out.string()});
    CHECK_MSG(contains(r.out, "2") && contains(r.out, "类型"), "输出必须报告导出类型数");
    CHECK_MSG(contains(r.out, "跳过"), "输出必须报告跳过 opaque 字段数");

    CHECK_MSG(fs::exists(out), "导出成功必须产生输出文件");
    CHECK_MSG(!fs::exists(out.string() + ".tmp"), "不得残留 .tmp 临时文件");

    sp_migrate::Archive arc = sp_migrate::loadArchiveFile(out.string());
    auto vs = sp_migrate::listVersions(arc);
    CHECK_MSG(vs.size() == 2, "两个 active 类型各一个版本，实际 " + std::to_string(vs.size()));

    auto find_v = [&](std::uint32_t id, std::uint32_t ver) -> sp_migrate::VersionInfo const* {
        for (auto const& v : vs) {
            if (v.typeID == id && v.structVer == ver) return &v;
        }
        return nullptr;
    };
    // typeId 由分配器发出（起点 1001），不硬编码；从登记文件读实际值。
    std::uint32_t const playerId    = t.type_of("player").typeId;
    std::uint32_t const inventoryId = t.type_of("inventory").typeId;
    auto const* pv = find_v(playerId, 1);
    CHECK_MSG(pv != nullptr, "player 应有 typeID=" + std::to_string(playerId) + " / structVer=1");
    if (pv) CHECK_MSG(pv->className == "Player", "player 的 className 必须是 Player");
    auto const* iv = find_v(inventoryId, 1);
    CHECK_MSG(iv != nullptr, "inventory 应有 typeID=" + std::to_string(inventoryId) + " / structVer=1");
    if (iv) CHECK_MSG(iv->className == "game::Inventory", "inventory 的 className 必须原样保留");
}

// 10. 版本：publish 1 -> 改字段 -> publish 2 -> 导出含两个 structVer
static void test_export_versions() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    ok_run(t.p, {"field", "add", "player", "level", "--type", "i32"});
    ok_run(t.p, {"version", "publish", "player", "--version", "1"});
    ok_run(t.p, {"field", "add", "player", "title", "--type", "std::string"});
    ok_run(t.p, {"version", "publish", "player", "--version", "2"});

    fs::path out = t.p / "versions.dat";
    ok_run(t.p, {"export-meta", "--out", out.string()});

    sp_migrate::Archive arc = sp_migrate::loadArchiveFile(out.string());
    auto vs = sp_migrate::listVersions(arc);
    std::uint32_t const playerId = t.type_of("player").typeId;
    bool has1 = false, has2 = false;
    for (auto const& v : vs) {
        if (v.typeID != playerId) continue;
        if (v.structVer == 1) has1 = true;
        if (v.structVer == 2) has2 = true;
    }
    CHECK_MSG(has1, "导出必须包含 structVer=1（已发布快照优先）");
    CHECK_MSG(has2, "导出必须包含 structVer=2");
}

// 11. 不支持字段：export exit 1 且无输出文件；check exit 3 且含「描述符错误」
static void test_unsupported_blocks_export_and_check() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "bad", "--type", "std::vector<std::vector<int>>"});

    fs::path out = t.p / "versions.dat";
    RunResult e = run(t.p, {"export-meta", "--out", out.string()});
    CHECK_MSG(e.code == kExitError, "不支持字段必须让 export-meta 退出码 1，实际 " +
                                        std::to_string(e.code));
    CHECK_MSG(!fs::exists(out), "任一错误时不得写输出文件");
    CHECK_MSG(!fs::exists(out.string() + ".tmp"), "失败时不得残留 .tmp");
    CHECK_MSG(contains(e.out, "描述符错误"), "export-meta 必须输出描述符错误");

    RunResult c = run(t.p, {"check"});
    CHECK_MSG(c.code == kExitCheckFailed, "check 必须因描述符错误退出 3，实际 " +
                                              std::to_string(c.code));
    CHECK_MSG(contains(c.out, "描述符错误"), "check 输出必须包含「描述符错误」");
    CHECK_MSG(contains(c.out, "player.bad"), "check 输出必须定位到 key.field");

    // opaque 字段不参与描述符：同一非法类型标成 opaque 后必须被跳过
    TempDir t2;
    ok_run(t2.p, {"init"});
    ok_run(t2.p, {"add", "player", "--class", "Player"});
    ok_run(t2.p, {"field", "add", "player", "raw", "--type", "std::vector<std::vector<int>>",
                  "--opaque"});
    fs::path out2 = t2.p / "versions.dat";
    RunResult e2 = run(t2.p, {"export-meta", "--out", out2.string()});
    CHECK_MSG(e2.code == kExitOk, "opaque 字段必须被跳过（不报描述符错误），实际 " +
                                      std::to_string(e2.code) + " / " + e2.out);
    CHECK(fs::exists(out2));

    // descriptor_problems：只报告非 opaque 字段，并带规范文案
    TypeRecord rec = make_type("player", 1, "Player");
    rec.fields.push_back(fld("bad", "std::vector<std::vector<int>>", false));
    rec.fields.push_back(fld("raw", "std::vector<std::vector<int>>", true));
    auto ps = descriptor_problems({rec});
    CHECK_MSG(ps.size() == 1, "只有非 opaque 字段应计入描述符错误");
    if (ps.size() == 1) {
        CHECK_MSG(contains(ps[0], "描述符错误"), "文案必须含「描述符错误」");
        CHECK_MSG(contains(ps[0], "player.bad"), "文案必须含 key.field");
    }
}

// 12. export-meta --dry-run：无文件产生、不建目录
static void test_export_dry_run() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});

    fs::path out = t.p / "dry" / "versions.dat";
    RunResult r = ok_run(t.p, {"export-meta", "--out", out.string(), "--dry-run"});
    CHECK_MSG(!fs::exists(out), "dry-run 不得产生输出文件");
    CHECK_MSG(!fs::exists(out.parent_path()), "dry-run 不得创建输出目录");
    CHECK_MSG(contains(r.out, "dry-run") || contains(r.out, "未写盘"), "dry-run 必须明确告知未写盘");

    // 参数：缺少 --out 是用法错误
    CHECK(run(t.p, {"export-meta"}).code == kExitUsage);
    // 帮助可用
    RunResult h = run(t.p, {"export-meta", "--help"});
    CHECK(h.code == kExitOk);
    CHECK(contains(h.out, "--out"));
}

// 13. 词汇表覆盖既有测试使用的裸类型名：render + check 必须全绿
static void test_existing_aliases_check_green() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    ok_run(t.p, {"field", "add", "player", "level", "--type", "i32"});
    ok_run(t.p, {"field", "add", "player", "sp_level", "--type", "sp::i32"});
    ok_run(t.p, {"field", "add", "player", "hp", "--type", "int"});
    ok_run(t.p, {"field", "add", "player", "big", "--type", "std::uint64_t"});
    ok_run(t.p, {"field", "add", "player", "u", "--type", "u32"});
    ok_run(t.p, {"field", "add", "player", "m", "--type", "i64"});

    ok_run(t.p, {"render"});
    RunResult c = run(t.p, {"check"});
    CHECK_MSG(c.code == kExitOk, "既有裸类型名必须全部被词汇表覆盖，check 应通过，实际 " +
                                     std::to_string(c.code) + " / " + c.out);
}

// ============================== T-42：B2 自动 renames ==============================

// 14. compute_renames 纯函数：按 objectId 配对，只对「同名 id、名字变化」产生记录
static void test_compute_renames() {
    // 同 objectId 改名 -> 一对
    expect_renames({fld_id("a", "i32", 1), fld_id("b", "i32", 2)},
                   {fld_id("x", "i32", 1), fld_id("b", "i32", 2)}, {{"a", "x"}},
                   "同 objectId 改名");

    // 新增 / 删除 / 调序 / 改类型 -> 不产生 rename
    expect_renames({fld_id("a", "i32", 1)},
                   {fld_id("a", "i32", 1), fld_id("c", "i32", 3)}, {}, "新增字段");
    expect_renames({fld_id("a", "i32", 1), fld_id("b", "i32", 2)}, {fld_id("a", "i32", 1)},
                   {}, "删除字段");
    expect_renames({fld_id("a", "i32", 1), fld_id("b", "i32", 2)},
                   {fld_id("b", "i32", 2), fld_id("a", "i32", 1)}, {}, "调序");
    expect_renames({fld_id("a", "i32", 1)}, {fld_id("a", "i64", 1)}, {}, "改类型");

    // objectId == 0 不参与
    expect_renames({fld_id("a", "i32", 0)}, {fld_id("x", "i32", 0)}, {}, "objectId=0");
    expect_renames({fld_id("a", "i32", 0), fld_id("b", "i32", 2)},
                   {fld_id("x", "i32", 0), fld_id("y", "i32", 2)}, {{"b", "y"}},
                   "仅非 0 id 参与");

    // 输出按旧名升序（确定性），与输入顺序无关
    expect_renames({fld_id("m", "i32", 1), fld_id("a", "i32", 2), fld_id("z", "i32", 3)},
                   {fld_id("n", "i32", 1), fld_id("aa", "i32", 2), fld_id("z", "i32", 3)},
                   {{"a", "aa"}, {"m", "n"}}, "按旧名升序");
}

// 15. 端到端：publish v1(a,b) -> rename a->x -> publish v2 -> v2.renames == {("a","x")}
static void test_export_renames_end_to_end() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "a", "--type", "i32"});
    ok_run(t.p, {"field", "add", "player", "b", "--type", "i32"});
    ok_run(t.p, {"version", "publish", "player", "--version", "1"});
    ok_run(t.p, {"field", "rename", "player", "a", "--new", "x"});
    ok_run(t.p, {"version", "publish", "player", "--version", "2"});

    TypeRecord const         rec = t.type_of("player");
    VersionStore             store(t.versions_dir());
    std::vector<std::string> errors;
    auto metas = build_version_metadata({rec}, store, errors);
    CHECK_MSG(errors.empty(), "无错误时 errors 必须为空");
    CHECK_MSG(metas.size() == 2, "两个已发布快照应各生成一条，实际 " +
                                     std::to_string(metas.size()));

    auto const* v1 = find_meta(metas, rec.typeId, 1);
    auto const* v2 = find_meta(metas, rec.typeId, 2);
    CHECK_MSG(v1 != nullptr, "必须有 v1 条目");
    CHECK_MSG(v2 != nullptr, "必须有 v2 条目");
    if (v1) CHECK_MSG(v1->renames.empty(), "首版 renames 必须为空");
    if (v2) {
        CHECK_MSG((v2->renames == std::vector<RenamePair>{{"a", "x"}}),
                  "v2.renames 必须是 (a->x)，实际 " + renames_to_string(v2->renames));
    }

    // 存档仍可被 sp-migrate 读取
    fs::path out = t.p / "versions.dat";
    ok_run(t.p, {"export-meta", "--out", out.string()});
    CHECK(fs::exists(out));
    sp_migrate::Archive arc = sp_migrate::loadArchiveFile(out.string());
    CHECK_MSG(sp_migrate::listVersions(arc).size() == 2,
              "导出存档应包含两个 structVer");
}

// 16. 交换名：a->tmp、b->a、tmp->b -> (a->b) 与 (b->a)，按旧名升序
static void test_export_renames_swap() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "a", "--type", "i32"});
    ok_run(t.p, {"field", "add", "player", "b", "--type", "i32"});
    ok_run(t.p, {"version", "publish", "player", "--version", "1"});
    ok_run(t.p, {"field", "rename", "player", "a", "--new", "tmp"});
    ok_run(t.p, {"field", "rename", "player", "b", "--new", "a"});
    ok_run(t.p, {"field", "rename", "player", "tmp", "--new", "b"});
    ok_run(t.p, {"version", "publish", "player", "--version", "2"});

    TypeRecord const         rec = t.type_of("player");
    VersionStore             store(t.versions_dir());
    std::vector<std::string> errors;
    auto metas = build_version_metadata({rec}, store, errors);
    CHECK_MSG(errors.empty(), "无错误时 errors 必须为空");
    auto const* v2 = find_meta(metas, rec.typeId, 2);
    CHECK_MSG(v2 != nullptr, "必须有 v2 条目");
    if (v2) {
        std::vector<RenamePair> const want{{"a", "b"}, {"b", "a"}};
        CHECK_MSG(v2->renames == want, "交换名必须得到 (a->b),(b->a)，实际 " +
                                           renames_to_string(v2->renames));
    }
}

// 17. 无快照：只用当前记录 -> renames 空
static void test_build_metadata_no_snapshot() {
    TempDir t;
    TypeRecord rec = make_type("player", 1001, "Player");
    rec.currentVersion = 1;
    rec.fields         = {fld_id("a", "i32", 1), fld_id("b", "i32", 2)};

    VersionStore             store(t.versions_dir());
    std::vector<std::string> errors;
    auto metas = build_version_metadata({rec}, store, errors);
    CHECK_MSG(errors.empty(), "无快照导出不应有错误");
    CHECK_MSG(metas.size() == 1, "无快照应只生成当前记录一条");
    if (metas.size() == 1) {
        CHECK_MSG(metas[0].structVer == 1, "无快照 structVer 应取 currentVersion");
        CHECK_MSG(metas[0].renames.empty(), "无快照 renames 必须为空");
    }
}

// 18. 旧快照兼容：缺 objectId 的快照可读（id=0）、导出成功、renames 保守为空
static void test_build_metadata_legacy_snapshot() {
    TempDir t;
    write_legacy_snapshot(t.versions_dir() / "player" / "1.json", "player", 1, 0, 1001,
                          "Player", 1, {{"a", "i32"}, {"b", "i32"}});
    write_legacy_snapshot(t.versions_dir() / "player" / "2.json", "player", 2, 1, 1001,
                          "Player", 2, {{"x", "i32"}, {"b", "i32"}});

    VersionStore store(t.versions_dir());
    for (std::uint32_t v : {1u, 2u}) {
        VersionSnapshot const snap = store.load("player", v);
        for (auto const& f : snap.fields) {
            CHECK_MSG(f.objectId == 0, "旧快照缺 objectId 时必须读成 0（版本 " +
                                           std::to_string(v) + " 字段 " + f.name + "）");
        }
    }

    TypeRecord rec = make_type("player", 1001, "Player");
    rec.currentVersion = 2;
    rec.fields         = {fld_id("x", "i32", 1), fld_id("b", "i32", 2)};

    std::vector<std::string> errors;
    auto metas = build_version_metadata({rec}, store, errors);
    CHECK_MSG(errors.empty(), "旧快照应可正常读取");
    CHECK_MSG(metas.size() == 2, "两个旧快照应各生成一条");
    for (auto const& m : metas) {
        CHECK_MSG(m.renames.empty(), "旧快照无身份，renames 必须保守为空（structVer " +
                                         std::to_string(m.structVer) + "）");
    }

    // 导出仍成功，且存档可被 sp-migrate 读取
    fs::path out = t.p / "legacy.dat";
    ExportStats stats = export_versions_dat({rec}, store, out, false);
    CHECK_MSG(stats.errors.empty(), "旧快照导出不得报错");
    CHECK_MSG(fs::exists(out), "旧快照也必须生成输出文件");
    sp_migrate::Archive arc = sp_migrate::loadArchiveFile(out.string());
    CHECK_MSG(sp_migrate::listVersions(arc).size() == 2, "旧快照存档应含两个版本");
}

// ============================== main ==============================

int main() {
    std::cout << "sp-type T-50 descriptor tests\n";

    struct {
        char const* name;
        void (*fn)();
    } const cases[] = {
        {"field add --opaque", test_field_add_opaque},
        {"原子别名", test_atom_aliases},
        {"一层容器", test_one_level_containers},
        {"嵌套容器", test_nested_containers_unsupported},
        {"自定义精确匹配", test_custom_lookup_exact},
        {"歧义自定义", test_ambiguous_custom},
        {"未解析自定义", test_unresolved_custom},
        {"不可解析表达式", test_unparsable_expr},
        {"导出两类型", test_export_two_types},
        {"导出多版本", test_export_versions},
        {"不支持阻断", test_unsupported_blocks_export_and_check},
        {"导出 dry-run", test_export_dry_run},
        {"既有别名兼容", test_existing_aliases_check_green},
        {"compute_renames", test_compute_renames},
        {"导出自动 renames", test_export_renames_end_to_end},
        {"交换名 renames", test_export_renames_swap},
        {"无快照 renames", test_build_metadata_no_snapshot},
        {"旧快照兼容", test_build_metadata_legacy_snapshot},
    };

    for (auto const& c : cases) {
        std::cout << "[" << c.name << "]\n";
        try {
            c.fn();
        } catch (std::exception const& e) {
            ++g_failed;
            std::cerr << "  FAIL: 未捕获异常: " << e.what() << "\n";
        }
    }

    std::cout << (g_failed == 0 ? "全部通过" : "存在失败") << ": " << (g_checks - g_failed) << "/"
              << g_checks << " 项检查通过\n";
    return g_failed == 0 ? 0 : 1;
}
