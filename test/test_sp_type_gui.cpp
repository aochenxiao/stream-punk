// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-40 测试：只读 Web GUI（纯函数路由 + 只读门禁）
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（沿用
// test_sp_type_protection.cpp 的做法），通过临时目录直接调用 run_cli() 准备工作区，
// main() 由 SP_TYPE_CLI_NO_MAIN 关掉（见 tools/sp-type/CMakeLists.txt 末尾）。
//
// 覆盖任务书 §6 的 1–9 项；第 10 项（既有 ctest 全绿）由构建服务的 run_tests 汇总证明。

#include "sp_type_gui/api.hpp"
#include "test_temp_dir.hpp"

#include "sp_type/cli.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace sp_type;
using sp_type_gui::GuiReply;
using sp_type_gui::handle_request;

#ifndef SP_TYPE_REPO_ROOT
#define SP_TYPE_REPO_ROOT "."
#endif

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

// ============================== 临时目录 / 运行命令 ==============================

struct TempDir {
    fs::path p;
    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-t40-" + std::to_string(std::random_device{}()) +
                                          "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
    fs::path types_dir() const { return p / "registry" / "types"; }
    fs::path generated_dir() const { return p / "generated"; }
    fs::path type_file(std::string const& key) const { return types_dir() / (key + ".json"); }
};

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

static bool parse_json(std::string const& text, sp::JsonVal& out) {
    try {
        out = sp::JsonVal::parse(text);
        return true;
    } catch (std::exception const&) {
        return false;
    }
}

// dump() 输出的无符号整数重新 parse 后可能落在 Int 分支（既有 T-31 契约），
// 因此断言统一走这个取值 helper，避免把「解析类型」误判成数值不一致。
static std::uint64_t as_u(sp::JsonVal const& j) {
    if (j.type == sp::JsonVal::Uint) return j.uVal;
    if (j.type == sp::JsonVal::Int && j.iVal >= 0) return static_cast<std::uint64_t>(j.iVal);
    return 0;
}

// 任务书 §6 规定的工作区：init → add → field add → protect set ask → publish → render
static void setup_workspace(TempDir const& t) {
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "gold", "--type", "sp::i32"});
    ok_run(t.p, {"protect", "set", "player", "--field", "gold", "ask"});
    ok_run(t.p, {"version", "publish", "player", "--version", "1"});
    ok_run(t.p, {"render"});
}

