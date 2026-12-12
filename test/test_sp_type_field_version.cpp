// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T4 测试：field 子命令、version 子命令（含 publish 六条校验）、init/check 的版本配套
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（同 T1/T2/T3/T5 做法）。
// 端到端用例走临时目录 + 直接调用 run_cli()，不 fork 进程；
// main() 由 SP_TYPE_CLI_NO_MAIN 关掉（见 tools/sp-type/CMakeLists.txt 末尾）。

#include "sp_type/cli.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"
#include "sp_type/version_store.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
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

// JSON 往返后整数可能落在 Uint 或 Int，比较数值本身而不比较 type 标签。
static bool json_is_u64(sp::JsonVal const& v, unsigned long long expect) {
    if (v.type == sp::JsonVal::Uint) return v.uVal == expect;
    if (v.type == sp::JsonVal::Int) {
        return v.iVal >= 0 && static_cast<unsigned long long>(v.iVal) == expect;
    }
    return false;
}

// ============================== 临时目录 ==============================

struct TempDir {
    fs::path p;
    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-t4-" + std::to_string(std::random_device{}()) +
                                          "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
    fs::path types_dir() const { return p / "registry" / "types"; }
    fs::path versions_dir() const { return p / "registry" / "versions"; }
    fs::path generated_dir() const { return p / "generated"; }
    fs::path snapshot(std::string const& key, unsigned n) const {
        return versions_dir() / key / (std::to_string(n) + ".json");
    }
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

// 期望成功；失败时把命令行也打出来，便于定位
static RunResult ok_run(fs::path const& root, std::vector<std::string> const& args) {
    RunResult r = run(root, args);
    CHECK_MSG(r.code == kExitOk, "应成功: sp-type " + join_args(args) + "  -> exit " +
                                     std::to_string(r.code) + " / " + r.err);
    return r;
}

static std::string read_all(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// 建一个含 player 类型（name/level 两个字段）的小工程
static void setup_player(TempDir const& t) {
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string", "--default", "\"\""});
    ok_run(t.p, {"field", "add", "player", "level", "--type", "i32", "--default", "0"});
}

// ============================== 测试用例 ==============================

// 1. 帮助与参数错误
static void test_help() {
    TempDir t;

    RunResult h = run(t.p, {"field", "--help"});
    CHECK(h.code == kExitOk);
    CHECK(contains(h.out, "0-based"));
    CHECK(contains(h.out, "--allow-drop"));

    h = run(t.p, {"version", "--help"});
    CHECK(h.code == kExitOk);
    CHECK(contains(h.out, "registry/versions/<key>/<N>.json"));
    CHECK(contains(h.out, "publish"));

    // 分组命令的子命令 --help 也要能出（不崩）
    h = run(t.p, {"version", "publish", "--help"});
    CHECK(h.code == kExitOk);
    CHECK(contains(h.out, "版本号必须连续"));

    // 未知子命令 / 缺参数 → 用法错误（2）
    CHECK(run(t.p, {"field", "bogus"}).code == kExitUsage);
    CHECK(run(t.p, {"version", "bogus"}).code == kExitUsage);
    CHECK(run(t.p, {"field"}).code == kExitUsage);
    CHECK(run(t.p, {"version"}).code == kExitUsage);
    CHECK(run(t.p, {"field", "list"}).code == kExitUsage);
    CHECK(run(t.p, {"version", "show", "player"}).code == kExitUsage);
    CHECK(run(t.p, {"field", "add", "player", "x"}).code == kExitUsage);  // 缺 --type
}

