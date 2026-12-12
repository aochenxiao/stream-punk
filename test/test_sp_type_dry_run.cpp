// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-31 测试：写命令 --dry-run（preview，不落盘）
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（同其他 sp-type 测试）。
// 端到端用例走临时目录 + 直接调用 run_cli()，不 fork 进程；
// main() 由 SP_TYPE_CLI_NO_MAIN 关掉（见 tools/sp-type/CMakeLists.txt 末尾）。
//
// 证据方式：对工作区（root 下全部文件，排除 registry/.lock）做「相对路径 + 内容」的
// SHA256 汇总指纹，断言 dry-run 前后**逐字节完全一致**。
// 覆盖任务书 §4 的 1–11；第 12 项（既有 ctest 全绿）由构建服务的 run_tests 汇总证明。

#include "sp_type/cli.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/model.hpp"
#include "sp_type/protection.hpp"
#include "sp_type/registry.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cstdint>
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

// ============================== SHA-256 ==============================

namespace {

inline std::uint32_t rotr32(std::uint32_t x, int n) {
    return (x >> n) | (x << (32 - n));
}

std::string sha256_hex(std::string const& input) {
    static std::uint32_t const k[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u,
        0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu,
        0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu,
        0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
        0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
        0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
        0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u,
        0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u,
        0xc67178f2u};

    std::uint32_t H[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                          0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};

    std::vector<std::uint8_t> msg(input.begin(), input.end());
    std::uint64_t const       bitLen = static_cast<std::uint64_t>(msg.size()) * 8u;
    msg.push_back(0x80);
    while (msg.size() % 64 != 56) msg.push_back(0x00);
    for (int i = 7; i >= 0; --i) {
        msg.push_back(static_cast<std::uint8_t>((bitLen >> (i * 8)) & 0xFFu));
    }

    for (std::size_t off = 0; off < msg.size(); off += 64) {
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            std::size_t const j = off + static_cast<std::size_t>(i) * 4;
            w[i] = (static_cast<std::uint32_t>(msg[j]) << 24) |
                   (static_cast<std::uint32_t>(msg[j + 1]) << 16) |
                   (static_cast<std::uint32_t>(msg[j + 2]) << 8) |
                   static_cast<std::uint32_t>(msg[j + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            std::uint32_t const s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
            std::uint32_t const s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        std::uint32_t a = H[0], b = H[1], c = H[2], d = H[3];
        std::uint32_t e = H[4], f = H[5], g = H[6], h = H[7];

        for (int i = 0; i < 64; ++i) {
            std::uint32_t const S1  = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
            std::uint32_t const ch  = (e & f) ^ ((~e) & g);
            std::uint32_t const t1  = h + S1 + ch + k[i] + w[i];
            std::uint32_t const S0  = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
            std::uint32_t const maj = (a & b) ^ (a & c) ^ (b & c);
            std::uint32_t const t2  = S0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }

        H[0] += a;
        H[1] += b;
        H[2] += c;
        H[3] += d;
        H[4] += e;
        H[5] += f;
        H[6] += g;
        H[7] += h;
    }

    static char const* digits = "0123456789abcdef";
    std::string        out;
    out.reserve(64);
    for (int i = 0; i < 8; ++i) {
        for (int shift = 28; shift >= 0; shift -= 4) {
            out.push_back(digits[(H[i] >> shift) & 0xFu]);
        }
    }
    return out;
}

} // namespace

// ============================== 工作区指纹 ==============================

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
    工作区汇总指纹：root 下全部普通文件（排除 registry/.lock —— 锁文件不属于内容状态）
    按相对路径升序排列，拼成 "<rel>\n<sha256(content)>\n"，再对整串取 SHA256。
    任何文件的增删或内容变化都会改变它。
*/
static std::string workspace_fingerprint(fs::path const& root) {
    std::vector<std::pair<std::string, fs::path>> files;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file()) continue;
        fs::path const rel = fs::relative(it->path(), root, ec);
        if (ec) break;
        std::string const relStr = rel.generic_string();
        if (relStr == "registry/.lock") continue;   // 写命令的互斥锁，不属于内容状态
        files.emplace_back(relStr, it->path());
    }
    std::sort(files.begin(), files.end(),
              [](auto const& a, auto const& b) { return a.first < b.first; });

