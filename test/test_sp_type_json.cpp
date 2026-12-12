// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-30 CLI 结构化输出测试：全局 --json + 机器可读错误码 + check --json
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（同其他 sp-type 测试）。
// 端到端用例走临时目录 + 直接调用 run_cli()，不 fork 进程；
// main() 由 SP_TYPE_CLI_NO_MAIN 关掉（见 tools/sp-type/CMakeLists.txt 末尾）。

#include "sp_type/cli.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/model.hpp"

#include "stream-punk/StreamPunkJson.hpp"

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

// ============================== 临时目录 ==============================

struct TempDir {
    fs::path p;
    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-t30-" + std::to_string(std::random_device{}()) +
                                         "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
    fs::path types_dir() const { return p / "registry" / "types"; }
    fs::path generated_dir() const { return p / "generated"; }
};

// ============================== 运行一条命令 ==============================

struct RunResult {
    int         code = 0;
    std::string out;
    std::string err;
};

static RunResult run(fs::path const& root, std::vector<std::string> const& args) {
    std::ostringstream o, e;
    RunResult r;
    r.code = run_cli(args, root, o, e);
    r.out  = o.str();
    r.err  = e.str();
    return r;
}

static std::string read_all(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static void write_all(fs::path const& p, std::string const& text) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << text;
}

// 解析 JSON；失败返回 false（不抛到调用点）
static bool parse_json(std::string const& text, sp::JsonVal& out) {
    try {
        out = sp::JsonVal::parse(text);
        return true;
    } catch (std::exception const&) {
        return false;
    }
}

// JSON 模式输出约定：单行（只允许结尾一个换行）
static bool is_single_line(std::string const& s) {
    if (s.empty() || s.back() != '\n') return false;
    return s.find('\n') == s.size() - 1;
}

static bool has_text_output(std::string const& out, std::string const& needle) {
    return out.find(needle) != std::string::npos;
}

// ============================== 用例 ==============================

// 4.1 add --json：exit 0，单行合法 JSON，ok=true、command="add"
static void test_add_json_summary() {
    TempDir t;
    run(t.p, {"init"});

    RunResult r = run(t.p, {"add", "player", "--class", "Player", "--json"});
    CHECK_MSG(r.code == kExitOk, "add --json 必须 exit 0");
    CHECK_MSG(is_single_line(r.out), "JSON 摘要必须是单行");
    CHECK_MSG(!has_text_output(r.out, "已新增"), "JSON 模式不应输出既有中文文本");

    sp::JsonVal v;
    CHECK_MSG(parse_json(r.out, v), "add --json 输出必须可解析");
    CHECK_MSG(v.type == sp::JsonVal::Object, "摘要应为 JSON 对象");
    CHECK_MSG(v["ok"].type == sp::JsonVal::Bool && v["ok"].bVal, "ok 应为 true");
    CHECK_MSG(v["command"].strVal == "add", "command 应为 add");
    CHECK_MSG(v["changed"].type == sp::JsonVal::Bool && v["changed"].bVal, "写命令 changed 应为 true");
    CHECK_MSG(v["dryRun"].type == sp::JsonVal::Bool && !v["dryRun"].bVal, "dryRun 应为 false");

    // --json 可出现在命令前（任意位置）
    RunResult front = run(t.p, {"--json", "add", "enemy", "--class", "Enemy"});
    CHECK_MSG(front.code == kExitOk, "--json 放在命令前也应成功");
    sp::JsonVal fv;
    CHECK_MSG(parse_json(front.out, fv), "前置 --json 输出必须可解析");
    CHECK_MSG(fv["command"].strVal == "add", "前置 --json 的 command 应为 add");
}