// 2. field 全部子命令
static void test_field_commands() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});

    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string", "--default", "\"\""});
    ok_run(t.p, {"field", "add", "player", "level", "--type", "i32", "--default", "0"});

    // 重复字段名 → 拒绝
    RunResult r = run(t.p, {"field", "add", "player", "name", "--type", "i32"});
    CHECK(r.code == kExitUsage);
    CHECK(contains(r.err, "已存在"));

    // list 文本 + JSON
    r = ok_run(t.p, {"field", "list", "player"});
    CHECK(contains(r.out, "name"));
    CHECK(contains(r.out, "level"));
    CHECK(contains(r.out, "std::string"));

    r = ok_run(t.p, {"field", "list", "player", "--json"});
    sp::JsonVal j = sp::JsonVal::parse(r.out);
    CHECK(j.type == sp::JsonVal::Object);
    CHECK(j["fields"].type == sp::JsonVal::Array);
    CHECK(j["fields"].arrVal.size() == 2);
    CHECK(json_is_u64(j["currentVersion"], 1));

    // move：0-based 下标
    ok_run(t.p, {"field", "move", "player", "level", "--to", "0"});
    r = ok_run(t.p, {"field", "list", "player", "--json"});
    j = sp::JsonVal::parse(r.out);
    CHECK(j["fields"][std::size_t(0)]["name"].strVal == "level");
    CHECK(j["fields"][std::size_t(1)]["name"].strVal == "name");

    // 越界 → 拒绝
    r = run(t.p, {"field", "move", "player", "level", "--to", "2"});
    CHECK(r.code == kExitUsage);
    CHECK(contains(r.err, "越界"));
    CHECK(run(t.p, {"field", "move", "player", "level", "--to", "abc"}).code == kExitUsage);
    CHECK(run(t.p, {"field", "move", "player", "nope", "--to", "0"}).code == kExitUsage);

    // rename
    ok_run(t.p, {"field", "rename", "player", "level", "--new", "lvl"});
    r = ok_run(t.p, {"field", "list", "player", "--json"});
    j = sp::JsonVal::parse(r.out);
    CHECK(j["fields"][std::size_t(0)]["name"].strVal == "lvl");
    // 目标名冲突 → 拒绝
    r = run(t.p, {"field", "rename", "player", "name", "--new", "lvl"});
    CHECK(r.code == kExitUsage);
    CHECK(contains(r.err, "冲突"));

    // set-default（--default "" 是合法值，必须能与「没给」区分）
    ok_run(t.p, {"field", "set-default", "player", "lvl", "--default", "7"});
    r = ok_run(t.p, {"field", "list", "player", "--json"});
    j = sp::JsonVal::parse(r.out);
    CHECK(j["fields"][std::size_t(0)]["defaultValue"].strVal == "7");
    CHECK(run(t.p, {"field", "set-default", "player", "lvl"}).code == kExitUsage);

    // set-type：非安全转换时给出发布提示
    r = ok_run(t.p, {"field", "set-type", "player", "lvl", "--type", "i64"});
    CHECK(contains(r.out, "内置安全转换") || contains(r.out, "i64"));
    CHECK(run(t.p, {"field", "set-type", "player", "lvl", "--type", "x", "--convert", "bad name"})
              .code == kExitUsage);

    // remove：不带 --allow-drop 一律拒绝（防误删闸门）
    r = run(t.p, {"field", "remove", "player", "lvl"});
    CHECK(r.code == kExitUsage);
    CHECK(contains(r.err, "--allow-drop"));
    CHECK(run(t.p, {"field", "list", "player", "--json"}).out.find("lvl") != std::string::npos);

    ok_run(t.p, {"field", "remove", "player", "lvl", "--allow-drop"});
    r = ok_run(t.p, {"field", "list", "player", "--json"});
    j = sp::JsonVal::parse(r.out);
    CHECK(j["fields"].arrVal.size() == 1);

    // 字段编辑不自动 bump currentVersion
    CHECK(t.type_of("player").currentVersion == 1);
    // 未找到类型
    CHECK(run(t.p, {"field", "list", "nobody"}).code == kExitError);
}