    std::string agg;
    for (auto const& [rel, path] : files) {
        agg += rel;
        agg += '\n';
        agg += sha256_hex(read_all(path));
        agg += '\n';
    }
    return sha256_hex(agg);
}

// ============================== 临时目录 / 运行命令 ==============================

struct TempDir {
    fs::path p;
    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-t31-" + std::to_string(std::random_device{}()) +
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
    fs::path type_file(std::string const& key) const { return types_dir() / (key + ".json"); }
    fs::path version_file(std::string const& key, int v) const {
        return p / "registry" / "versions" / key / (std::to_string(v) + ".json");
    }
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
    CHECK_MSG(r.code == kExitOk, "前置命令应成功: sp-type " + join_args(args) + " -> exit " +
                                     std::to_string(r.code) + " / " + r.err);
    return r;
}

// dry-run 成功时：退出码 0、输出含「（dry-run，未写盘）」、工作区指纹前后一致。
static RunResult expect_dry_run_no_change(fs::path const& root,
                                          std::vector<std::string> const& args) {
    std::string const before = workspace_fingerprint(root);
    RunResult         r      = run(root, args);
    std::string const after  = workspace_fingerprint(root);

    CHECK_MSG(r.code == kExitOk, "dry-run 应成功: sp-type " + join_args(args) + " -> exit " +
                                     std::to_string(r.code) + " / " + r.err);
    CHECK_MSG(contains(r.out, "（dry-run，未写盘）"),
              "dry-run 文本输出必须含标记: " + join_args(args) + " / out=" + r.out);
    CHECK_MSG(before == after, "dry-run 前后工作区指纹必须完全一致: " + join_args(args) +
                                   " / before=" + before + " after=" + after);
    return r;
}

static bool parse_json(std::string const& text, sp::JsonVal& out) {
    try {
        out = sp::JsonVal::parse(text);
        return true;
    } catch (std::exception const&) {
        return false;
    }
}

// 从命令输出里取 16 位十六进制提案 id（边界必须不是十六进制字符）。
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

// ============================== 用例 1：init ==============================

static void test_init_dry_run() {
    TempDir t;
    expect_dry_run_no_change(t.p, {"init", "--dry-run"});

    // 空目录：连 registry/ 都不能被创建
    std::error_code ec;
    CHECK_MSG(!fs::exists(t.p / "registry", ec), "init --dry-run 不应创建 registry/");
    CHECK_MSG(!fs::exists(t.generated_dir(), ec), "init --dry-run 不应创建 generated/");
}

// ============================== 用例 2：add ==============================

static void test_add_dry_run() {
    TempDir t;
    ok_run(t.p, {"init"});

    RunResult r = expect_dry_run_no_change(t.p, {"add", "player", "--class", "Player", "--dry-run"});
    {
        std::error_code ec;
        CHECK_MSG(!fs::exists(t.type_file("player"), ec), "add --dry-run 不应写登记文件");
        CHECK_MSG(!fs::exists(t.p / "registry" / "ids.json", ec), "add --dry-run 不应写 ids.json");
    }
    CHECK_MSG(contains(r.out, "1001"), "add --dry-run 应输出预测 typeId 1001");

    // 紧接着真实 add：typeId 必须与预测一致
    RunResult real = ok_run(t.p, {"add", "player", "--class", "Player"});
    CHECK_MSG(contains(real.out, "1001"), "真实 add 的 typeId 应与 dry-run 预测一致");

    RunResult sj = run(t.p, {"show", "player", "--json"});
    CHECK_MSG(sj.code == kExitOk, "show player --json 应成功");
    sp::JsonVal v;
    CHECK_MSG(parse_json(sj.out, v), "show --json 输出必须可解析");
    bool const typeIdOk = (v["typeId"].type == sp::JsonVal::Uint && v["typeId"].uVal == 1001) ||
                          (v["typeId"].type == sp::JsonVal::Int && v["typeId"].iVal == 1001);
    CHECK_MSG(typeIdOk, "落盘 typeId 应为 1001（与 dry-run 预测一致）");
}