// 工作区全量文件签名：相对路径 + 内容，用于证明只读（前后必须完全一致）
static std::string tree_signature(fs::path const& root) {
    std::vector<fs::path> files;
    std::error_code       ec;
    for (auto it = fs::recursive_directory_iterator(root, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (it->is_regular_file(ec)) files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());

    std::uint64_t h = 1469598103934665603ULL;
    auto            mix = [&](std::string const& s) {
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
    };
    for (auto const& f : files) {
        mix(fs::relative(f, root).generic_string());
        mix(read_all(f));
        mix("|");
    }
    static char const* hex = "0123456789abcdef";
    std::string        out(16, '0');
    for (int i = 15; i >= 0; --i) {
        out[static_cast<std::size_t>(i)] = hex[h & 0xF];
        h >>= 4;
    }
    return out;
}

// ============================== 1. GET / ==============================

static void test_index_page() {
    TempDir t;
    setup_workspace(t);
    CoreApi core(t.p);

    GuiReply const r = handle_request(core, "GET", "/");
    CHECK_MSG(r.status == 200, "GET / 应返回 200，实际 " + std::to_string(r.status));
    CHECK_MSG(contains(r.content_type, "text/html"), "Content-Type 应为 text/html");
    CHECK_MSG(contains(r.body, "StreamPunk"), "页面标题应含 StreamPunk");
    // 页面自 2026-12 起是可写工作台，不再标“只读”；这里只校验自包含页面标识。
    CHECK_MSG(contains(r.body, "类型工作台"), "页面应含工作台标题");
    CHECK_MSG(!contains(r.body, "<form"), "不得包含原生表单（统一走 JSON 写接口）");
}

// ============================== 1b. GET / 静态契约 ==============================

/*
    契约测试：防止单页 UI 回归到「无标签 / 无无障碍 / 依赖 CDN」的旧形态。
    只断言静态 HTML 中的稳定标记，不依赖任何运行时数据。
*/
static void test_index_static_contract() {
    TempDir t;
    setup_workspace(t);
    CoreApi core(t.p);

    GuiReply const    r    = handle_request(core, "GET", "/");
    std::string const& body = r.body;
    CHECK_MSG(r.status == 200, "GET / 应返回 200，实际 " + std::to_string(r.status));

    // 响应式与动效降级
    CHECK_MSG(contains(body, "name=\"viewport\""), "页面应声明 viewport（响应式）");
    CHECK_MSG(contains(body, "prefers-reduced-motion"), "页面应尊重「减少动效」偏好");

    // 五个主区域文案
    // 注：2026-12 起 UI 从“标签页”改为单页左右分栏，断言对应改为主区域标题。
    static char const* const sections[] = {"字段", "提案", "版本", "生成", "方案"};
    for (char const* section : sections) {
        CHECK_MSG(contains(body, section), std::string("缺少主区域文案: ") + section);
    }

    // 无障碍：动态区域与错误播报
    CHECK_MSG(contains(body, "aria-live"), "页面应包含 aria-live 动态区域");
    // React 打包后属性写成 role:"alert"（对象属性形式），不是 HTML 的 role="alert"
    CHECK_MSG(contains(body, "role:\"alert\""), "页面应包含 alert 错误播报");
    CHECK_MSG(contains(body, "ui-monospace"), "标识符应使用等宽字体栈 ui-monospace");

    // 只读 + 自包含：不得有表单/外部资源
    CHECK_MSG(!contains(body, "<form"), "不得包含表单（只读）");
    CHECK_MSG(!contains(body, "<link"), "不得引用外部样式表");
    CHECK_MSG(!contains(body, "src=\"http"), "不得引用外部脚本/资源");
    CHECK_MSG(!contains(body, "href=\"http"), "不得引用外部链接");
    CHECK_MSG(!contains(body, "cdn."), "不得依赖 CDN");

    // 受控写操作的头部令牌
    CHECK_MSG(contains(body, "X-SP-Token"), "POST 必须携带 X-SP-Token 头部");
}

// ============================== 2. GET /api/status ==============================

static void test_status() {
    TempDir t;
    setup_workspace(t);
    CoreApi core(t.p);

    GuiReply const r = handle_request(core, "GET", "/api/status");
    CHECK_MSG(r.status == 200, "status 端点应 200");
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK(j["ok"].bVal == true);
    CHECK(as_u(j["schemaVersion"]) == kSchemaVersion);
    CHECK_MSG(as_u(j["typeCount"]) == 1, "typeCount 应为 1");
    CHECK_MSG(as_u(j["legacyCount"]) == 0, "legacyCount 应为 0");
    CHECK_MSG(j["problems"].arrVal.empty(), "干净工作区 problems 应为空");
    CHECK_MSG(!j["root"].strVal.empty(), "root 应为非空路径");
    CHECK_MSG(r.body.find('\n') == std::string::npos, "JSON 应为单行");
}

// ============================== 3. GET /api/types ==============================

static void test_type_list() {
    TempDir t;
    setup_workspace(t);
    CoreApi core(t.p);

    TypeRecord const rec = load_type_file(t.type_file("player"));

    GuiReply const r = handle_request(core, "GET", "/api/types");
    CHECK(r.status == 200);
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK(j["ok"].bVal == true);
    CHECK_MSG(j["types"].arrVal.size() == 1, "types 应含 1 项");

    sp::JsonVal const& item = j["types"][std::size_t(0)];
    CHECK(item["key"].strVal == "player");
    CHECK_MSG(as_u(item["typeId"]) == rec.typeId, "typeId 应与登记文件一致");
    CHECK_MSG(as_u(item["objectId"]) == rec.objectId, "objectId 应与登记文件一致");
    CHECK(item["className"].strVal == "Player");
    CHECK(item["status"].strVal == "active");
    CHECK(item["protection"].strVal == "allow");
    CHECK(as_u(item["fieldCount"]) == 1);
    CHECK(item["aliases"].arrVal.empty());
}

// ============================== 4. GET /api/types/<key> ==============================

static void test_type_detail() {
    TempDir t;
    setup_workspace(t);
    CoreApi core(t.p);

    TypeRecord const rec = load_type_file(t.type_file("player"));

    GuiReply const r = handle_request(core, "GET", "/api/types/player");
    CHECK(r.status == 200);
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK(j["ok"].bVal == true);
    CHECK(j["type"]["key"].strVal == "player");
    CHECK(as_u(j["type"]["typeId"]) == rec.typeId);

    CHECK_MSG(j["fields"].arrVal.size() == 1, "fields 应含 1 项");
    sp::JsonVal const& f = j["fields"][std::size_t(0)];
    CHECK(as_u(f["index"]) == 0);
    CHECK(f["name"].strVal == "gold");
    CHECK(f["type"].strVal == "sp::i32");
    CHECK_MSG(as_u(f["objectId"]) != 0, "字段必须有 objectId");
    CHECK_MSG(f["protection"].strVal == "ask", "字段 protection 应为 ask");
    CHECK_MSG(f["effectiveProtection"].strVal == "ask", "effectiveProtection 应为 ask");
    CHECK(j["deletedFields"].arrVal.empty());

    CHECK_MSG(j["versions"].arrVal.size() == 1, "versions 应含已发布版本 1");
    CHECK(as_u(j["versions"][std::size_t(0)]) == 1);

    CHECK_MSG(j["policy"]["signed"].bVal == true, "protect set 已自动签署，signed 应为 true");
    CHECK_MSG(j["policy"]["default"].bVal == false, "存在非 allow 策略，default 应为 false");
    CHECK_MSG(!j["policy"]["fingerprint"].strVal.empty(), "policy.fingerprint 不应为空");
    CHECK(j["policy"]["signedBy"].strVal == "sp-type protect set");
    CHECK(!j["policy"]["signedAt"].strVal.empty());
}

// ============================== 5. 404 ==============================

static void test_not_found() {
    TempDir t;
    setup_workspace(t);
    CoreApi core(t.p);

    GuiReply r = handle_request(core, "GET", "/api/types/nobody");
    CHECK_MSG(r.status == 404, "不存在的类型应 404");
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK(j["ok"].bVal == false);
    CHECK(j["code"].strVal == "NotFound");
    CHECK_MSG(contains(j["message"].strVal, "未找到类型"), "message 应说明未找到类型");

    r = handle_request(core, "GET", "/api/unknown");
    CHECK_MSG(r.status == 404, "未知路径应 404");
    CHECK(parse_json(r.body, j));
    CHECK(j["code"].strVal == "NotFound");

    r = handle_request(core, "GET", "/api/types/");
    CHECK_MSG(r.status == 404, "缺少 key 的路径应 404");
}

// ============================== 6. 405 ==============================

static void test_method_not_allowed() {
    TempDir t;
    setup_workspace(t);
    CoreApi core(t.p);

    GuiReply r = handle_request(core, "POST", "/api/types");
    CHECK_MSG(r.status == 405, "POST 应 405");
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK(j["ok"].bVal == false);
    CHECK(j["code"].strVal == "MethodNotAllowed");

    r = handle_request(core, "DELETE", "/api/status");
    CHECK_MSG(r.status == 405, "DELETE 应 405");
}

// ============================== 7. GET /api/check ==============================

static void test_check_endpoint() {
    {
        TempDir t;
        setup_workspace(t);
        CoreApi core(t.p);

        GuiReply const r = handle_request(core, "GET", "/api/check");
        CHECK(r.status == 200);
        sp::JsonVal j;
        CHECK(parse_json(r.body, j));
        CHECK_MSG(j["ok"].bVal == true, "干净工作区 check 应为 ok");
        CHECK_MSG(j["problems"].arrVal.empty(), "干净工作区 problems 应为空");
        CHECK(as_u(j["legacyCount"]) == 0);
    }

    // 制造重复 typeId：把 player 的文件复制成 player2，只改 key，保留 typeId
    {
        TempDir t;
        setup_workspace(t);
        std::string       text = read_all(t.type_file("player"));
        std::string const from = "\"key\": \"player\"";
        std::size_t const pos  = text.find(from);
        CHECK(pos != std::string::npos);
        if (pos != std::string::npos) {
            text.replace(pos, from.size(), "\"key\": \"player2\"");
            write_all(t.type_file("player2"), text);
        }

        CoreApi        core(t.p);
        GuiReply const r = handle_request(core, "GET", "/api/check");
        sp::JsonVal    j;
        CHECK(parse_json(r.body, j));
        CHECK_MSG(j["ok"].bVal == false, "重复 typeId 时 check 应为 ok=false");
        CHECK_MSG(!j["problems"].arrVal.empty(), "重复 typeId 应有 problems");
    }

    // 手改 protection 但不重新签署 → problems 含「未签署」
    {
        TempDir t;
        setup_workspace(t);
        std::string       text = read_all(t.type_file("player"));
        std::string const from = "\"protection\": \"ask\"";
        std::size_t const pos  = text.find(from);
        CHECK(pos != std::string::npos);
        if (pos != std::string::npos) {
            text.replace(pos, from.size(), "\"protection\": \"deny\"");
            write_all(t.type_file("player"), text);
        }

        CoreApi        core(t.p);
        GuiReply const r = handle_request(core, "GET", "/api/check");
        sp::JsonVal    j;
        CHECK(parse_json(r.body, j));
        CHECK_MSG(j["ok"].bVal == false, "未重新签署时 check 应为 ok=false");
        bool has_unsigned = false;
        for (auto const& m : j["problems"].arrVal) {
            if (contains(m.strVal, "未签署")) has_unsigned = true;
        }
        CHECK_MSG(has_unsigned, "problems 应包含「未签署」");
    }
}

// ============================== 8. 只读：工作区哈希前后不变 ==============================

static void test_workspace_unchanged() {
    TempDir t;
    setup_workspace(t);
    CoreApi core(t.p);

    std::string const before = tree_signature(t.p);

    std::vector<std::string> const targets = {
        "/",           "/api/status",       "/api/types",     "/api/types/player",
        "/api/check",  "/api/types/nobody", "/api/unknown",
    };
    for (auto const& target : targets) {
        GuiReply const r = handle_request(core, "GET", target);
        CHECK_MSG(r.status == 200 || r.status == 404,
                  "请求 " + target + " 状态异常 " + std::to_string(r.status));
    }
    CHECK(handle_request(core, "POST", "/api/types").status == 405);

    std::string const after = tree_signature(t.p);
    CHECK_MSG(before == after,
              "只读请求不得改动工作区任何文件（哈希 " + before + " -> " + after + "）");
}

// ============================== 9. 写路径门禁（GUI 不得直接调登记表写 API） ==============================
//
// GUI 自 2026-12 起可写，但写操作必须经 write_api.cpp 拼 JSON → 调 sp-type CLI 子进程，
// 不能在自己进程里直接调用 registry/versions 的写入函数（否则绕过审计、锁与保护策略）。
// 本测试只扫服务端 .cpp：客户端产物（web_index.hpp）与前端/脚本里的同名子串属正常代码。

static void test_readonly_gate() {
    fs::path const server_dir = fs::path(SP_TYPE_REPO_ROOT) / "tools" / "sp-type-gui" / "src";
    CHECK_MSG(fs::is_directory(server_dir), "找不到 GUI 服务端目录: " + server_dir.string());
    if (!fs::is_directory(server_dir)) return;

    static char const* const banned[] = {
        "commit_record",        "save_type_file",   "save_config",     "preview_record",
        "atomic_write_file",    "FileLock",         "create_proposal", "save_proposal",
        "approve_proposal",     "consume_proposal", "verify_approval", "sign_type",
        "save_signatures",      "VersionStore::append",
    };

    std::vector<fs::path> files;
    for (auto const& e : fs::directory_iterator(server_dir)) {
        if (e.is_regular_file() && e.path().extension() == ".cpp") files.push_back(e.path());
    }
    CHECK_MSG(!files.empty(), "GUI 服务端目录不应为空");

    for (auto const& f : files) {
        std::string const text = read_all(f);
        for (char const* token : banned) {
            CHECK_MSG(!contains(text, token),
                      "写路径门禁: " + f.filename().string() + " 直接调用了登记表写 API " + token);
        }
    }
}

// ============================== T-44 版本差异（只读） ==============================

static GuiReply get_diff(CoreApi const& core, std::string const& key, std::string const& query) {
    return handle_request(core, "GET", "/api/types/" + key + "/diff" + query);
}

// v1: a(i32), b(i32)。不使用 ask 策略，避免对比用例的写操作需要审批令牌。
static void setup_diff_workspace(TempDir const& t) {
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "a", "--type", "sp::i32"});
    ok_run(t.p, {"field", "add", "player", "b", "--type", "sp::i32"});
    ok_run(t.p, {"version", "publish", "player", "--version", "1"});
}

