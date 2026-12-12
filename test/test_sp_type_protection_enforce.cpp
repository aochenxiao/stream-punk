// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-21 / T-22 测试：保护策略执行判定（含六类绕过负向矩阵）
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（沿用
// test_sp_type_protection.cpp 的做法），通过临时目录直接调用 run_cli()，
// main() 由 SP_TYPE_CLI_NO_MAIN 关掉（见 tools/sp-type/CMakeLists.txt 末尾）。
//
// 覆盖任务书 §7 的 1–9 项；第 10 项（既有 ctest 全绿）由构建服务的 run_tests 汇总证明。
//
// 六类路径：
//   1 改字段名    field rename <key> <old> --new <new>
//   2 删字段      field remove <key> <name> --allow-drop
//   3 调序        field move <key> <name> --to <index>
//   4 改字段类型  field set-type <key> <name> --type <CppType>
//   5 删所属类型  delete <key> --reason <text>
//   6 改 className rename <key> --class <NewClassName>

#include "sp_type/cli.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cctype>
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
        p = sp_test::temp_root() / ("sp-type-t21-" + std::to_string(std::random_device{}()) +
                                          "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
    fs::path types_dir() const { return p / "registry" / "types"; }
    fs::path generated_dir() const { return p / "generated"; }
    fs::path proposals_dir() const { return p / "registry" / ".proposals"; }
    fs::path signatures_file() const { return p / "registry" / "policy-signatures.json"; }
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

// 解析 JSON；失败返回 false（不让测试因未捕获异常整体中断）
static bool parse_json(std::string const& text, sp::JsonVal& out) {
    try {
        out = sp::JsonVal::parse(text);
        return true;
    } catch (std::exception const&) {
        return false;
    }
}

// 建一个含 player 类型（name/level 两个字段）的小工程
static void setup_player(TempDir const& t) {
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string", "--default", "\"\""});
    ok_run(t.p, {"field", "add", "player", "level", "--type", "i32", "--default", "0"});
}

// 从输出里取 16 位十六进制提案 id（边界必须是「非十六进制字符」）
static std::string extract_hex16(std::string const& s) {
    auto ishex = [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    };
    for (std::size_t i = 0; i + 16 <= s.size(); ++i) {
        bool ok = true;
        for (std::size_t j = 0; j < 16; ++j) {
            if (!ishex(s[i + j])) {
                ok = false;
                break;
            }
        }
        if (!ok) continue;
        bool const left  = i == 0 || !ishex(s[i - 1]);
        bool const right = i + 16 >= s.size() || !ishex(s[i + 16]);
        if (left && right) return s.substr(i, 16);
    }
    return "";
}

// ============================== 1. deny 六类一律拒绝 ==============================

static void test_deny_six_paths() {
    TempDir t;
    setup_player(t);
    ok_run(t.p, {"protect", "set", "player", "deny"});   // 类型级 deny → 所有字段生效

    std::string const before = read_all(t.type_file("player"));

    struct Case {
        char const* name;
        std::vector<std::string> args;
        std::vector<std::string> withApprove;
    } const cases[] = {
        {"字段改名", {"field", "rename", "player", "name", "--new", "title"},
         {"field", "rename", "player", "name", "--new", "title", "--approve", "0123456789abcdef"}},
        {"字段删除", {"field", "remove", "player", "name", "--allow-drop"},
         {"field", "remove", "player", "name", "--allow-drop", "--approve", "0123456789abcdef"}},
        {"字段调序", {"field", "move", "player", "name", "--to", "1"},
         {"field", "move", "player", "name", "--to", "1", "--approve", "0123456789abcdef"}},
        {"字段改类型", {"field", "set-type", "player", "name", "--type", "i64"},
         {"field", "set-type", "player", "name", "--type", "i64", "--approve", "0123456789abcdef"}},
        {"删除类型", {"delete", "player", "--reason", "不再需要"},
         {"delete", "player", "--reason", "不再需要", "--approve", "0123456789abcdef"}},
        {"改类名", {"rename", "player", "--class", "Player2"},
         {"rename", "player", "--class", "Player2", "--approve", "0123456789abcdef"}},
    };

    for (auto const& c : cases) {
        RunResult r = run(t.p, c.args);
        CHECK_MSG(r.code == kExitError,
                  std::string("deny 应拒绝（exit 1）: ") + c.name + "，实际 " +
                      std::to_string(r.code));
        CHECK_MSG(contains(r.out + r.err, "deny") || contains(r.out + r.err, "禁止"),
                  std::string("deny 拒绝应有明确提示: ") + c.name);

        // 带 --approve 也必须被拒绝（deny 不能绕过）
        r = run(t.p, c.withApprove);
        CHECK_MSG(r.code == kExitError,
                  std::string("deny 带 --approve 仍应拒绝（exit 1）: ") + c.name + "，实际 " +
                      std::to_string(r.code));
    }

    CHECK_MSG(read_all(t.type_file("player")) == before, "deny 拒绝时登记文件必须字节不变");
}