// 4.2 list/show/field list/version show --json：仍是既有原生 JSON
static void test_native_json_unchanged() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});
    run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    run(t.p, {"version", "publish", "player", "--version", "1"});

    RunResult lj = run(t.p, {"list", "--json"});
    CHECK(lj.code == kExitOk);
    sp::JsonVal arr;
    CHECK_MSG(parse_json(lj.out, arr), "list --json 必须可解析");
    CHECK_MSG(arr.type == sp::JsonVal::Array, "list --json 顶层应为数组");
    CHECK_MSG(!arr.arrVal.empty(), "list --json 应包含一个类型");
    CHECK_MSG(arr.arrVal[0]["key"].strVal == "player", "list 元素应含 key");

    RunResult sj = run(t.p, {"show", "player", "--json"});
    CHECK(sj.code == kExitOk);
    sp::JsonVal one;
    CHECK_MSG(parse_json(sj.out, one), "show --json 必须可解析");
    CHECK_MSG(one["key"].strVal == "player", "show 对象应含 key");
    CHECK_MSG(one.has_key("typeId"), "show 对象应含 typeId");

    RunResult fj = run(t.p, {"field", "list", "player", "--json"});
    CHECK(fj.code == kExitOk);
    sp::JsonVal fo;
    CHECK_MSG(parse_json(fj.out, fo), "field list --json 必须可解析");
    CHECK_MSG(fo.has_key("fields"), "field list --json 应含 fields");

    RunResult vj = run(t.p, {"version", "show", "player", "1", "--json"});
    CHECK(vj.code == kExitOk);
    sp::JsonVal vo;
    CHECK_MSG(parse_json(vj.out, vo), "version show --json 必须可解析");
    CHECK_MSG(vo["key"].strVal == "player", "version show 对象应含 key");
}

// 4.3 show missing --json：exit 1，ok=false、code="NotFound"、message 非空
static void test_error_json_not_found() {
    TempDir t;
    run(t.p, {"init"});

    RunResult r = run(t.p, {"show", "missing", "--json"});
    CHECK_MSG(r.code == kExitError, "show missing --json 应 exit 1");
    CHECK_MSG(is_single_line(r.out), "错误 JSON 必须是单行");
    sp::JsonVal v;
    CHECK_MSG(parse_json(r.out, v), "错误输出必须可解析");
    CHECK_MSG(v.type == sp::JsonVal::Object, "错误输出应为对象");
    CHECK_MSG(v["ok"].type == sp::JsonVal::Bool && !v["ok"].bVal, "ok 应为 false");
    CHECK_MSG(v["code"].strVal == "NotFound", "code 应为 NotFound");
    CHECK_MSG(!v["message"].strVal.empty(), "message 不应为空");
}

// 4.4 字段命令运行期错误（类型不存在）：exit 1，code 为稳定值
static void test_error_json_runtime_code() {
    TempDir t;
    run(t.p, {"init"});

    RunResult r = run(t.p, {"field", "rename", "nope", "gold", "--new", "x", "--json"});
    CHECK_MSG(r.code == kExitError, "类型不存在应 exit 1");
    sp::JsonVal v;
    CHECK_MSG(parse_json(r.out, v), "错误输出必须可解析");
    CHECK_MSG(v["code"].strVal == "NotFound", "类型不存在 code 应为 NotFound");
    CHECK_MSG(!v["message"].strVal.empty(), "message 不应为空");
}

// 4.5 参数错误：exit 2，code="InvalidArgument"（未知子命令 / 未知命令）
static void test_error_json_invalid_argument() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});

    RunResult sub = run(t.p, {"field", "bogus", "player", "--json"});
    CHECK_MSG(sub.code == kExitUsage, "未知子命令应 exit 2");
    sp::JsonVal sv;
    CHECK_MSG(parse_json(sub.out, sv), "未知子命令输出必须可解析");
    CHECK_MSG(sv["code"].strVal == "InvalidArgument", "未知子命令 code 应为 InvalidArgument");

    RunResult top = run(t.p, {"frobnicate", "--json"});
    CHECK_MSG(top.code == kExitUsage, "未知命令应 exit 2");
    sp::JsonVal tv;
    CHECK_MSG(parse_json(top.out, tv), "未知命令输出必须可解析");
    CHECK_MSG(tv["ok"].type == sp::JsonVal::Bool && !tv["ok"].bVal, "未知命令 ok 应为 false");
    CHECK_MSG(tv["code"].strVal == "InvalidArgument", "未知命令 code 应为 InvalidArgument");
}