// 注意：const JsonVal 没有 operator[](size_t)，传 0 会被当成空指针走 string 下标并抛异常；
// 这里直接取 arrVal，避免踩到该重载陷阱。
static sp::JsonVal const& first_of(sp::JsonVal const& j, char const* category) {
    static sp::JsonVal const empty;
    auto const&              arr = j[category].arrVal;
    return arr.empty() ? empty : arr.front();
}

// 1. 改名：objectId 相同、名字变化 → renamed [a→x]，added/removed 空
static void test_diff_rename() {
    TempDir t;
    setup_diff_workspace(t);
    ok_run(t.p, {"field", "rename", "player", "a", "--new", "x"});
    ok_run(t.p, {"version", "publish", "player", "--version", "2"});
    CoreApi core(t.p);

    GuiReply const r = get_diff(core, "player", "?from=1&to=2");
    CHECK_MSG(r.status == 200, "diff 应 200，实际 " + std::to_string(r.status) + " / " + r.body);
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK(j["ok"].bVal == true);
    CHECK(as_u(j["from"]) == 1);
    CHECK(as_u(j["to"]) == 2);
    CHECK_MSG(j["added"].arrVal.empty(), "改名不应产生 added");
    CHECK_MSG(j["removed"].arrVal.empty(), "改名不应产生 removed");
    CHECK_MSG(j["typeChanged"].arrVal.empty(), "改名不应产生 typeChanged");
    CHECK_MSG(j["reordered"].arrVal.empty(), "改名不应产生 reordered");
    CHECK_MSG(j["renamed"].arrVal.size() == 1, "renamed 应恰有 1 项");
    CHECK(first_of(j, "renamed")["from"].strVal == "a");
    CHECK(first_of(j, "renamed")["to"].strVal == "x");
}