// 3. 主流程：首次发布 → 未声明丢弃的发布被拒 → 声明后成功 → 重复/跳号被拒
static void test_version_main_flow() {
    TempDir t;
    setup_player(t);

    // 首次发布
    RunResult r = ok_run(t.p, {"version", "publish", "player", "--version", "1"});
    CHECK(contains(r.out, "已发布"));
    CHECK(fs::exists(t.snapshot("player", 1)));
    CHECK(t.type_of("player").currentVersion == 1);

    sp::JsonVal snap = sp::JsonVal::parse(read_all(t.snapshot("player", 1)));
    CHECK(json_is_u64(snap["version"], 1));
    CHECK(json_is_u64(snap["parentVersion"], 0));
    CHECK(json_is_u64(snap["index"], 1));
    CHECK(snap["fields"].arrVal.size() == 2);

    // 工作字段继续变化
    ok_run(t.p, {"field", "add", "player", "title", "--type", "std::string", "--default", "\"\""});
    ok_run(t.p, {"field", "remove", "player", "level", "--allow-drop"});

    // preview 必须标出「将填默认值 / 将丢弃」
    r = ok_run(t.p, {"version", "preview", "player", "--from", "1"});
    CHECK(contains(r.out, "title"));
    CHECK(contains(r.out, "level"));
    CHECK(contains(r.out, "将填默认值"));
    CHECK(contains(r.out, "将丢弃"));
    CHECK(contains(r.out, "--allow-drop level"));

    // 拒绝路径 1：删了字段但发布时没声明 --allow-drop
    r = run(t.p, {"version", "publish", "player", "--version", "2"});
    CHECK(r.code == kExitError);
    CHECK(contains(r.err, "level"));
    CHECK(!fs::exists(t.snapshot("player", 2)));  // 失败不写任何文件

    // 加了声明才成功
    r = ok_run(t.p,
               {"version", "publish", "player", "--version", "2", "--allow-drop", "level"});
    CHECK(fs::exists(t.snapshot("player", 2)));
    CHECK(t.type_of("player").currentVersion == 2);

    snap = sp::JsonVal::parse(read_all(t.snapshot("player", 2)));
    CHECK(json_is_u64(snap["parentVersion"], 1));
    CHECK(json_is_u64(snap["index"], 2));
    CHECK(snap["allowDrop"].arrVal.size() == 1);
    CHECK(snap["allowDrop"].arrVal[0].strVal == "level");  // 审计线索落盘

    // 拒绝路径 2：同版本号重复发布（快照只追加、不覆盖）
    r = run(t.p, {"version", "publish", "player", "--version", "2"});
    CHECK(r.code == kExitError);
    CHECK(contains(r.err, "版本已存在"));

    // 拒绝路径 3：跳号
    r = run(t.p, {"version", "publish", "player", "--version", "4"});
    CHECK(r.code == kExitError);
    CHECK(contains(r.err, "连续"));
    CHECK(!fs::exists(t.snapshot("player", 4)));

    // diff / show / list
    r = ok_run(t.p, {"version", "diff", "player", "--from", "1", "--to", "2"});
    CHECK(contains(r.out, "title"));
    CHECK(contains(r.out, "level"));

    r = ok_run(t.p, {"version", "show", "player", "1", "--json"});
    sp::JsonVal s1 = sp::JsonVal::parse(r.out);
    CHECK(json_is_u64(s1["version"], 1));
    CHECK(s1["fields"].arrVal.size() == 2);

    r = ok_run(t.p, {"version", "list", "player"});
    CHECK(contains(r.out, "共 2 个已发布版本"));
    CHECK(contains(r.out, "allow-drop: level"));

    // 不存在的版本
    CHECK(run(t.p, {"version", "show", "player", "9"}).code == kExitError);
    CHECK(run(t.p, {"version", "show", "player", "abc"}).code == kExitUsage);
}

// 4. 类型变化校验：内置安全转换放行，其它必须 --convert
static void test_version_type_change() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "score", "--class", "Score"});
    ok_run(t.p, {"field", "add", "score", "v", "--type", "std::string"});
    ok_run(t.p, {"version", "publish", "score", "--version", "1"});

    // 非安全转换：没有 --convert 必须失败
    ok_run(t.p, {"field", "set-type", "score", "v", "--type", "u32"});
    RunResult r = run(t.p, {"version", "publish", "score", "--version", "2"});
    CHECK(r.code == kExitError);
    CHECK(contains(r.err, "convert"));
    CHECK(contains(r.err, "v"));

    // 带 --convert 声明后成功，且声明落盘
    r = ok_run(t.p, {"version", "publish", "score", "--version", "2", "--convert", "v=score_v2"});
    sp::JsonVal snap = sp::JsonVal::parse(read_all(t.snapshot("score", 2)));
    CHECK(snap["converts"]["v"].strVal == "score_v2");

    // preview 也要提示需要转换
    ok_run(t.p, {"field", "set-type", "score", "v", "--type", "std::string"});
    r = ok_run(t.p, {"version", "preview", "score", "--from", "2"});
    CHECK(contains(r.out, "需转换"));
    CHECK(contains(r.out, "--convert v="));

    // 内置安全转换（i32 -> i64）不需要声明
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "m", "--class", "M"});
    ok_run(t.p, {"field", "add", "m", "n", "--type", "i32"});
    ok_run(t.p, {"version", "publish", "m", "--version", "1"});
    ok_run(t.p, {"field", "set-type", "m", "n", "--type", "i64"});
    ok_run(t.p, {"version", "publish", "m", "--version", "2"});
    CHECK(fs::exists(t.snapshot("m", 2)));

    // --convert 格式错误 / 规则名非法 → 用法错误
    CHECK(run(t.p, {"version", "publish", "m", "--version", "3", "--convert", "nope"}).code ==
          kExitUsage);
    CHECK(run(t.p, {"version", "publish", "m", "--version", "3", "--convert", "n=bad rule"}).code ==
          kExitUsage);
}