// 4.6 check --json：干净工作区 exit 0；重复 typeId 后 exit 3
static void test_check_json() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});
    run(t.p, {"render"});

    RunResult clean = run(t.p, {"check", "--json"});
    CHECK_MSG(clean.code == kExitOk, "干净工作区 check --json 应 exit 0");
    sp::JsonVal cv;
    CHECK_MSG(parse_json(clean.out, cv), "check --json 输出必须可解析");
    CHECK_MSG(cv.type == sp::JsonVal::Object, "check --json 应为对象");
    CHECK_MSG(cv["ok"].type == sp::JsonVal::Bool && cv["ok"].bVal, "干净工作区 ok 应为 true");
    CHECK_MSG(cv["problems"].type == sp::JsonVal::Array && cv["problems"].arrVal.empty(),
              "干净工作区 problems 应为空数组");
    CHECK_MSG(!has_text_output(clean.out, "检查通过"), "JSON 模式不应输出既有中文文本");

    // 制造问题：enemy 的 typeId 改成与 player 重复
    run(t.p, {"add", "enemy", "--class", "Enemy"});
    run(t.p, {"render"});
    fs::path enemy = t.types_dir() / "enemy.json";
    std::string text = read_all(enemy);
    std::size_t const pos = text.find("\"typeId\": 1002");
    CHECK_MSG(pos != std::string::npos, "测试前置：enemy.json 应含 typeId 1002");
    if (pos != std::string::npos) {
        text.replace(pos, std::string("\"typeId\": 1002").size(), "\"typeId\": 1001");
        write_all(enemy, text);
    }

    RunResult bad = run(t.p, {"check", "--json"});
    CHECK_MSG(bad.code == kExitCheckFailed, "有问题时 check --json 应 exit 3");
    sp::JsonVal bv;
    CHECK_MSG(parse_json(bad.out, bv), "check 失败输出必须可解析");
    CHECK_MSG(bv["ok"].type == sp::JsonVal::Bool && !bv["ok"].bVal, "check 失败 ok 应为 false");
    CHECK_MSG(bv["code"].strVal == "CheckFailed", "code 应为 CheckFailed");
    CHECK_MSG(bv["problems"].type == sp::JsonVal::Array && !bv["problems"].arrVal.empty(),
              "problems 不应为空");
}

// 4.7 protect set --json：exit 0，command="protect"
static void test_protect_json_summary() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});

    RunResult r = run(t.p, {"protect", "set", "player", "deny", "--json"});
    CHECK_MSG(r.code == kExitOk, "protect set --json 应 exit 0");
    sp::JsonVal v;
    CHECK_MSG(parse_json(r.out, v), "protect 摘要必须可解析");
    CHECK_MSG(v["command"].strVal == "protect", "command 应为 protect");
    CHECK_MSG(v["changed"].type == sp::JsonVal::Bool && v["changed"].bVal,
              "protect set 的 changed 应为 true");
}

// 4.8 文本模式回归：无 --json 时输出既有中文文本
static void test_text_mode_unchanged() {
    TempDir t;
    run(t.p, {"init"});

    RunResult add = run(t.p, {"add", "player", "--class", "Player"});
    CHECK_MSG(add.code == kExitOk, "文本模式 add 应成功");
    CHECK_MSG(contains(add.out, "已新增"), "文本模式 add 应包含「已新增」");
    CHECK_MSG(!contains(add.out, "\"ok\""), "文本模式不应输出 JSON 摘要");

    RunResult miss = run(t.p, {"show", "missing"});
    CHECK_MSG(miss.code == kExitError, "文本模式错误仍为 exit 1");
    CHECK_MSG(contains(miss.err, "未找到类型"), "文本模式错误应为既有中文文本");
    CHECK_MSG(miss.out.empty(), "文本模式错误不应写到 stdout");
}

