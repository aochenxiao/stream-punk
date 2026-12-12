// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-41 测试：可编辑 GUI（受控写接口）
//
// 自带 main，不依赖 doctest（沿用 test_sp_type_gui.cpp 的做法）。
// 写接口只把 JSON 映射成 argv 并调用 run_cli()，因此这里同时验证：
//   - 安全矩阵（token / Origin / 方法 / Content-Type / 体积 / operator / reason）
//   - 功能矩阵（add / 字段编辑 / 策略 / 提案批准 / publish / render / migrate）
//   - 审计（成功写一行、dryRun 与失败零审计）
//   - 只读端点行为不变

#include "sp_type_gui/api.hpp"
#include "test_temp_dir.hpp"
#include "sp_type_gui/write_api.hpp"

#include "sp_type/cli.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace sp_type;
using sp_type_gui::GuiReply;
using sp_type_gui::WriteReply;
using sp_type_gui::WriteRequest;
using sp_type_gui::handle_request;
using sp_type_gui::handle_write;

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
        p = sp_test::temp_root() / ("sp-type-t41-" + std::to_string(std::random_device{}()) +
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
    fs::path audit_file() const { return p / "registry" / ".audit.jsonl"; }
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

// 工作区全量文件签名（相对路径 + 内容），用于证明失败路径零写入。
static std::string tree_signature(fs::path const& root) {
    std::vector<fs::path> files;
    std::error_code       ec;
    for (auto it = fs::recursive_directory_iterator(root, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (it->is_regular_file(ec)) files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());

    std::uint64_t h = 1469598103934665603ULL;
    auto          mix = [&](std::string const& s) {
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

// ============================== 写接口调用工具 ==============================

static constexpr char const* kToken  = "0123456789abcdef";
static constexpr char const* kOrigin = "http://127.0.0.1:18081";

static WriteReply send(fs::path const& root, std::string const& path, std::string const& body,
                       std::string const& token = kToken, std::string const& origin = kOrigin,
                       std::string const& method = "POST",
                       std::string const& content_type = "application/json") {
    WriteRequest req;
    req.method       = method;
    req.path         = path;
    req.content_type = content_type;
    req.body         = body;
    req.token        = token;
    req.origin       = origin;
    return handle_write(root, req, kToken, kOrigin);
}

static sp::JsonVal json_body(std::vector<std::pair<std::string, sp::JsonVal>> const& kv) {
    sp::JsonVal o;
    for (auto const& [k, v] : kv) o[k] = v;
    return o;
}

static std::string str(sp::JsonVal const& v) { return v.strVal; }

static std::vector<std::string> audit_lines(TempDir const& t) {
    std::vector<std::string> lines;
    std::ifstream            in(t.audit_file());
    std::string              line;
    while (std::getline(in, line)) {
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

static std::string first_hex16(std::string const& s) {
    static auto is_hex = [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    };
    for (std::size_t i = 0; i + 16 <= s.size(); ++i) {
        bool ok = true;
        for (std::size_t j = 0; j < 16; ++j) {
            if (!is_hex(s[i + j])) {
                ok = false;
                break;
            }
        }
        if (ok) return s.substr(i, 16);
    }
    return {};
}

static void expect_error(WriteReply const& r, int status, std::string const& code,
                         std::string const& what) {
    CHECK_MSG(r.status == status, what + ": 期望 HTTP " + std::to_string(status) + "，实际 " +
                                      std::to_string(r.status) + " body=" + r.body);
    sp::JsonVal j;
    CHECK_MSG(parse_json(r.body, j), what + ": 响应应为 JSON");
    CHECK_MSG(j["ok"].bVal == false, what + ": ok 应为 false");
    CHECK_MSG(j["code"].strVal == code,
              what + ": code 期望 " + code + "，实际 " + j["code"].strVal);
}

// ============================== 1. 安全矩阵 ==============================

static void test_security_matrix() {
    TempDir t;
    ok_run(t.p, {"init"});
    std::string const before = tree_signature(t.p);

    sp::JsonVal base = json_body({{"key", "player"},
                                  {"className", "Player"},
                                  {"operator", "alice"},
                                  {"reason", "add type"}});
    std::string const body = base.dump();

    expect_error(send(t.p, "/api/write/add", body, ""), 403, "Forbidden", "缺 token");
    expect_error(send(t.p, "/api/write/add", body, "deadbeefdeadbeef"), 403, "Forbidden",
                 "错 token");
    expect_error(send(t.p, "/api/write/add", body, kToken, "http://127.0.0.1:9999"), 403,
                 "Forbidden", "坏 Origin");
    expect_error(send(t.p, "/api/write/add", body, kToken, kOrigin, "GET"), 405,
                 "MethodNotAllowed", "GET 写路径");
    expect_error(send(t.p, "/api/write/add", body, kToken, kOrigin, "POST", "text/plain"), 400,
                 "InvalidArgument", "坏 Content-Type");
    expect_error(send(t.p, "/api/write/add", std::string(65537, 'x')), 400, "InvalidArgument",
                 "body 超过 64KB");
    expect_error(send(t.p, "/api/write/add", "{not json"), 400, "InvalidArgument", "坏 JSON");

    sp::JsonVal noOp = base;
    noOp.objVal.erase("operator");
    expect_error(send(t.p, "/api/write/add", noOp.dump()), 400, "InvalidArgument", "缺 operator");

    sp::JsonVal blankOp = base;
    blankOp["operator"] = "   ";
    expect_error(send(t.p, "/api/write/add", blankOp.dump()), 400, "InvalidArgument",
                 "空 operator");

    sp::JsonVal noReason = base;
    noReason.objVal.erase("reason");
    expect_error(send(t.p, "/api/write/add", noReason.dump()), 400, "InvalidArgument",
                 "add 缺 reason");

    CHECK_MSG(tree_signature(t.p) == before, "安全校验失败不得写工作区");
    CHECK_MSG(!fs::exists(t.audit_file()), "安全校验失败不得写审计");
}

// ============================== 2. add 成功 + 审计 ==============================

static void test_add_success_and_audit() {
    TempDir t;
    ok_run(t.p, {"init"});

    sp::JsonVal body = json_body({{"key", "player"},
                                  {"className", "Player"},
                                  {"operator", "alice"},
                                  {"reason", "新增玩家类型"}});
    WriteReply const r = send(t.p, "/api/write/add", body.dump());
    CHECK_MSG(r.status == 200, "add 应 200，实际 " + std::to_string(r.status) + " " + r.body);
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK_MSG(j["ok"].bVal == true, "add 应 ok");
    CHECK_MSG(j["dryRun"].bVal == false, "add 应 dryRun=false");
    CHECK_MSG(contains(j["output"].strVal, "已新增"), "output 应含「已新增」");
    CHECK_MSG(fs::exists(t.type_file("player")), "登记文件应出现");

    std::vector<std::string> const lines = audit_lines(t);
    CHECK_MSG(lines.size() == 1, "成功写应恰好 1 行审计，实际 " + std::to_string(lines.size()));
    if (!lines.empty()) {
        sp::JsonVal a;
        CHECK(parse_json(lines.back(), a));
        CHECK_MSG(a["operator"].strVal == "alice", "审计 operator");
        CHECK_MSG(a["action"].strVal == "/api/write/add", "审计 action");
        CHECK_MSG(a["key"].strVal == "player", "审计 key");
        CHECK_MSG(a["reason"].strVal == "新增玩家类型", "审计 reason");
        CHECK_MSG(a["dryRun"].bVal == false, "审计 dryRun");
        CHECK_MSG(!a["ts"].strVal.empty(), "审计 ts 非空");
    }
}

// ============================== 3. dryRun 零写入零审计 ==============================

static void test_dry_run_zero_write() {
    TempDir t;
    ok_run(t.p, {"init"});

    sp::JsonVal body = json_body({{"key", "player"},
                                  {"className", "Player"},
                                  {"operator", "alice"},
                                  {"reason", "预览"},
                                  {"dryRun", true}});
    WriteReply const r = send(t.p, "/api/write/add", body.dump());
    CHECK_MSG(r.status == 200, "dryRun add 应 200，实际 " + std::to_string(r.status) + " " + r.body);
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK(j["ok"].bVal == true);
    CHECK_MSG(j["dryRun"].bVal == true, "dryRun 应为 true");
    CHECK_MSG(!fs::exists(t.type_file("player")), "dryRun 不得创建登记文件");
    CHECK_MSG(!fs::exists(t.audit_file()), "dryRun 不得写审计");
}

// ============================== 4. deny 下字段改名失败且字节不变 ==============================

static void test_deny_field_rename() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "gold", "--type", "sp::i32"});
    ok_run(t.p, {"protect", "set", "player", "--field", "gold", "deny"});

    std::string const before = read_all(t.type_file("player"));

    sp::JsonVal body = json_body({{"key", "player"},
                                  {"name", "gold"},
                                  {"newName", "gold2"},
                                  {"operator", "alice"},
                                  {"reason", "尝试改名"}});
    WriteReply const r = send(t.p, "/api/write/field/rename", body.dump());
    CHECK_MSG(r.status == 500, "deny 应失败（500），实际 " + std::to_string(r.status));
    sp::JsonVal j;
    CHECK(parse_json(r.body, j));
    CHECK_MSG(j["ok"].bVal == false, "deny 应 ok=false");
    CHECK_MSG(j["code"].strVal == "CommandFailed", "deny code 应为 CommandFailed");
    CHECK_MSG(contains(j["message"].strVal, "deny"), "message 应说明 deny");
    CHECK_MSG(read_all(t.type_file("player")) == before, "失败不得改动登记字节");
    CHECK_MSG(audit_lines(t).empty(), "失败不得写审计");
}

// ============================== 5. ask 全流程（提案 → 批准 → 执行 → 令牌复用失败） ==============================

static void test_ask_flow() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "gold", "--type", "sp::i32"});

    // 1) 设置字段级 ask
    sp::JsonVal setBody = json_body({{"key", "player"},
                                     {"field", "gold"},
                                     {"level", "ask"},
                                     {"operator", "alice"},
                                     {"reason", "改为 ask"}});
    CHECK_MSG(send(t.p, "/api/write/protect/set", setBody.dump()).status == 200, "protect set ask");

    // 2) 无 approve 改名 → 失败
    sp::JsonVal renameNo = json_body({{"key", "player"},
                                      {"name", "gold"},
                                      {"newName", "gold2"},
                                      {"operator", "alice"},
                                      {"reason", "无令牌改名"}});
    WriteReply r = send(t.p, "/api/write/field/rename", renameNo.dump());
    CHECK_MSG(r.status == 500, "ask 无令牌应失败，实际 " + std::to_string(r.status));

    // 3) 生成提案
    sp::JsonVal propose = json_body({{"key", "player"},
                                     {"field", "gold"},
                                     {"op", "rename"},
                                     {"newValue", "gold2"},
                                     {"operator", "alice"},
                                     {"reason", "申请改名"}});
    r = send(t.p, "/api/write/protect/propose", propose.dump());
    CHECK_MSG(r.status == 200, "propose 应 200，实际 " + std::to_string(r.status) + " " + r.body);
    sp::JsonVal pj;
    CHECK(parse_json(r.body, pj));
    std::string const id = first_hex16(pj["output"].strVal);
    CHECK_MSG(id.size() == 16, "应从 output 提取 16 位提案 id，实际 output=" + pj["output"].strVal);
    if (id.empty()) return;

    // 4) 批准（所有非 render/ratify 写操作都要求 reason）
    sp::JsonVal approve = json_body({{"proposalId", id},
                                     {"operator", "reviewer"},
                                     {"reason", "审阅通过"}});
    r = send(t.p, "/api/write/protect/approve", approve.dump());
    CHECK_MSG(r.status == 200, "approve 应 200，实际 " + std::to_string(r.status) + " " + r.body);

    // 5) 带令牌改名 → 成功
    sp::JsonVal renameOk = json_body({{"key", "player"},
                                      {"name", "gold"},
                                      {"newName", "gold2"},
                                      {"approve", id},
                                      {"operator", "alice"},
                                      {"reason", "令牌改名"}});
    r = send(t.p, "/api/write/field/rename", renameOk.dump());
    CHECK_MSG(r.status == 200, "带令牌改名应 200，实际 " + std::to_string(r.status) + " " + r.body);
    CHECK_MSG(fs::exists(t.type_file("player")), "登记文件应仍在");

    // 6) 复用同一令牌 → 失败
    sp::JsonVal reuse = json_body({{"key", "player"},
                                   {"name", "gold2"},
                                   {"newName", "gold3"},
                                   {"approve", id},
                                   {"operator", "alice"},
                                   {"reason", "复用令牌"}});
    r = send(t.p, "/api/write/field/rename", reuse.dump());
    CHECK_MSG(r.status == 500, "复用令牌应失败，实际 " + std::to_string(r.status));

    CHECK_MSG(audit_lines(t).size() == 4,
              "成功操作应为 4 行审计（set/propose/approve/rename），实际 " +
                  std::to_string(audit_lines(t).size()));
}