// 5. 声明了但没发生对应变化 → 只警告不失败（决策 §校验规则 5）
static void test_version_unused_declarations() {
    TempDir t;
    setup_player(t);
    ok_run(t.p, {"version", "publish", "player", "--version", "1"});

    RunResult r =
        ok_run(t.p, {"version", "publish", "player", "--version", "2", "--allow-drop", "ghost"});
    CHECK(contains(r.out, "警告"));
    CHECK(fs::exists(t.snapshot("player", 2)));

    r = ok_run(t.p, {"version", "publish", "player", "--version", "3", "--convert", "ghost=rule_x"});
    CHECK(contains(r.out, "警告"));
}

// 6. init 建 versions 目录；check 报「未发布变化」为提示、currentVersion 不一致为错误
static void test_init_and_check() {
    TempDir t;
    ok_run(t.p, {"init"});
    CHECK(fs::is_directory(t.versions_dir()));

    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    ok_run(t.p, {"render"});
    ok_run(t.p, {"version", "publish", "player", "--version", "1"});

    // 未发布变化：提示，但 check 仍然通过
    ok_run(t.p, {"field", "add", "player", "title", "--type", "std::string"});
    ok_run(t.p, {"render"});
    RunResult r = ok_run(t.p, {"check"});
    CHECK(contains(r.out, "未发布变化"));
    CHECK(!contains(r.out, "错误:"));

    // currentVersion 手工改坏 → check 必须报不一致（exit 3）
    TypeRecord rec = t.type_of("player");
    rec.currentVersion = 5;
    save_type_file(t.types_dir() / "player.json", rec);
    r = run(t.p, {"check"});
    CHECK(r.code == kExitCheckFailed);
    CHECK(contains(r.out, "不一致"));
}