// 2. to=current 与 to=<最新版本> 在未再改动时结果一致
static void test_diff_to_current() {
    TempDir t;
    setup_diff_workspace(t);
    ok_run(t.p, {"field", "rename", "player", "a", "--new", "x"});
    ok_run(t.p, {"version", "publish", "player", "--version", "2"});
    CoreApi core(t.p);

    GuiReply const rv = get_diff(core, "player", "?from=1&to=2");
    GuiReply const rc = get_diff(core, "player", "?from=1&to=current");
    CHECK(rv.status == 200);
    CHECK_MSG(rc.status == 200, "to=current 应 200");
    sp::JsonVal v, c;
    CHECK(parse_json(rv.body, v));
    CHECK(parse_json(rc.body, c));

    static char const* const categories[] = {"added", "removed", "renamed", "typeChanged",
                                             "reordered"};
    for (char const* cat : categories) {
        CHECK_MSG(v[cat].dump() == c[cat].dump(),
                  std::string("to=current 与 to=2 的 ") + cat + " 应一致");
    }
    CHECK_MSG(c["to"].strVal == "current", "to=current 时响应 to 应为 \"current\"");
}

// 3. 改类型：typeChanged 名称/旧类型/新类型正确
static void test_diff_type_changed() {
    TempDir t;
    setup_diff_workspace(t);
    ok_run(t.p, {"field", "set-type", "player", "a", "--type", "sp::i64"});
    // sp::i64 不在 is_builtin_safe_convert 的白名单里（只认 i8/i16/...），需显式声明转换规则
    ok_run(t.p, {"version", "publish", "player", "--version", "2", "--convert", "a=int_widen"});
    CoreApi core(t.p);

    GuiReply const r = get_diff(core, "player", "?from=1&to=2");
    CHECK(r.status == 200);
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK_MSG(j["typeChanged"].arrVal.size() == 1, "typeChanged 应恰有 1 项");
    sp::JsonVal const& tc = first_of(j, "typeChanged");
    CHECK(tc["name"].strVal == "a");
    CHECK(tc["from"].strVal == "sp::i32");
    CHECK(tc["to"].strVal == "sp::i64");
    CHECK_MSG(j["renamed"].arrVal.empty(), "改类型不应被当成改名");
    CHECK_MSG(j["added"].arrVal.empty(), "改类型不应产生 added");
    CHECK_MSG(j["removed"].arrVal.empty(), "改类型不应产生 removed");
}