// ============================== 2. ask 未批准全部拦截 ==============================

static void test_ask_without_approval() {
    TempDir t;
    setup_player(t);
    ok_run(t.p, {"protect", "set", "player", "ask"});

    std::string const before = read_all(t.type_file("player"));

    struct Case {
        char const* name;
        std::vector<std::string> args;
    } const cases[] = {
        {"字段改名", {"field", "rename", "player", "name", "--new", "title"}},
        {"字段删除", {"field", "remove", "player", "name", "--allow-drop"}},
        {"字段调序", {"field", "move", "player", "name", "--to", "1"}},
        {"字段改类型", {"field", "set-type", "player", "name", "--type", "i64"}},
        {"删除类型", {"delete", "player", "--reason", "不再需要"}},
        {"改类名", {"rename", "player", "--class", "Player2"}},
    };

    for (auto const& c : cases) {
        RunResult r = run(t.p, c.args);
        CHECK_MSG(r.code == kExitError,
                  std::string("ask 未批准应拒绝（exit 1）: ") + c.name + "，实际 " +
                      std::to_string(r.code));
        CHECK_MSG(contains(r.out + r.err, "批准") || contains(r.out + r.err, "propose"),
                  std::string("ask 未批准应提示先提案: ") + c.name);
    }

    CHECK_MSG(read_all(t.type_file("player")) == before, "ask 未批准拒绝时登记文件必须字节不变");

    // propose 语义：allow 无需批准（exit 2），deny 不能提案（exit 1）
    ok_run(t.p, {"protect", "set", "player", "allow"});
    RunResult r = run(t.p, {"protect", "propose", "player", "--field", "name", "--op", "rename",
                            "--new", "title", "--reason", "x"});
    CHECK_MSG(r.code == kExitUsage, "allow 时 propose 应返回 exit 2（无需批准），实际 " +
                                        std::to_string(r.code));

    ok_run(t.p, {"protect", "set", "player", "deny"});
    r = run(t.p, {"protect", "propose", "player", "--field", "name", "--op", "rename", "--new",
                  "title", "--reason", "x"});
    CHECK_MSG(r.code == kExitError, "deny 时 propose 应返回 exit 1（不能提案），实际 " +
                                        std::to_string(r.code));

    ok_run(t.p, {"protect", "set", "player", "ask"});
    // 目标不存在 → 1；缺 --new / --reason → 2
    CHECK(run(t.p, {"protect", "propose", "nobody", "--op", "delete", "--reason", "x"}).code ==
          kExitError);
    CHECK(run(t.p, {"protect", "propose", "player", "--field", "nope", "--op", "rename", "--new",
                    "x", "--reason", "y"})
              .code == kExitError);
    CHECK(run(t.p, {"protect", "propose", "player", "--field", "name", "--op", "rename",
                    "--reason", "x"})
              .code == kExitUsage);
    CHECK(run(t.p, {"protect", "propose", "player", "--field", "name", "--op", "rename", "--new",
                    "x"})
              .code == kExitUsage);
}