// 7. VersionStore 只追加：同版本号二次写入必须抛
static void test_store_append_only() {
    TempDir t;
    VersionStore store(t.versions_dir());

    CHECK(store.latest("player") == 0);
    CHECK(store.versions("player").empty());

    VersionSnapshot s;
    s.key           = "player";
    s.version       = 1;
    s.parentVersion = 0;
    s.className     = "Player";
    store.append(s);
    CHECK(fs::exists(t.snapshot("player", 1)));
    CHECK(store.latest("player") == 1);

    bool threw = false;
    try {
        store.append(s);
    } catch (std::exception const&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(store.versions("player").size() == 1);

    // 存档内容可回读
    VersionSnapshot back = store.load("player", 1);
    CHECK(back.key == "player");
    CHECK(back.version == 1);
    CHECK(back.parentVersion == 0);

    // 字段差异：新增 / 删除 / 类型 / 默认值 / 顺序
    std::vector<FieldRecord> a{{"name", "std::string", "\"\"", false},
                               {"level", "i32", "0", false},
                               {"score", "i32", "0", false}};
    std::vector<FieldRecord> b{{"name", "std::string", "\"\"", false},
                               {"score", "i64", "1", false},
                               {"caption", "std::string", "\"\"", false}};
    FieldDiff d = diff_fields(a, b);
    // level 被删、caption 是新增（类型不同，不算改名）；score 类型与默认值都变了
    bool removedLevel = std::find(d.removed.begin(), d.removed.end(), "level") != d.removed.end();
    bool addedCaption = std::find(d.added.begin(), d.added.end(), "caption") != d.added.end();
    CHECK(removedLevel);
    CHECK(addedCaption);
    CHECK(d.renamed.empty());
    CHECK(!d.retyped.empty());
    CHECK(!d.redefaulted.empty());
    CHECK(!d.empty());

    // 真正的改名：同位置、同类型、同默认值
    std::vector<FieldRecord> c{{"name", "std::string", "\"\"", false}};
    std::vector<FieldRecord> e{{"caption", "std::string", "\"\"", false}};
    FieldDiff rd = diff_fields(c, e);
    CHECK(rd.renamed.size() == 1);
    CHECK(rd.renamed[0].from == "name");
    CHECK(rd.renamed[0].to == "caption");
    CHECK(rd.removed.empty());
    CHECK(rd.added.empty());
}

// ============================== 追加用例（TDD 补测，接缝 S5） ==============================

static std::vector<std::string> names_of(std::vector<FieldRecord> const& fs) {
    std::vector<std::string> v;
    for (auto const& f : fs) v.push_back(f.name);
    return v;
}

static bool has_name(std::vector<std::string> const& v, std::string const& n) {
    return std::find(v.begin(), v.end(), n) != v.end();
}

// 15. （P0 / 决策 DECISION_VERSION_HISTORY：快照内容）publish 落盘快照位于
//     registry/versions/<key>/<N>.json，且 key/version/parentVersion/typeId/className/index/
//     fields/allowDrop/converts 九项齐全；空声明也要落成 [] / {} 而不是缺失或 null；
//     带引号与反斜杠的默认值经 JSON 往返不丢字节。
static void test_snapshot_json_contract() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string", "--default",
                 "\"say \\\"hi\\\"\""});
    ok_run(t.p, {"field", "add", "player", "level", "--type", "i32", "--default", "0"});

    ok_run(t.p, {"version", "publish", "player", "--version", "1"});

    VersionStore store(t.versions_dir());
    CHECK_MSG(store.path_for("player", 1) == t.snapshot("player", 1),
              "快照路径必须是 registry/versions/<key>/<N>.json");
    CHECK_MSG(fs::exists(t.snapshot("player", 1)), "publish 必须把快照落盘");
    CHECK_MSG(store.versions("player") == std::vector<std::uint32_t>{1}, "已发布版本应为 {1}");
    CHECK_MSG(store.latest("player") == 1, "latest 应为 1");

    sp::JsonVal j = sp::JsonVal::parse(read_all(t.snapshot("player", 1)));
    for (char const* k : {"key", "version", "parentVersion", "typeId", "className", "index",
                          "fields", "allowDrop", "converts"}) {
        CHECK_MSG(j.objVal.count(k) == 1, std::string("快照必须含字段 \"") + k + "\"");
    }

    TypeRecord rec = t.type_of("player");
    CHECK_MSG(j["key"].strVal == "player", "key 必须是类型 key");
    CHECK_MSG(json_is_u64(j["version"], 1), "version 必须是 1");
    CHECK_MSG(json_is_u64(j["parentVersion"], 0), "首版 parentVersion 必须是 0");
    CHECK_MSG(json_is_u64(j["index"], 1), "index 从 1 开始");
    CHECK_MSG(json_is_u64(j["typeId"], rec.typeId), "typeId 必须与登记表一致");
    CHECK_MSG(j["className"].strVal == rec.className, "className 必须与登记表一致");

    // fields 顺序与工作字段一致，四个基础子字段 + T-42 的字段 objectId 齐全
    CHECK_MSG(j["fields"].arrVal.size() == rec.fields.size(), "快照字段数应等于工作字段数");
    for (std::size_t i = 0; i < std::min(j["fields"].arrVal.size(), rec.fields.size()); ++i) {
        sp::JsonVal const& fj = j["fields"].arrVal[i];
        CHECK_MSG(fj["name"].strVal == rec.fields[i].name, "快照字段顺序必须与工作字段一致");
        CHECK_MSG(fj["type"].strVal == rec.fields[i].type, "field.type 必须落盘");
        CHECK_MSG(fj["defaultValue"].strVal == rec.fields[i].defaultValue,
                  "field.defaultValue 必须逐字节落盘");
        CHECK_MSG(fj["opaqueCpp"].bVal == rec.fields[i].opaqueCpp, "field.opaqueCpp 必须落盘");
        // T-42：字段身份必须随快照冻结，export-meta 才能推导相邻版本的 renames。
        CHECK_MSG(fj.objVal.count("objectId") == 1, "新快照字段必须落 objectId");
        CHECK_MSG(json_is_u64(fj["objectId"], rec.fields[i].objectId),
                  "快照字段 objectId 必须与登记表一致");
    }

    // 空声明落成 [] / {}（不是缺失、不是 null）
    CHECK_MSG(j["allowDrop"].type == sp::JsonVal::Array && j["allowDrop"].arrVal.empty(),
              "未声明的 allowDrop 必须是空数组");
    CHECK_MSG(j["converts"].type == sp::JsonVal::Object && j["converts"].objVal.empty(),
              "未声明的 converts 必须是空对象");

    // 回读一致（含引号 / 反斜杠的默认值）
    VersionSnapshot back = store.load("player", 1);
    CHECK(back.key == "player" && back.version == 1 && back.parentVersion == 0);
    CHECK_MSG(back.typeId == rec.typeId && back.className == rec.className,
              "回读的 typeId / className 必须一致");
    CHECK_MSG(names_of(back.fields) == names_of(rec.fields), "回读的字段顺序必须一致");
    CHECK_MSG(back.fields.size() == 2 && back.fields[0].defaultValue == "\"say \\\"hi\\\"\"",
              "含转义引号的默认值往返后不得丢失");
    // T-42：objectId 必须经快照 JSON 往返保留
    for (std::size_t i = 0; i < std::min(back.fields.size(), rec.fields.size()); ++i) {
        CHECK_MSG(back.fields[i].objectId == rec.fields[i].objectId,
                  "快照回读的字段 objectId 必须保留");
    }
    CHECK(back.allowDrop.empty() && back.converts.empty());
}