// ============================== 用例 3：field 六个写命令 ==============================

static void test_field_dry_run() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    ok_run(t.p, {"field", "add", "player", "gold", "--type", "int"});

    expect_dry_run_no_change(t.p, {"field", "add", "player", "hp", "--type", "int", "--dry-run"});
    expect_dry_run_no_change(
        t.p, {"field", "rename", "player", "name", "--new", "title", "--dry-run"});
    expect_dry_run_no_change(
        t.p, {"field", "remove", "player", "gold", "--allow-drop", "--dry-run"});
    expect_dry_run_no_change(
        t.p, {"field", "set-type", "player", "gold", "--type", "std::uint64_t", "--dry-run"});
    expect_dry_run_no_change(
        t.p, {"field", "set-default", "player", "gold", "--default", "7", "--dry-run"});
    expect_dry_run_no_change(t.p, {"field", "move", "player", "gold", "--to", "0", "--dry-run"});

    // 登记文件仍保持两条字段
    TypeRecord const rec = load_type_file(t.type_file("player"));
    CHECK_MSG(rec.fields.size() == 2, "field --dry-run 后登记文件字段数应不变");
}

// ============================== 用例 4：rename / delete ==============================

static void test_rename_delete_dry_run() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});

    expect_dry_run_no_change(t.p, {"rename", "player", "--class", "PlayerV2", "--dry-run"});
    CHECK_MSG(load_type_file(t.type_file("player")).className == "Player",
              "rename --dry-run 后 className 应不变");

    expect_dry_run_no_change(t.p, {"delete", "player", "--reason", "old", "--dry-run"});
    CHECK_MSG(load_type_file(t.type_file("player")).status == TypeStatus::Active,
              "delete --dry-run 后状态应仍为 active");
}

// ============================== 用例 5：version publish ==============================

static void test_version_publish_dry_run() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    ok_run(t.p, {"version", "publish", "player", "--version", "1"});
    ok_run(t.p, {"field", "add", "player", "gold", "--type", "int"});

    expect_dry_run_no_change(t.p, {"version", "publish", "player", "--version", "2", "--dry-run"});

    std::error_code ec;
    CHECK_MSG(!fs::exists(t.version_file("player", 2), ec), "publish --dry-run 不应写新快照");
    CHECK_MSG(load_type_file(t.type_file("player")).currentVersion == 1,
              "publish --dry-run 后 currentVersion 应仍为 1");
}

// ============================== 用例 6：protect / ratify ==============================