// 4. 调序：c 从下标 2 移到 0；reordered 给出绝对下标
static void test_diff_reordered() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "a", "--type", "sp::i32"});
    ok_run(t.p, {"field", "add", "player", "b", "--type", "sp::i32"});
    ok_run(t.p, {"field", "add", "player", "c", "--type", "sp::i32"});
    ok_run(t.p, {"version", "publish", "player", "--version", "1"});
    ok_run(t.p, {"field", "move", "player", "c", "--to", "0"});
    ok_run(t.p, {"version", "publish", "player", "--version", "2"});
    CoreApi core(t.p);

    GuiReply const r = get_diff(core, "player", "?from=1&to=2");
    CHECK(r.status == 200);
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK_MSG(j["added"].arrVal.empty(), "调序不应产生 added");
    CHECK_MSG(j["removed"].arrVal.empty(), "调序不应产生 removed");
    CHECK_MSG(j["renamed"].arrVal.empty(), "调序不应产生 renamed");
    CHECK_MSG(j["reordered"].arrVal.size() == 3, "三个字段都发生下标位移，reordered 应为 3 项");

    std::map<std::string, std::pair<std::uint64_t, std::uint64_t>> got;
    for (auto const& e : j["reordered"].arrVal) {
        got[e["name"].strVal] = {as_u(e["fromIndex"]), as_u(e["toIndex"])};
    }
    CHECK_MSG(got.count("c") && got["c"].first == 2 && got["c"].second == 0,
              "c 应为 2 -> 0");
    CHECK_MSG(got.count("a") && got["a"].first == 0 && got["a"].second == 1,
              "a 应为 0 -> 1");
    CHECK_MSG(got.count("b") && got["b"].first == 1 && got["b"].second == 2,
              "b 应为 1 -> 2");
}