// 16. （P0 / 决策「只追加、不覆盖」）同版本号二次写入必须被拒，且失败不得损坏原快照字节。
static void test_append_only_preserves_bytes() {
    TempDir t;
    VersionStore store(t.versions_dir());

    VersionSnapshot s;
    s.key           = "player";
    s.version       = 1;
    s.parentVersion = 0;
    s.typeId        = 1001;
    s.className     = "game::Player";
    s.index         = 1;
    s.fields        = {{"name", "std::string", "\"\"", false}};
    store.append(s);

    std::string const before = read_all(t.snapshot("player", 1));
    CHECK_MSG(!before.empty(), "首版快照必须写成功");

    // 内容不同的同版本快照
    VersionSnapshot s2 = s;
    s2.className       = "game::Overwritten";
    s2.fields.push_back({"sneaky", "i32", "0", false});

    bool threw = false;
    try {
        store.append(s2);
    } catch (std::exception const&) {
        threw = true;
    }
    CHECK_MSG(threw, "同版本号二次 append 必须抛出（只追加、不覆盖）");
    CHECK_MSG(read_all(t.snapshot("player", 1)) == before,
              "拒绝写入后原快照必须逐字节不变（不得被截断或半写）");
    CHECK_MSG(store.versions("player") == std::vector<std::uint32_t>{1}, "版本清单不得多出条目");
    CHECK(store.latest("player") == 1);
    CHECK(store.exists("player", 1));
    CHECK(!store.exists("player", 2));
    CHECK_MSG(!fs::exists(t.snapshot("player", 2)), "被拒的写入不得留下文件");

    // 缺 key / 缺 version 的快照不得产生任何文件
    VersionSnapshot noKey;
    noKey.version = 1;
    bool threwNoKey = false;
    try {
        store.append(noKey);
    } catch (std::exception const&) {
        threwNoKey = true;
    }
    CHECK_MSG(threwNoKey, "没有 key 的快照必须被拒");
    CHECK_MSG(!fs::exists(t.versions_dir() / "1.json"), "缺 key 的写入不得落在 versions 根目录");

    VersionSnapshot noVer;
    noVer.key = "player";
    bool threwNoVer = false;
    try {
        store.append(noVer);
    } catch (std::exception const&) {
        threwNoVer = true;
    }
    CHECK_MSG(threwNoVer, "没有 version 的快照必须被拒");
    CHECK_MSG(!fs::exists(t.snapshot("player", 0)), "version=0 不得落盘（0 表示从未发布）");
}

// 17. （P0 / 指导文档 §7.2 规则 1/2 + §7.3）版本号连续、父版本链、currentVersion 与最新快照一致。
static void test_parent_chain_and_latest() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string", "--default", "\"\""});
    ok_run(t.p, {"field", "add", "player", "level", "--type", "i32", "--default", "0"});

    ok_run(t.p, {"version", "publish", "player", "--version", "1"});
    ok_run(t.p, {"field", "add", "player", "title", "--type", "std::string", "--default", "\"\""});
    ok_run(t.p, {"version", "publish", "player", "--version", "2"});
    ok_run(t.p, {"field", "add", "player", "score", "--type", "i64", "--default", "0"});
    ok_run(t.p, {"version", "publish", "player", "--version", "3"});

    VersionStore store(t.versions_dir());
    CHECK_MSG(store.versions("player") == (std::vector<std::uint32_t>{1, 2, 3}),
              "三个快照都在，且版本号升序");
    CHECK_MSG(store.latest("player") == 3, "latest 必须是最大版本号");

    std::uint32_t const parents[] = {0, 1, 2};
    std::size_t const   fieldCounts[] = {2, 3, 4};
    for (std::uint32_t n = 1; n <= 3; ++n) {
        VersionSnapshot s = store.load("player", n);
        CHECK_MSG(s.version == n, "快照 version 必须等于文件名中的版本号");
        CHECK_MSG(s.parentVersion == parents[n - 1],
                  "parentVersion 必须指向上一个版本（首版为 0），实际 " +
                      std::to_string(s.parentVersion));
        CHECK_MSG(s.index == n, "发布序列序号 index 从 1 开始且逐版 +1");
        CHECK_MSG(s.key == "player", "快照 key 必须一致");
        CHECK_MSG(s.fields.size() == fieldCounts[n - 1],
                  "第 " + std::to_string(n) + " 版快照应冻结当时的字段（" +
                      std::to_string(fieldCounts[n - 1]) + " 个）");
    }
    CHECK_MSG(store.load("player", 1).fields.size() == 2 &&
                  store.load("player", 3).fields.size() == 4,
              "历史快照不受后续工作字段改动影响（不可变）");
    CHECK_MSG(t.type_of("player").currentVersion == 3,
              "currentVersion 必须等于最新已发布版本");
}