static void test_protect_dry_run() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});

    // protect set：不写登记、不写签署
    expect_dry_run_no_change(t.p, {"protect", "set", "player", "ask", "--dry-run"});
    {
        std::error_code ec;
        CHECK_MSG(!fs::exists(t.p / "registry" / "policy-signatures.json", ec),
                  "protect set --dry-run 不应写签署文件");
    }

    // 真实设置 ask（后续 propose/approve 需要非 allow 策略）
    ok_run(t.p, {"protect", "set", "player", "ask"});

    // protect propose：不写 .proposals/
    RunResult pr =
        expect_dry_run_no_change(t.p, {"protect", "propose", "player", "--field", "name", "--op",
                                       "rename", "--new", "title", "--reason", "ren", "--dry-run"});
    {
        std::error_code ec;
        CHECK_MSG(!fs::exists(t.proposals_dir(), ec), "protect propose --dry-run 不应创建 .proposals/");
    }
    CHECK_MSG(contains(pr.out, "将生成提案"), "propose --dry-run 应报告将生成的提案");

    // 计算提案 id（与实现同一份规则）
    TypeRecord const rec  = load_type_file(t.type_file("player"));
    ChangePlan const plan = plan_change(rec, "rename", "name", "title");
    std::string const id  = change_fingerprint(plan);

    // 真实生成提案
    ok_run(t.p, {"protect", "propose", "player", "--field", "name", "--op", "rename", "--new",
                 "title", "--reason", "ren"});
    fs::path const proposalFile = t.proposals_dir() / (id + ".json");
    {
        std::error_code ec;
        CHECK_MSG(fs::exists(proposalFile, ec), "真实 propose 应生成提案文件");
    }

    // approve --dry-run：只校验，不标记（保持 pending）
    expect_dry_run_no_change(t.p, {"protect", "approve", id, "--by", "qa", "--dry-run"});
    CHECK_MSG(contains(read_all(proposalFile), "\"status\": \"pending\""),
              "approve --dry-run 不得把提案标记为 approved");

    // 真实批准，再用 dry-run 复查：非 pending 应 exit 1 且不改文件
    ok_run(t.p, {"protect", "approve", id, "--by", "qa"});
    {
        std::string const before = workspace_fingerprint(t.p);
        RunResult         r      = run(t.p, {"protect", "approve", id, "--by", "qa2", "--dry-run"});
        std::string const after  = workspace_fingerprint(t.p);
        CHECK_MSG(r.code == kExitError, "对已批准提案 approve --dry-run 应 exit 1（与真实执行一致）");
        CHECK_MSG(before == after, "失败的 approve --dry-run 也必须零写入");
    }

    // ratify --dry-run：不重写签署文件
    expect_dry_run_no_change(t.p, {"ratify", "--by", "qa", "--dry-run"});
}

// ============================== 用例 7：render ==============================

static void test_render_dry_run() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});

    RunResult r = expect_dry_run_no_change(t.p, {"render", "--dry-run"});
    CHECK_MSG(contains(r.out, "将生成"), "render --dry-run 应报告将生成的文件");
    {
        // init 会建空的 generated/；dry-run 不能往里写任何文件
        std::size_t     count = 0;
        std::error_code ec;
        if (fs::is_directory(t.generated_dir(), ec)) {
            for (fs::directory_iterator it(t.generated_dir(), ec), end; !ec && it != end;
                 it.increment(ec)) {
                if (it->is_regular_file()) ++count;
            }
        }
        CHECK_MSG(count == 0, "render --dry-run 不应写生成物");
    }

    // 已有生成物的场景：内容也不变
    ok_run(t.p, {"render"});
    std::string const before = workspace_fingerprint(t.p);
    RunResult         r2     = run(t.p, {"render", "--dry-run"});
    CHECK_MSG(r2.code == kExitOk, "已有生成物时 render --dry-run 应成功");
    CHECK_MSG(contains(r2.out, "（dry-run，未写盘）"), "render --dry-run 应输出标记");
    CHECK_MSG(before == workspace_fingerprint(t.p), "render --dry-run 不应改动 generated/");
}

// ============================== 用例 8：migrate 回归 ==============================

static void test_migrate_dry_run_regression() {
    TempDir t;
    ok_run(t.p, {"init"});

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
        "  \"fields\": []\n"
        "}\n";
    write_all(t.type_file("legacy"), v1);
    std::string const original = read_all(t.type_file("legacy"));

    expect_dry_run_no_change(t.p, {"migrate", "--dry-run"});
    CHECK_MSG(read_all(t.type_file("legacy")) == original, "migrate --dry-run 后 v1 文件应逐字节不变");
}

// ============================== 用例 9：allocator next / reserve ==============================