// ============================== 6. version publish ==============================

static void test_version_publish() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "gold", "--type", "sp::i32"});

    sp::JsonVal body = json_body({{"key", "player"},
                                  {"version", std::uint64_t{1}},
                                  {"operator", "alice"},
                                  {"reason", "冻结 v1"}});
    WriteReply const r = send(t.p, "/api/write/version/publish", body.dump());
    CHECK_MSG(r.status == 200, "publish 应 200，实际 " + std::to_string(r.status) + " " + r.body);
    CHECK_MSG(fs::exists(t.p / "registry" / "versions" / "player" / "1.json"),
              "应生成版本快照 registry/versions/player/1.json");
}

// ============================== 7. render ==============================

static void test_render() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});

    // render 不需要 reason，只要求 operator
    sp::JsonVal body = json_body({{"operator", "alice"}});
    WriteReply const r = send(t.p, "/api/write/render", body.dump());
    CHECK_MSG(r.status == 200, "render 应 200，实际 " + std::to_string(r.status) + " " + r.body);

    std::size_t count = 0;
    std::error_code ec;
    if (fs::is_directory(t.generated_dir(), ec)) {
        for (auto const& e : fs::directory_iterator(t.generated_dir())) {
            if (e.is_regular_file()) ++count;
        }
    }
    CHECK_MSG(count > 0, "render 后 generated/ 应至少有一个文件");
}