// 5. 参数错误：from 缺失 / 版本不存在 / 未知类型
static void test_diff_errors() {
    TempDir t;
    setup_diff_workspace(t);
    CoreApi core(t.p);

    GuiReply r = get_diff(core, "player", "");
    CHECK_MSG(r.status == 400, "缺 from 应 400，实际 " + std::to_string(r.status));
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK(j["ok"].bVal == false);
    CHECK_MSG(j["code"].strVal == "InvalidArgument", "缺 from 应返回 InvalidArgument");

    r = get_diff(core, "player", "?to=1");
    CHECK_MSG(r.status == 400, "缺 from（只有 to）应 400");

    r = get_diff(core, "player", "?from=abc&to=1");
    CHECK_MSG(r.status == 400, "from 非数字应 400");

    r = get_diff(core, "player", "?from=0&to=1");
    CHECK_MSG(r.status == 400, "from=0 应 400");

    r = get_diff(core, "player", "?from=9&to=1");
    CHECK_MSG(r.status == 400 || r.status == 404, "from 版本不存在应 400/404");

    r = get_diff(core, "player", "?from=1&to=9");
    CHECK_MSG(r.status == 400 || r.status == 404, "to 版本不存在应 400/404");

    r = get_diff(core, "nobody", "?from=1&to=current");
    CHECK_MSG(r.status == 404, "未知类型应 404");
    CHECK(parse_json(r.body, j));
    CHECK(j["code"].strVal == "NotFound");
}