// ============================== 3. ask 完整流程 + 一次性消费 ==============================

static void test_ask_full_flow_and_consume() {
    TempDir t;
    setup_player(t);
    ok_run(t.p, {"protect", "set", "player", "ask"});

    RunResult p = ok_run(t.p, {"protect", "propose", "player", "--field", "name", "--op", "rename",
                               "--new", "title", "--reason", "业务方要求改名"});
    std::string const id = extract_hex16(p.out);
    CHECK_MSG(id.size() == 16, "propose 输出应包含 16 位提案 id，实际输出: " + p.out);

    // 提案文件存在且为 pending
    sp::JsonVal pj;
    CHECK(parse_json(read_all(t.proposals_dir() / (id + ".json")), pj));
    CHECK(pj["status"].strVal == "pending");
    CHECK(pj["policy"].strVal == "ask");
    CHECK(pj["op"].strVal == "rename");

    ok_run(t.p, {"protect", "approve", id, "--by", "alice"});
    CHECK(parse_json(read_all(t.proposals_dir() / (id + ".json")), pj));
    CHECK(pj["status"].strVal == "approved");
    CHECK(pj["approvedBy"].strVal == "alice");

    ok_run(t.p, {"field", "rename", "player", "name", "--new", "title", "--approve", id});

    // 字段确实改名；提案被标记 consumed
    CHECK(parse_json(read_all(t.type_file("player")), pj));
    CHECK(pj["fields"][std::size_t(0)]["name"].strVal == "title");
    sp::JsonVal cj;
    CHECK(parse_json(read_all(t.proposals_dir() / (id + ".json")), cj));
    CHECK_MSG(cj["status"].strVal == "consumed", "执行成功后提案必须标记 consumed，实际 " +
                                                     cj["status"].strVal);

    // 同一令牌再次使用 → ApprovalMismatch（exit 1）
    RunResult again = run(t.p, {"field", "rename", "player", "title", "--new", "sub", "--approve",
                                id});
    CHECK_MSG(again.code == kExitError, "已消费的令牌再次使用应被拒绝（exit 1），实际 " +
                                            std::to_string(again.code));
}

// ============================== 4. 令牌绑定具体变更 ==============================

static void test_token_bound_to_change() {
    TempDir t;
    setup_player(t);
    ok_run(t.p, {"protect", "set", "player", "ask"});

    RunResult p = ok_run(t.p, {"protect", "propose", "player", "--field", "name", "--op", "rename",
                               "--new", "silver", "--reason", "改名"});
    std::string const id = extract_hex16(p.out);
    CHECK(id.size() == 16);

    ok_run(t.p, {"protect", "approve", id, "--by", "alice"});
    std::string const before = read_all(t.type_file("player"));

    // 批准的是 name→silver，执行 name→bronze 必须被拒（ApprovalMismatch）
    RunResult r = run(t.p, {"field", "rename", "player", "name", "--new", "bronze", "--approve",
                            id});
    CHECK_MSG(r.code == kExitError, "令牌绑定不匹配应 exit 1，实际 " + std::to_string(r.code));
    CHECK_MSG(contains(r.out + r.err, "不匹配") || contains(r.out + r.err, "令牌"),
              "应提示令牌与变更不匹配");
    CHECK_MSG(read_all(t.type_file("player")) == before, "令牌不匹配时登记文件必须字节不变");

    // 匹配的变更可以执行
    ok_run(t.p, {"field", "rename", "player", "name", "--new", "silver", "--approve", id});
    sp::JsonVal j;
    CHECK(parse_json(read_all(t.type_file("player")), j));
    CHECK(j["fields"][std::size_t(0)]["name"].strVal == "silver");
}