// 18. （P1 / 决策「语义 6」+ 指导 §7.2 规则 6）改名判定：
//     同位置 + 同类型 + 同默认值 才是改名；类型或默认值一变必须退化为 removed + added，
//     否则「删一个字段、同位置加一个」会绕过 --allow-drop / --convert 校验。
static void test_rename_requires_same_type_and_default() {
    // (a) 同位置 + 同类型 + 同默认值 → renamed，且不得同时进 removed / added
    {
        std::vector<FieldRecord> from{{"hp", "i32", "0", false},
                                      {"name", "std::string", "\"\"", false}};
        std::vector<FieldRecord> to{{"health", "i32", "0", false},
                                    {"name", "std::string", "\"\"", false}};
        FieldDiff d = diff_fields(from, to);
        CHECK_MSG(d.renamed.size() == 1, "同位置同类型同默认值应判为改名");
        if (d.renamed.size() == 1) {
            CHECK(d.renamed[0].from == "hp" && d.renamed[0].to == "health");
        }
        CHECK_MSG(d.removed.empty() && d.added.empty(), "改名不得同时出现在 removed / added");
        CHECK_MSG(!has_name(d.removed, "hp") && !has_name(d.added, "health"),
                  "改名两端都不该被当成增删");
    }

    // (b) 同位置但类型变了 → 不得 renamed，退化为 removed + added
    {
        std::vector<FieldRecord> from{{"hp", "i32", "0", false}};
        std::vector<FieldRecord> to{{"health", "i64", "0", false}};
        FieldDiff d = diff_fields(from, to);
        CHECK_MSG(d.renamed.empty(), "类型变了不得判为改名（否则绕过 --convert 校验）");
        CHECK_MSG(has_name(d.removed, "hp"), "退化为删除：旧名必须进 removed");
        CHECK_MSG(has_name(d.added, "health"), "退化为新增：新名必须进 added");
    }

    // (c) 同位置但默认值变了 → 同样不得 renamed
    {
        std::vector<FieldRecord> from{{"hp", "i32", "0", false}};
        std::vector<FieldRecord> to{{"health", "i32", "1", false}};
        FieldDiff d = diff_fields(from, to);
        CHECK_MSG(d.renamed.empty(), "默认值变了不得判为改名");
        CHECK_MSG(has_name(d.removed, "hp") && has_name(d.added, "health"),
                  "默认值变化同样退化为 removed + added");
    }

    // (d) 多字段里只改一个名：只影响那一对，其它字段不误报
    {
        std::vector<FieldRecord> from{{"a", "i32", "0", false},
                                      {"b", "std::string", "\"x\"", false},
                                      {"c", "i64", "0", false}};
        std::vector<FieldRecord> to{{"a", "i32", "0", false},
                                    {"bb", "std::string", "\"x\"", false},
                                    {"c", "i64", "0", false}};
        FieldDiff d = diff_fields(from, to);
        CHECK_MSG(d.renamed.size() == 1, "只应识别出一处改名");
        if (d.renamed.size() == 1) {
            CHECK(d.renamed[0].from == "b" && d.renamed[0].to == "bb");
        }
        CHECK_MSG(d.removed.empty() && d.added.empty(), "未改动的字段不得进 removed / added");
        CHECK_MSG(d.retyped.empty() && d.redefaulted.empty(), "改名不应带出类型/默认值变化");
    }

    // (e) 空列表边界
    {
        FieldDiff d = diff_fields({}, {});
        CHECK_MSG(d.empty(), "两侧都空时 diff 必须为空");
        FieldDiff d2 = diff_fields({{"a", "i32", "0", false}}, {});
        CHECK_MSG(has_name(d2.removed, "a") && d2.renamed.empty(), "清空字段只能是删除，不是改名");
    }
}