// ============================== 8. migrate ==============================

static void test_migrate() {
    TempDir t;
    ok_run(t.p, {"init"});

    std::string const v1 =
        "{\n"
        "  \"schemaVersion\": 1,\n"
        "  \"key\": \"player\",\n"
        "  \"typeId\": 1001,\n"
        "  \"className\": \"Player\",\n"
        "  \"aliases\": [],\n"
        "  \"status\": \"active\",\n"
        "  \"sourceFile\": \"\",\n"
        "  \"currentVersion\": 1,\n"
        "  \"fields\": [\n"
        "    { \"name\": \"gold\", \"type\": \"sp::i32\", \"defaultValue\": \"0\", "
        "\"opaqueCpp\": false }\n"
        "  ]\n"
        "}\n";
    write_all(t.type_file("player"), v1);

    sp::JsonVal body = json_body({{"operator", "alice"}, {"reason", "升级 v2"}});
    WriteReply const r = send(t.p, "/api/write/migrate", body.dump());
    CHECK_MSG(r.status == 200, "migrate 应 200，实际 " + std::to_string(r.status) + " " + r.body);
    CHECK_MSG(contains(read_all(t.type_file("player")), "\"schemaVersion\": 2"),
              "migrate 后应为 schemaVersion 2");
}

// ============================== 9. 失败不产生审计行 ==============================