// ============================== 5. 删类型按最严策略判定 ==============================

static void test_delete_strictest() {
    {
        // 类型 allow，但某字段 ask → 删类型需要批准
        TempDir t;
        setup_player(t);
        ok_run(t.p, {"protect", "set", "player", "--field", "name", "ask"});

        RunResult r = run(t.p, {"delete", "player", "--reason", "x"});
        CHECK_MSG(r.code == kExitError, "字段 ask 时删类型应 exit 1，实际 " +
                                            std::to_string(r.code));

        RunResult p = ok_run(t.p, {"protect", "propose", "player", "--op", "delete", "--reason",
                                   "x"});
        std::string const id = extract_hex16(p.out);
        CHECK(id.size() == 16);
        ok_run(t.p, {"protect", "approve", id, "--by", "alice"});
        ok_run(t.p, {"delete", "player", "--reason", "x", "--approve", id});

        sp::JsonVal j;
        CHECK(parse_json(read_all(t.type_file("player")), j));
        CHECK(j["status"].strVal == "deleted");
    }
    {
        // 类型 allow，但某字段 deny → 删类型直接拒绝（最严）
        TempDir t;
        setup_player(t);
        ok_run(t.p, {"protect", "set", "player", "--field", "level", "deny"});
        std::string const before = read_all(t.type_file("player"));

        RunResult r = run(t.p, {"delete", "player", "--reason", "x"});
        CHECK_MSG(r.code == kExitError, "字段 deny 时删类型应 exit 1，实际 " +
                                            std::to_string(r.code));
        r = run(t.p, {"delete", "player", "--reason", "x", "--approve", "0123456789abcdef"});
        CHECK_MSG(r.code == kExitError, "字段 deny 时删类型带 --approve 仍应 exit 1，实际 " +
                                            std::to_string(r.code));
        CHECK(read_all(t.type_file("player")) == before);
    }
}

// ============================== 6. 手改 JSON → check 3；ratify → check 0 ==============================

static void test_hand_edit_then_ratify() {
    TempDir t;
    setup_player(t);
    ok_run(t.p, {"render"});

    RunResult r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "默认 allow 仓库 check 应通过，实际 " + std::to_string(r.code));

    // 手工把类型级策略改成 deny（模拟绕过工具直接编辑登记文件）
    sp::JsonVal j;
    CHECK(parse_json(read_all(t.type_file("player")), j));
    j["protection"] = sp::JsonVal(std::string("deny"));
    write_all(t.type_file("player"), j.dump(2) + "\n");

    r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitCheckFailed, "手改策略未签署 check 应 exit 3，实际 " +
                                              std::to_string(r.code));
    CHECK_MSG(contains(r.out + r.err, "未签署"), "check 应报「策略变更未签署」");
    CHECK_MSG(contains(r.out + r.err, "player"), "check 应指出具体类型 key");

    // ratify 全量签署后 check 通过
    ok_run(t.p, {"ratify", "--by", "alice"});
    CHECK(fs::exists(t.signatures_file()));
    r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "ratify 后 check 应通过，实际 " + std::to_string(r.code));
}

// ============================== 7. protect set 自动签署 ==============================

static void test_protect_set_auto_signs() {
    TempDir t;
    setup_player(t);
    ok_run(t.p, {"render"});
    CHECK(run(t.p, {"check"}).code == kExitOk);

    ok_run(t.p, {"protect", "set", "player", "deny"});
    CHECK_MSG(fs::exists(t.signatures_file()), "protect set 后应生成签署文件");
    RunResult r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "protect set 自动签署后 check 应通过，实际 " +
                                     std::to_string(r.code));

    sp::JsonVal sj;
    CHECK(parse_json(read_all(t.signatures_file()), sj));
    CHECK(sj["signatures"].objVal.count("player") == 1);
}

// ============================== 8. 默认 allow 仓库不误报 ==============================