// 6. 只读：diff 请求前后工作区哈希不变
static void test_diff_readonly() {
    TempDir t;
    setup_diff_workspace(t);
    ok_run(t.p, {"field", "rename", "player", "a", "--new", "x"});
    ok_run(t.p, {"version", "publish", "player", "--version", "2"});
    CoreApi core(t.p);

    std::string const before = tree_signature(t.p);
    std::vector<std::string> const queries = {
        "?from=1&to=2", "?from=1&to=current", "?from=2&to=current", "", "?from=9&to=1",
    };
    for (auto const& q : queries) {
        GuiReply const r = get_diff(core, "player", q);
        CHECK_MSG(r.status == 200 || r.status == 400 || r.status == 404,
                  "diff 请求状态异常 " + std::to_string(r.status));
    }
    std::string const after = tree_signature(t.p);
    CHECK_MSG(before == after, "diff 只读请求不得改动工作区（哈希 " + before + " -> " + after + "）");
}

// 7. 旧快照（objectId==0）退回按名字匹配，改名判空、只报 added/removed
static void test_diff_legacy_snapshot() {
    TempDir t;
    setup_diff_workspace(t);
    ok_run(t.p, {"field", "rename", "player", "a", "--new", "x"});

    // 把 v1 快照复制为 v2，并去掉 objectId（模拟 T-42 之前发布的旧快照）
    fs::path const v1 = t.p / "registry" / "versions" / "player" / "1.json";
    fs::path const v2 = t.p / "registry" / "versions" / "player" / "2.json";
    std::string    text = read_all(v1);
    auto replace_once = [&text](std::string const& from, std::string const& to) {
        std::size_t const pos = text.find(from);
        CHECK(pos != std::string::npos);
        if (pos != std::string::npos) text.replace(pos, from.size(), to);
    };
    replace_once("\"version\": 1", "\"version\": 2");
    replace_once("\"parentVersion\": 0", "\"parentVersion\": 1");
    replace_once("\"index\": 1", "\"index\": 2");

    std::string              clean;
    std::istringstream       in(text);
    std::string              line;
    while (std::getline(in, line)) {
        if (line.find("\"objectId\"") != std::string::npos) continue;
        clean += line + "\n";
    }
    write_all(v2, clean);

    CoreApi core(t.p);
    GuiReply const r = get_diff(core, "player", "?from=2&to=current");
    CHECK_MSG(r.status == 200, "旧快照 diff 应 200，实际 " + std::to_string(r.status) + " / " +
                                   r.body);
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK_MSG(j["renamed"].arrVal.empty(), "objectId==0 的旧快照不得猜测改名");
    CHECK_MSG(j["removed"].arrVal.size() == 1 && first_of(j, "removed").strVal == "a",
              "旧快照应按名字报 removed=[a]");
    CHECK_MSG(j["added"].arrVal.size() == 1 && first_of(j, "added").strVal == "x",
              "旧快照应按名字报 added=[x]");
}

// ============================== main ==============================

int main() {
    std::cout << "sp-type T-40 gui tests\n";

    struct {
        char const* name;
        void (*fn)();
    } const cases[] = {
        {"GET /", test_index_page},
        {"GET / 静态契约", test_index_static_contract},
        {"GET /api/status", test_status},
        {"GET /api/types", test_type_list},
        {"GET /api/types/player", test_type_detail},
        {"404", test_not_found},
        {"405", test_method_not_allowed},
        {"GET /api/check", test_check_endpoint},
        {"工作区哈希不变", test_workspace_unchanged},
        {"只读门禁", test_readonly_gate},
        {"diff 改名", test_diff_rename},
        {"diff to=current", test_diff_to_current},
        {"diff 改类型", test_diff_type_changed},
        {"diff 调序", test_diff_reordered},
        {"diff 参数错误", test_diff_errors},
        {"diff 只读", test_diff_readonly},
        {"diff 旧快照保守", test_diff_legacy_snapshot},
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