static void test_allocator_dry_run() {
    TempDir t;
    ok_run(t.p, {"init"});

    // next：预测 1001，不写 ids.json
    RunResult n1 = expect_dry_run_no_change(t.p, {"allocator", "next", "--dry-run"});
    CHECK_MSG(contains(n1.out, "1001"), "allocator next --dry-run 应预测 1001");
    {
        std::error_code ec;
        CHECK_MSG(!fs::exists(t.p / "registry" / "ids.json", ec),
                  "allocator next --dry-run 不应写 ids.json");
    }

    // 紧接着真实 next：与预测一致
    RunResult n2 = ok_run(t.p, {"allocator", "next"});
    CHECK_MSG(contains(n2.out, "1001"), "真实 allocator next 应与 dry-run 预测一致（1001）");

    // reserve：预测 1002..1004
    RunResult r1 = expect_dry_run_no_change(t.p, {"allocator", "reserve", "--count", "3", "--dry-run"});
    CHECK_MSG(contains(r1.out, "1002..1004"), "allocator reserve --count 3 --dry-run 应预测 1002..1004");

    // 紧接着真实 reserve：与预测一致
    RunResult r2 = ok_run(t.p, {"allocator", "reserve", "--count", "3"});
    CHECK_MSG(contains(r2.out, "1002..1004"), "真实 reserve 应与 dry-run 预测一致（1002..1004）");
}

// ============================== 用例 9b：service 分配器不支持 dry-run ==============================

static void test_service_allocator_dry_run_unsupported() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"config", "set", "allocator", "service"});

    std::string const before = workspace_fingerprint(t.p);
    RunResult         r      = run(t.p, {"allocator", "next", "--dry-run"});
    CHECK_MSG(r.code == kExitError, "service 分配器 dry-run 应 exit 1");
    CHECK_MSG(contains(r.err, "不支持 --dry-run"), "应明确报告 service 分配器不支持 --dry-run");
    CHECK_MSG(before == workspace_fingerprint(t.p), "失败的 service dry-run 也必须零写入");
}

// ============================== 用例 10：--dry-run --json ==============================

static void test_dry_run_json() {
    TempDir t;
    ok_run(t.p, {"init"});

    RunResult r = run(t.p, {"add", "player", "--class", "Player", "--dry-run", "--json"});
    CHECK_MSG(r.code == kExitOk, "add --dry-run --json 应 exit 0");
    sp::JsonVal v;
    CHECK_MSG(parse_json(r.out, v), "dry-run JSON 必须可解析");
    CHECK_MSG(v.type == sp::JsonVal::Object, "dry-run JSON 应为对象");
    CHECK_MSG(v["ok"].type == sp::JsonVal::Bool && v["ok"].bVal, "ok 应为 true");
    CHECK_MSG(v["dryRun"].type == sp::JsonVal::Bool && v["dryRun"].bVal, "dryRun 应为 true");
    CHECK_MSG(v["changed"].type == sp::JsonVal::Bool && !v["changed"].bVal,
              "dry-run 的 changed 应为 false");

    RunResult c = run(t.p, {"config", "set", "allocator", "local", "--dry-run", "--json"});
    CHECK_MSG(c.code == kExitOk, "config set --dry-run --json 应 exit 0");
    sp::JsonVal cv;
    CHECK_MSG(parse_json(c.out, cv), "config set dry-run JSON 必须可解析");
    CHECK_MSG(cv["dryRun"].type == sp::JsonVal::Bool && cv["dryRun"].bVal,
              "config set dryRun 应为 true");
}

// ============================== 用例 11：失败场景零写入 ==============================

static void test_failure_dry_run_zero_writes() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    ok_run(t.p, {"protect", "set", "player", "--field", "name", "deny"});

    std::string const before = workspace_fingerprint(t.p);
    RunResult r = run(t.p, {"field", "rename", "player", "name", "--new", "title", "--dry-run"});
    std::string const after = workspace_fingerprint(t.p);

    CHECK_MSG(r.code == kExitError, "deny 字段改名 --dry-run 应 exit 1（与真实执行一致）");
    CHECK_MSG(contains(r.err, "deny"), "错误信息应说明 deny 保护策略");
    CHECK_MSG(before == after, "失败的 dry-run 也必须零写入");
    CHECK_MSG(load_type_file(t.type_file("player")).fields.front().name == "name",
              "失败 dry-run 后字段名应不变");
}