static void test_default_allow_not_reported() {
    TempDir t;
    setup_player(t);
    ok_run(t.p, {"render"});

    RunResult r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "默认 allow 仓库 check 应 exit 0，实际 " + std::to_string(r.code));
    CHECK_MSG(!contains(r.out + r.err, "未签署"), "默认 allow 仓库不得误报未签署");
    CHECK_MSG(!fs::exists(t.signatures_file()), "默认 allow 仓库不应凭空生成签署文件");
}

// ============================== 9. protection 不进生成物（回归） ==============================

static void test_protection_not_in_generated() {
    TempDir t;
    setup_player(t);
    ok_run(t.p, {"render"});

    std::map<std::string, std::string> before;
    for (auto const& entry : fs::directory_iterator(t.generated_dir())) {
        if (!entry.is_regular_file()) continue;
        before[entry.path().filename().string()] = read_all(entry.path());
    }
    CHECK_MSG(!before.empty(), "render 应产出至少一个生成物");

    ok_run(t.p, {"protect", "set", "player", "deny"});
    ok_run(t.p, {"protect", "set", "player", "--field", "name", "ask"});
    ok_run(t.p, {"render"});

    std::map<std::string, std::string> after;
    for (auto const& entry : fs::directory_iterator(t.generated_dir())) {
        if (!entry.is_regular_file()) continue;
        after[entry.path().filename().string()] = read_all(entry.path());
    }
    CHECK(before.size() == after.size());
    for (auto const& [name, content] : before) {
        auto it = after.find(name);
        CHECK_MSG(it != after.end(), "生成物缺失: " + name);
        if (it != after.end()) CHECK_MSG(it->second == content, "生成物必须逐字节一致: " + name);
    }
    for (auto const& [name, content] : after) {
        CHECK_MSG(!contains(content, "protection"), "protection 不得进入生成物: " + name);
    }
}


// ============================== 10. 签署指纹不受字段身份影响（缺陷回归） ==============================

static void setup_named_gold(TempDir const& t) {
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string", "--default", "\"\""});
    ok_run(t.p, {"field", "add", "player", "gold", "--type", "i32", "--default", "0"});
}

// 生成提案、批准，返回 id（调用方负责携带 --approve <id> 执行）。
static std::string propose_and_approve(fs::path const& root,
                                       std::vector<std::string> const& proposeArgs) {
    RunResult p = ok_run(root, proposeArgs);
    std::string const id = extract_hex16(p.out);
    CHECK_MSG(id.size() == 16, "提案应返回 16 位 id，输出: " + p.out);
    ok_run(root, {"protect", "approve", id, "--by", "pm"});
    return id;
}