// 4.10 非异常失败：migrate 遇到非法 schemaVersion 返回 1，JSON 必须带可读 message 与 CommandFailed
static void test_migrate_json_failure() {
    TempDir t;
    run(t.p, {"init"});

    // 手工放一个 schemaVersion: 99 的登记文件（迁移预检会拒绝）
    std::string const bad =
        "{\n"
        "  \"schemaVersion\": 99,\n"
        "  \"key\": \"legacy\",\n"
        "  \"typeId\": 9001,\n"
        "  \"className\": \"Legacy\",\n"
        "  \"aliases\": [],\n"
        "  \"status\": \"active\",\n"
        "  \"sourceFile\": \"\",\n"
        "  \"currentVersion\": 1,\n"
        "  \"fields\": []\n"
        "}\n";
    write_all(t.types_dir() / "legacy.json", bad);

    RunResult r = run(t.p, {"migrate", "--json"});
    CHECK_MSG(r.code == kExitError, "v99 迁移失败应 exit 1");
    CHECK_MSG(is_single_line(r.out), "失败 JSON 必须是单行");
    sp::JsonVal v;
    CHECK_MSG(parse_json(r.out, v), "失败输出必须可解析");
    CHECK_MSG(v["ok"].type == sp::JsonVal::Bool && !v["ok"].bVal, "ok 应为 false");
    CHECK_MSG(v["code"].strVal == "CommandFailed", "非异常失败 code 应为 CommandFailed");
    CHECK_MSG(!v["message"].strVal.empty(), "message 不应为空（不能吞掉命令的输出）");
    CHECK_MSG(contains(v["message"].strVal, "schemaVersion") ||
                  contains(v["message"].strVal, "迁移中止"),
              "message 应含失败原因（schemaVersion / 迁移中止）");
}

// 4.11 回归：正常 v1 工作区 migrate --json 应成功
static void test_migrate_json_success() {
    TempDir t;
    run(t.p, {"init"});

    std::string const v1 =
        "{\n"
        "  \"schemaVersion\": 1,\n"
        "  \"key\": \"legacy\",\n"
        "  \"typeId\": 9001,\n"
        "  \"className\": \"Legacy\",\n"
        "  \"aliases\": [],\n"
        "  \"status\": \"active\",\n"
        "  \"sourceFile\": \"\",\n"
        "  \"currentVersion\": 1,\n"
        "  \"fields\": [\n"
        "    { \"name\": \"name\", \"type\": \"std::string\", \"defaultValue\": \"\", \"opaqueCpp\": false }\n"
        "  ]\n"
        "}\n";
    write_all(t.types_dir() / "legacy.json", v1);

    RunResult r = run(t.p, {"migrate", "--json"});
    CHECK_MSG(r.code == kExitOk, "v1 迁移应 exit 0");
    sp::JsonVal v;
    CHECK_MSG(parse_json(r.out, v), "migrate 摘要必须可解析");
    CHECK_MSG(v["ok"].type == sp::JsonVal::Bool && v["ok"].bVal, "ok 应为 true");
    CHECK_MSG(v["command"].strVal == "migrate", "command 应为 migrate");
    CHECK_MSG(v["changed"].type == sp::JsonVal::Bool && v["changed"].bVal,
              "非 dry-run migrate 的 changed 应为 true");
}

// 4.12 回归：修复后 add/show/check 的既有 JSON 行为不变
static void test_json_regressions_after_fix() {
    TempDir t;
    run(t.p, {"init"});

    RunResult add = run(t.p, {"add", "player", "--class", "Player", "--json"});
    CHECK_MSG(add.code == kExitOk && contains(add.out, "\"ok\":true"), "add --json 仍应成功");

    RunResult miss = run(t.p, {"show", "missing", "--json"});
    sp::JsonVal mv;
    CHECK_MSG(parse_json(miss.out, mv), "show missing 输出必须可解析");
    CHECK_MSG(miss.code == kExitError && mv["code"].strVal == "NotFound",
              "show missing 仍应为 NotFound / exit 1");

    run(t.p, {"render"});
    RunResult check = run(t.p, {"check", "--json"});
    sp::JsonVal cv;
    CHECK_MSG(parse_json(check.out, cv), "check --json 输出必须可解析");
    CHECK_MSG(check.code == kExitOk && cv["ok"].bVal, "干净工作区 check --json 仍应 ok/exit 0");
}

int main() {
    std::cout << "== sp-type JSON (T-30) ==\n";

    test_add_json_summary();
    test_native_json_unchanged();
    test_error_json_not_found();
    test_error_json_runtime_code();
    test_error_json_invalid_argument();
    test_check_json();
    test_protect_json_summary();
    test_text_mode_unchanged();
    test_migrate_json_failure();
    test_migrate_json_success();
    test_json_regressions_after_fix();

    std::cout << "检查项 " << g_checks << " 个，失败 " << g_failed << " 个\n";
    if (g_failed != 0) {
        std::cerr << "FAILED\n";
        return 1;
    }
    std::cout << "OK\n";
    return 0;
}