// ============================== 用例 12：ask 令牌不被 dry-run 消费 ==============================

/*
    T-31 回归：带 --approve 的写命令在 dry-run 下只校验令牌，不得消费。
    证据链：
      1) dry-run 前后工作区指纹一致（提案仍是 approved、登记仍是 gold）；
      2) 同一个提案 id 不带 --dry-run 再执行一次仍成功（若已被消费，第二步会
         ApprovalMismatch 失败）——证明令牌没有在 dry-run 中被消费。
*/
static void test_approve_token_not_consumed_by_dry_run() {
    TempDir t;
    ok_run(t.p, {"init"});
    ok_run(t.p, {"add", "player", "--class", "Player"});
    ok_run(t.p, {"field", "add", "player", "gold", "--type", "sp::i64"});
    ok_run(t.p, {"protect", "set", "player", "--field", "gold", "ask"});

    RunResult pr = ok_run(t.p, {"protect", "propose", "player", "--field", "gold", "--op",
                                "rename", "--new", "silver", "--reason", "dry-run token"});
    std::string const id = extract_hex16(pr.out);
    CHECK_MSG(id.size() == 16, "propose 应输出 16 位提案 id，实际输出: " + pr.out);
    ok_run(t.p, {"protect", "approve", id, "--by", "alice"});

    // dry-run：校验令牌（含变更指纹匹配），但不写盘、不消费
    expect_dry_run_no_change(t.p, {"field", "rename", "player", "gold", "--new", "silver",
                                   "--approve", id, "--dry-run"});

    TypeRecord const afterDry = load_type_file(t.type_file("player"));
    CHECK_MSG(afterDry.fields.size() == 1 && afterDry.fields.front().name == "gold",
              "dry-run 后登记文件字段名应仍为 gold");
    fs::path const proposalFile = t.proposals_dir() / (id + ".json");
    CHECK_MSG(contains(read_all(proposalFile), "\"status\": \"approved\""),
              "dry-run 不得消费提案令牌（状态应仍为 approved）");

    // 同一 id 真实执行：必须成功，证明 dry-run 未消费
    RunResult real = ok_run(t.p, {"field", "rename", "player", "gold", "--new", "silver",
                                  "--approve", id});
    CHECK_MSG(contains(real.out, "silver"), "真实执行应报告改名为 silver，实际: " + real.out);

    TypeRecord const afterReal = load_type_file(t.type_file("player"));
    CHECK_MSG(afterReal.fields.size() == 1 && afterReal.fields.front().name == "silver",
              "真实执行后登记文件字段名应为 silver");
    CHECK_MSG(contains(read_all(proposalFile), "\"status\": \"consumed\""),
              "真实执行后提案应被标记 consumed");
}

int main() {
    std::cout << "== sp-type dry-run (T-31) ==\n";

    // SHA-256 自检（FIPS 180-4 已知向量），保证指纹工具本身正确
    CHECK_MSG(sha256_hex("") ==
                  "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
              "sha256(\"\") 向量应正确");
    CHECK_MSG(sha256_hex("abc") ==
                  "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
              "sha256(\"abc\") 向量应正确");

    test_init_dry_run();
    test_add_dry_run();
    test_field_dry_run();
    test_rename_delete_dry_run();
    test_version_publish_dry_run();
    test_protect_dry_run();
    test_render_dry_run();
    test_migrate_dry_run_regression();
    test_allocator_dry_run();
    test_service_allocator_dry_run_unsupported();
    test_dry_run_json();
    test_failure_dry_run_zero_writes();
    test_approve_token_not_consumed_by_dry_run();

    std::cout << "检查项 " << g_checks << " 个，失败 " << g_failed << " 个\n";
    if (g_failed != 0) {
        std::cerr << "FAILED\n";
        return 1;
    }
    std::cout << "OK\n";
    return 0;
}
