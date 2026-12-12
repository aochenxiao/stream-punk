// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-12 测试：sp-type migrate / migrate --dry-run（v1 → v2 批量收敛）
//
// 本文件自带 main：链接 src/main.cpp 并用 SP_TYPE_CLI_NO_MAIN 关掉其 main()，
// 与可执行文件共用同一份命令实现（沿用 test_sp_type_field_version.cpp 的模式）。
//
// 覆盖（任务书 §4）：
//   1. dry-run：字节不变、仍为 v1、输出含计划、不创建 registry 目录
//   2. apply：变 v2、objectId 已分配、非 objectId 语义字段不变
//   3. 幂等：第二次运行 0 迁移、文件字节完全不变
//   4. 确定性：同一份 v1 在两个工作区迁移后逐字节相同
//   5. 已是 v2：不重写（字节不变）
//   6. 迁移后 check 退出码 0、不再提示旧格式
//   7. 非法版本（99）：退出码 1、零写入
//   8. 跨记录非法（重复 typeId）：退出码 1、零写入
//   9. 参数：多余参数 → 退出码 2；--help 可用

#include "sp_type/cli.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"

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
        p = sp_test::temp_root() / ("sp-type-t12-" + std::to_string(std::random_device{}()) +
                                          "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
    fs::path types_dir() const { return p / "registry" / "types"; }
    fs::path type_file(std::string const& key) const { return types_dir() / (key + ".json"); }
};

// ============================== 文件工具 ==============================