static void test_signature_ignores_field_identity() {
    TempDir t;
    setup_named_gold(t);
    ok_run(t.p, {"protect", "set", "player", "--field", "gold", "ask"});   // 非默认策略 + 自动签署
    ok_run(t.p, {"render"});
    CHECK_MSG(run(t.p, {"check"}).code == kExitOk, "初始非默认策略签署后 check 应为 0");

    // 1) 经批准的字段改名 gold -> silver：策略未变，不得误报未签署
    std::string id = propose_and_approve(
        t.p, {"protect", "propose", "player", "--field", "gold", "--op", "rename", "--new",
              "silver", "--reason", "改名"});
    ok_run(t.p, {"field", "rename", "player", "gold", "--new", "silver", "--approve", id});
    ok_run(t.p, {"render"});
    RunResult r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "经批准字段改名后 check 应 exit 0（指纹不应包含字段名），实际 " +
                                     std::to_string(r.code));
    CHECK_MSG(!contains(r.out + r.err, "未签署"), "经批准字段改名不得报未签署");

    // 2) field add（新增 allow 字段）不应改变策略指纹
    ok_run(t.p, {"field", "add", "player", "extra", "--type", "i32", "--default", "0"});
    ok_run(t.p, {"render"});
    r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "field add 后 check 应 exit 0（allow 字段不计入指纹），实际 " +
                                     std::to_string(r.code));

    // 3) 经批准的调序（silver 下标 1 -> 2）
    id = propose_and_approve(
        t.p, {"protect", "propose", "player", "--field", "silver", "--op", "move", "--new", "2",
              "--reason", "调序"});
    ok_run(t.p, {"field", "move", "player", "silver", "--to", "2", "--approve", id});
    ok_run(t.p, {"render"});
    r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "经批准调序后 check 应 exit 0（指纹不应包含顺序），实际 " +
                                     std::to_string(r.code));

    // 4) 经批准的改类型
    id = propose_and_approve(
        t.p, {"protect", "propose", "player", "--field", "silver", "--op", "set-type", "--new",
              "i64", "--reason", "改类型"});
    ok_run(t.p, {"field", "set-type", "player", "silver", "--type", "i64", "--approve", id});
    ok_run(t.p, {"render"});
    r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "经批准改类型后 check 应 exit 0（指纹不应包含类型），实际 " +
                                     std::to_string(r.code));

    // 5) 经批准的删字段（ask 字段进入墓碑，objectId+protection 保留 → 指纹不变）
    id = propose_and_approve(
        t.p, {"protect", "propose", "player", "--field", "silver", "--op", "remove", "--reason",
              "删字段"});
    ok_run(t.p, {"field", "remove", "player", "silver", "--allow-drop", "--approve", id});
    ok_run(t.p, {"render"});
    r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "经批准删 ask 字段后 check 应 exit 0（墓碑保留策略），实际 " +
                                     std::to_string(r.code));

    // 6) 直接手改 protection → 未签署（回归）；ratify → 恢复
    sp::JsonVal j;
    CHECK(parse_json(read_all(t.type_file("player")), j));
    j["protection"] = sp::JsonVal(std::string("deny"));
    write_all(t.type_file("player"), j.dump(2) + "\n");
    r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitCheckFailed, "手改 protection 后 check 应 exit 3，实际 " +
                                              std::to_string(r.code));
    CHECK(contains(r.out + r.err, "未签署"));
    ok_run(t.p, {"ratify", "--by", "alice"});
    CHECK_MSG(run(t.p, {"check"}).code == kExitOk, "ratify 后 check 应 exit 0");

    // 7) 直接手改字段名（不改 protection）→ 指纹不变，check 仍 0
    CHECK(parse_json(read_all(t.type_file("player")), j));
    for (auto& f : j["fields"].arrVal) {
        if (f["name"].strVal == "extra") f["name"] = sp::JsonVal(std::string("bonus"));
    }
    write_all(t.type_file("player"), j.dump(2) + "\n");
    ok_run(t.p, {"render"});
    r = run(t.p, {"check"});
    CHECK_MSG(r.code == kExitOk, "手改字段名（策略未变）后 check 应 exit 0，实际 " +
                                     std::to_string(r.code));
    CHECK_MSG(!contains(r.out + r.err, "未签署"), "手改字段名不得误报未签署");
}

// ============================== main ==============================

int main() {
    std::cout << "sp-type T-21 protection enforcement tests\n";

    struct {
        char const* name;
        void (*fn)();
    } const cases[] = {
        {"deny六类", test_deny_six_paths},
        {"ask未批准六类", test_ask_without_approval},
        {"ask完整流程与一次性消费", test_ask_full_flow_and_consume},
        {"令牌绑定变更", test_token_bound_to_change},
        {"删类型最严判定", test_delete_strictest},
        {"手改JSON与ratify", test_hand_edit_then_ratify},
        {"protect set自动签署", test_protect_set_auto_signs},
        {"默认allow不误报", test_default_allow_not_reported},
        {"生成物不含protection", test_protection_not_in_generated},
        {"签署指纹不受字段身份影响", test_signature_ignores_field_identity},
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