static void test_failure_no_audit() {
    TempDir t;
    ok_run(t.p, {"init"});

    sp::JsonVal add = json_body({{"key", "player"},
                                 {"className", "Player"},
                                 {"operator", "alice"},
                                 {"reason", "首次新增"}});
    CHECK_MSG(send(t.p, "/api/write/add", add.dump()).status == 200, "首次 add 应成功");
    std::size_t const before = audit_lines(t).size();
    CHECK_MSG(before == 1, "首次 add 应有 1 行审计");

    CHECK_MSG(send(t.p, "/api/write/add", add.dump()).status == 500, "重复 add 应失败");
    CHECK_MSG(audit_lines(t).size() == before, "失败操作不得追加审计行");
}

// ============================== 10. 只读端点不变 + 未知写路由 404 ==============================

static void test_readonly_contract_and_unknown_route() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});

    CoreApi core(t.p);
    GuiReply const page = handle_request(core, "GET", "/");
    CHECK_MSG(page.status == 200, "GET / 应 200");
    CHECK_MSG(contains(page.content_type, "text/html"), "GET / 应为 text/html");
    CHECK_MSG(contains(page.body, "类型工作台"), "页面应含工作台标题");
    CHECK_MSG(contains(page.body, "SP_TOKEN"), "页面应内嵌 SP_TOKEN 占位");

    CHECK_MSG(handle_request(core, "GET", "/api/status").status == 200, "GET status 应 200");
    CHECK_MSG(handle_request(core, "POST", "/api/types").status == 405, "POST 只读端点应 405");

    // 未加反斜杠的未知写路由
    sp::JsonVal body = json_body({{"operator", "alice"}, {"reason", "x"}});
    expect_error(send(t.p, "/api/write/nope", body.dump()), 404, "NotFound", "未知写路由");
}

// ============================== main ==============================

int main() {
    std::cout << "sp-type T-41 gui write tests\n";

    struct {
        char const* name;
        void (*fn)();
    } const cases[] = {
        {"安全矩阵", test_security_matrix},
        {"add 成功与审计", test_add_success_and_audit},
        {"dryRun 零写入", test_dry_run_zero_write},
        {"deny 字段改名失败", test_deny_field_rename},
        {"ask 全流程", test_ask_flow},
        {"version publish", test_version_publish},
        {"render", test_render},
        {"migrate", test_migrate},
        {"失败零审计", test_failure_no_audit},
        {"只读端点与未知路由", test_readonly_contract_and_unknown_route},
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