static std::string read_all(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static void write_all(fs::path const& p, std::string const& text) {
    fs::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << text;
    out.flush();
}

/*
    手工构造一份 schemaVersion 1 的登记文件（T-11 之前的格式）：
    没有 objectId、没有 deletedFields，字段只有 name/type/defaultValue/opaqueCpp。
*/
static std::string v1_record(std::string const& key, unsigned typeId, std::string const& cls,
                             std::vector<std::pair<std::string, std::string>> const& fields) {
    std::string s;
    s += "{\n";
    s += "  \"schemaVersion\": 1,\n";
    s += "  \"key\": \"" + key + "\",\n";
    s += "  \"typeId\": " + std::to_string(typeId) + ",\n";
    s += "  \"className\": \"" + cls + "\",\n";
    s += "  \"aliases\": [],\n";
    s += "  \"status\": \"active\",\n";
    s += "  \"sourceFile\": \"\",\n";
    s += "  \"currentVersion\": 1,\n";
    s += "  \"fields\": [\n";
    for (std::size_t i = 0; i < fields.size(); ++i) {
        s += "    { \"name\": \"" + fields[i].first + "\", \"type\": \"" + fields[i].second +
             "\", \"defaultValue\": \"\", \"opaqueCpp\": false }";
        s += (i + 1 == fields.size()) ? "\n" : ",\n";
    }
    s += "  ]\n";
    s += "}\n";
    return s;
}

static void write_v1(TempDir const& t, std::string const& key, unsigned typeId,
                     std::string const& cls,
                     std::vector<std::pair<std::string, std::string>> const& fields) {
    write_all(t.type_file(key), v1_record(key, typeId, cls, fields));
}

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

// 常用的两类型 v1 工作区：player(typeId 1) + monster(typeId 2)
static void setup_two_v1(TempDir const& t) {
    write_v1(t, "player", 1, "Player", {{"name", "std::string"}, {"level", "i32"}});
    write_v1(t, "monster", 2, "Monster", {{"hp", "i32"}});
}

// ============================== 测试用例 ==============================

// 1. dry-run：不写盘、不建目录、输出计划
static void test_dry_run() {
    TempDir t;
    setup_two_v1(t);

    // 空工作区：dry-run 不得创建 registry 目录
    TempDir empty;
    RunResult e = run(empty.p, {"migrate", "--dry-run"});
    CHECK(e.code == kExitOk);
    CHECK_MSG(!fs::exists(empty.p / "registry"), "dry-run 不得创建 registry 目录");

    std::string const beforePlayer = read_all(t.type_file("player"));
    std::string const beforeMonster = read_all(t.type_file("monster"));

    RunResult r = run(t.p, {"migrate", "--dry-run"});
    CHECK_MSG(r.code == kExitOk, "dry-run 应成功，stderr: " + r.err);
    CHECK(contains(r.out, "将迁移 player"));
    CHECK(contains(r.out, "将迁移 monster"));
    CHECK(contains(r.out, "schemaVersion 1 → 2"));
    CHECK(contains(r.out, "dry-run"));
    CHECK(contains(r.out, "未写盘"));

    // 字节完全不变，且版本仍是 1
    CHECK(read_all(t.type_file("player")) == beforePlayer);
    CHECK(read_all(t.type_file("monster")) == beforeMonster);
    CHECK(contains(read_all(t.type_file("player")), "\"schemaVersion\": 1"));

    // 参数：多余参数 → 用法错误（2）
    RunResult extra = run(t.p, {"migrate", "extra"});
    CHECK_MSG(extra.code == kExitUsage, "多余参数应为退出码 2，实际 " + std::to_string(extra.code));

    // --help 可用
    RunResult h = run(t.p, {"migrate", "--help"});
    CHECK(h.code == kExitOk);
    CHECK(contains(h.out, "dry-run"));
}

// 2. apply：变 v2、objectId 分配、其它语义字段不变
static void test_apply() {
    TempDir t;
    setup_two_v1(t);

    RunResult r = run(t.p, {"migrate"});
    CHECK_MSG(r.code == kExitOk, "migrate 应成功，stderr: " + r.err);
    CHECK(contains(r.out, "迁移 player"));
    CHECK(contains(r.out, "schemaVersion 1 → 2"));
    CHECK(contains(r.out, "迁移 2 个文件"));
    CHECK(contains(r.out, "跳过 0 个"));
    CHECK(contains(r.out, "失败 0 个"));

    std::string const text = read_all(t.type_file("player"));
    CHECK(contains(text, "\"schemaVersion\": 2"));
    CHECK(contains(text, "\"objectId\""));
    CHECK(!contains(text, "\"schemaVersion\": 1"));

    TypeRecord rec = load_type_file(t.type_file("player"));
    CHECK(rec.schemaVersion == kSchemaVersion);
    CHECK_MSG(rec.objectId == derive_type_object_id("player"), "类型级 objectId 应按 key 派生");
    CHECK(rec.objectId != 0);
    CHECK(rec.typeId == 1);
    CHECK(rec.className == "Player");
    CHECK(rec.currentVersion == 1);
    CHECK(rec.fields.size() == 2);
    if (rec.fields.size() == 2) {
        // 字段按数组序 1..N 编号
        CHECK(rec.fields[0].objectId == 1);
        CHECK(rec.fields[1].objectId == 2);
        // 非 objectId 语义字段原样保留
        CHECK(rec.fields[0].name == "name");
        CHECK(rec.fields[0].type == "std::string");
        CHECK(rec.fields[0].defaultValue == "");
        CHECK(rec.fields[0].opaqueCpp == false);
        CHECK(rec.fields[1].name == "level");
        CHECK(rec.fields[1].type == "i32");
    }
    CHECK(rec.deletedFields.empty());

    TypeRecord mon = load_type_file(t.type_file("monster"));
    CHECK(mon.schemaVersion == kSchemaVersion);
    CHECK(mon.objectId == derive_type_object_id("monster"));
    CHECK(mon.fields.size() == 1);
    if (!mon.fields.empty()) CHECK(mon.fields[0].objectId == 1);
}

// 3. 幂等：第二次运行 0 迁移、字节完全不变
static void test_idempotent() {
    TempDir t;
    setup_two_v1(t);

    ok_run(t.p, {"migrate"});
    std::string const once = read_all(t.type_file("player"));

    RunResult r = run(t.p, {"migrate"});
    CHECK_MSG(r.code == kExitOk, "第二次 migrate 应成功，stderr: " + r.err);
    CHECK(contains(r.out, "迁移 0 个文件"));
    CHECK(contains(r.out, "跳过 2 个"));
    CHECK(contains(r.out, "失败 0 个"));
    CHECK(read_all(t.type_file("player")) == once);
}

// 4. 确定性：同一份 v1 在两个独立工作区迁移后逐字节相同
static void test_deterministic() {
    TempDir a;
    TempDir b;
    setup_two_v1(a);
    setup_two_v1(b);
    CHECK(read_all(a.type_file("player")) == read_all(b.type_file("player")));

    CHECK(run(a.p, {"migrate"}).code == kExitOk);
    CHECK(run(b.p, {"migrate"}).code == kExitOk);

    CHECK(read_all(a.type_file("player")) == read_all(b.type_file("player")));
    CHECK(read_all(a.type_file("monster")) == read_all(b.type_file("monster")));
    CHECK(contains(read_all(a.type_file("player")), "\"schemaVersion\": 2"));
}

// 5. 已是 v2：不重写（字节不变）
static void test_already_v2() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});

    std::string const before = read_all(t.type_file("player"));
    CHECK(contains(before, "\"schemaVersion\": 2"));

    RunResult r = run(t.p, {"migrate"});
    CHECK_MSG(r.code == kExitOk, "migrate 应成功，stderr: " + r.err);
    CHECK(contains(r.out, "迁移 0 个文件"));
    CHECK(contains(r.out, "跳过 1 个"));
    CHECK(read_all(t.type_file("player")) == before);
}