// 19. （P2）added / removed 顺序稳定：分别按目标 / 源顺序输出，便于 diff 输出可比对。
static void test_diff_source_order() {
    // 删除：按 from 的源顺序
    std::vector<FieldRecord> from{{"z", "i32", "0", false},
                                  {"m", "i32", "0", false},
                                  {"a", "i32", "0", false}};
    std::vector<FieldRecord> to{{"m", "i32", "0", false}};
    FieldDiff d = diff_fields(from, to);
    CHECK_MSG(d.removed == (std::vector<std::string>{"z", "a"}),
              "removed 必须按源顺序（z, a），实际顺序不稳定");
    CHECK(d.added.empty());

    // 新增：按 to 的源顺序
    FieldDiff d2 = diff_fields(to, from);
    CHECK_MSG(d2.added == (std::vector<std::string>{"z", "a"}),
              "added 必须按目标顺序（z, a），实际顺序不稳定");
    CHECK(d2.removed.empty());

    // 两侧混合：顺序各自稳定。
    // 注意：规格的改名规则只按「同位置 + 同类型 + 同默认值」判定，所以这里让被删/新增字段
    // 类型不同，避免它们按位置被合法判成改名，从而隔离出「排序」这一条行为。
    std::vector<FieldRecord> from3{{"b", "i32", "0", false},
                                   {"d", "i64", "0", false},
                                   {"keep", "i32", "0", false}};
    std::vector<FieldRecord> to3{{"keep", "i32", "0", false},
                                 {"y", "std::string", "\"\"", false},
                                 {"x", "bool", "false", false}};
    FieldDiff d3 = diff_fields(from3, to3);
    CHECK_MSG(d3.renamed.empty(), "类型不同时不得判为改名");
    CHECK_MSG(d3.removed == (std::vector<std::string>{"b", "d"}), "removed 顺序必须稳定");
    CHECK_MSG(d3.added == (std::vector<std::string>{"y", "x"}), "added 顺序必须稳定");
}

// 20. （P0 补充）versions()/latest() 只认可解析的正整数文件名，版本 0 不算已发布。
static void test_versions_listing_junk() {
    TempDir t;
    VersionStore store(t.versions_dir());

    CHECK_MSG(store.versions("player").empty(), "没有任何快照时版本清单为空");
    CHECK_MSG(store.latest("player") == 0, "没有任何快照时 latest 为 0（从未发布）");

    fs::create_directories(t.versions_dir() / "player");
    std::string const minimal =
        "{\"key\":\"player\",\"version\":1,\"parentVersion\":0,\"typeId\":1001,"
        "\"className\":\"Player\",\"index\":1,\"fields\":[],\"allowDrop\":[],\"converts\":{}}";
    {
        std::ofstream f(t.snapshot("player", 1), std::ios::binary | std::ios::trunc);
        f << minimal;
    }
    {
        std::ofstream f(t.snapshot("player", 3), std::ios::binary | std::ios::trunc);
        f << minimal;
    }
    {
        std::ofstream f(t.versions_dir() / "player" / "abc.json", std::ios::binary);
        f << minimal;
    }
    {
        std::ofstream f(t.versions_dir() / "player" / "notes.txt", std::ios::binary);
        f << "x";
    }
    {
        std::ofstream f(t.versions_dir() / "player" / "0.json", std::ios::binary);
        f << minimal;
    }

    CHECK_MSG(store.versions("player") == (std::vector<std::uint32_t>{1, 3}),
              "只接受可解析的正整数文件名（abc.json / notes.txt 跳过）");
    CHECK_MSG(store.latest("player") == 3, "latest 取最大值");
    CHECK_MSG(!store.exists("player", 2), "不存在的版本必须报不存在");

    bool threw = false;
    try {
        store.load("player", 2);
    } catch (std::exception const&) {
        threw = true;
    }
    CHECK_MSG(threw, "load 不存在的版本必须抛异常");
}

// ============================== main ==============================

int main() {
    std::cout << "sp-type T4 field/version tests\n";

    struct {
        char const* name;
        void (*fn)();
    } const cases[] = {
        {"help", test_help},
        {"field命令", test_field_commands},
        {"version主流程", test_version_main_flow},
        {"版本类型变化", test_version_type_change},
        {"未使用声明", test_version_unused_declarations},
        {"init与check", test_init_and_check},
        {"快照只追加", test_store_append_only},
        {"快照内容契约", test_snapshot_json_contract},
        {"只追加不损坏", test_append_only_preserves_bytes},
        {"父版本链", test_parent_chain_and_latest},
        {"改名判定", test_rename_requires_same_type_and_default},
        {"diff顺序稳定", test_diff_source_order},
        {"版本清单", test_versions_listing_junk},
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