// 6. 迁移后 check 绿、不再提示旧格式
static void test_check_green_after_migrate() {
    TempDir t;
    setup_two_v1(t);

    ok_run(t.p, {"migrate"});
    ok_run(t.p, {"render"});

    RunResult c = run(t.p, {"check"});
    CHECK_MSG(c.code == kExitOk, "迁移后 check 应通过，输出: " + c.out + " / " + c.err);
    CHECK(contains(c.out, "检查通过"));
    CHECK_MSG(!contains(c.out, "旧格式"), "迁移后不应再提示旧格式，实际输出: " + c.out);
}

// 7. 非法版本（99）：退出码 1、零写入
static void test_invalid_version() {
    TempDir t;
    write_v1(t, "player", 1, "Player", {{"name", "std::string"}});

    std::string bad = v1_record("bad", 2, "Bad", {{"x", "i32"}});
    std::string const tag = "\"schemaVersion\": 1";
    std::size_t const pos = bad.find(tag);
    CHECK(pos != std::string::npos);
    if (pos != std::string::npos) bad.replace(pos, tag.size(), "\"schemaVersion\": 99");
    write_all(t.type_file("bad"), bad);

    std::string const beforePlayer = read_all(t.type_file("player"));
    std::string const beforeBad    = read_all(t.type_file("bad"));

    RunResult r = run(t.p, {"migrate"});
    CHECK_MSG(r.code == kExitError, "非法版本应退出码 1，实际 " + std::to_string(r.code));
    CHECK(contains(r.out, "schemaVersion"));
    CHECK(read_all(t.type_file("player")) == beforePlayer);
    CHECK(read_all(t.type_file("bad")) == beforeBad);
}

// 8. 跨记录非法（重复 typeId）：退出码 1、零写入
static void test_duplicate_type_id() {
    TempDir t;
    write_v1(t, "alpha", 7, "Alpha", {{"x", "i32"}});
    write_v1(t, "beta", 7, "Beta", {{"y", "i32"}});

    std::string const beforeAlpha = read_all(t.type_file("alpha"));
    std::string const beforeBeta  = read_all(t.type_file("beta"));

    RunResult r = run(t.p, {"migrate"});
    CHECK_MSG(r.code == kExitError, "重复 typeId 应退出码 1，实际 " + std::to_string(r.code));
    CHECK(read_all(t.type_file("alpha")) == beforeAlpha);
    CHECK(read_all(t.type_file("beta")) == beforeBeta);
    CHECK(contains(read_all(t.type_file("alpha")), "\"schemaVersion\": 1"));
}

int main() {
    std::cout << "== T-12 migrate 测试 ==\n";
    test_dry_run();
    test_apply();
    test_idempotent();
    test_deterministic();
    test_already_v2();
    test_check_green_after_migrate();
    test_invalid_version();
    test_duplicate_type_id();

    std::cout << "检查 " << g_checks << " 项，失败 " << g_failed << " 项\n";
    if (g_failed != 0) {
        std::cerr << "T-12 migrate 测试失败\n";
        return 1;
    }
    std::cout << "T-12 migrate 测试全部通过\n";
    return 0;
}
