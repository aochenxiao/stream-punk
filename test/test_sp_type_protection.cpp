// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-20 测试：保护策略模型 + 存储（protect set / protect show）
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（沿用
// test_sp_type_field_version.cpp 的做法），通过临时目录直接调用 run_cli()，
// main() 由 SP_TYPE_CLI_NO_MAIN 关掉（见 tools/sp-type/CMakeLists.txt 末尾）。
//
// 覆盖任务书 §4 的 1–8 项；第 9 项（既有 ctest 全绿）由构建服务的 run_tests 汇总证明。
// 注意：T-20 只做模型与存储，**不做拦截**，因此本测试不校验任何「拒绝改名/删除」行为。

#include "sp_type/cli.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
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
        p = sp_test::temp_root() / ("sp-type-t20-" + std::to_string(std::random_device{}()) +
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

// 手工构造一份 schemaVersion 1 的登记文件（T-11 之前的格式：无 objectId / deletedFields）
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
             "\", \"defaultValue\": \"0\", \"opaqueCpp\": false }";
        s += (i + 1 == fields.size()) ? "\n" : ",\n";
    }
    s += "  ]\n";
    s += "}\n";
    return s;
}

// ============================== 1. 默认 allow 不序列化 ==============================

static void test_default_allow_not_serialized() {
    TempDir t;
    setup_player(t);

    // 新建后的登记文件完全不含 protection 键（类型级与字段级都不写）
    std::string const text = read_all(t.type_file("player"));
    CHECK_MSG(!contains(text, "protection"), "默认 allow 不得在登记文件中出现 protection 键");

    // 读取 → 再序列化（落盘与 --json 共用的唯一实现）仍不含该键
    TypeRecord rec = load_type_file(t.type_file("player"));
    sp::JsonVal j   = type_record_to_json(rec);
    CHECK_MSG(j.objVal.count("protection") == 0, "类型级默认 allow 不应序列化 protection");
    CHECK(j["fields"].arrVal.size() == 2);
    for (auto const& f : j["fields"].arrVal) {
        CHECK_MSG(f.objVal.count("protection") == 0, "字段级默认 allow 不应序列化 protection");
    }
}

// ============================== 2. 类型级 set deny/ask ==============================

static void test_type_level_set_and_read_back() {
    TempDir t;
    setup_player(t);

    RunResult r = ok_run(t.p, {"protect", "set", "player", "deny"});
    CHECK_MSG(contains(r.out, "deny"), "set deny 的输出应包含新策略");

    std::string text = read_all(t.type_file("player"));
    CHECK_MSG(contains(text, "\"protection\": \"deny\""), "登记文件应落盘类型级 deny 字符串");
    sp::JsonVal j;
    CHECK(parse_json(text, j));
    CHECK(j["protection"].strVal == "deny");
    for (auto const& f : j["fields"].arrVal) {
        CHECK_MSG(f.objVal.count("protection") == 0, "类型级设置不得影响字段级");
    }

    ok_run(t.p, {"protect", "set", "player", "ask"});
    text = read_all(t.type_file("player"));
    CHECK(contains(text, "\"protection\": \"ask\""));
    CHECK(!contains(text, "\"protection\": \"deny\""));

    // 读回后重新序列化保持一致
    TypeRecord rec = load_type_file(t.type_file("player"));
    sp::JsonVal json = type_record_to_json(rec);
    CHECK(json["protection"].strVal == "ask");

    // 设回 allow → 键消失（默认不写盘）
    ok_run(t.p, {"protect", "set", "player", "allow"});
    text = read_all(t.type_file("player"));
    CHECK_MSG(!contains(text, "protection"), "设回 allow 后应删除 protection 键");
}

// ============================== 3. 字段级 set 独立 ==============================

static void test_field_level_is_independent() {
    TempDir t;
    setup_player(t);

    ok_run(t.p, {"protect", "set", "player", "--field", "level", "ask"});

    sp::JsonVal j;
    CHECK(parse_json(read_all(t.type_file("player")), j));
    CHECK_MSG(j.objVal.count("protection") == 0, "字段级设置不得写入类型级 protection");
    CHECK(j["fields"].arrVal.size() == 2);
    CHECK(j["fields"][std::size_t(0)]["name"].strVal == "name");
    CHECK(j["fields"][std::size_t(0)].objVal.count("protection") == 0);
    CHECK(j["fields"][std::size_t(1)]["name"].strVal == "level");
    CHECK(j["fields"][std::size_t(1)]["protection"].strVal == "ask");

    // 再设置另一个字段，互不影响
    ok_run(t.p, {"protect", "set", "player", "--field", "name", "deny"});
    CHECK(parse_json(read_all(t.type_file("player")), j));
    CHECK(j["fields"][std::size_t(0)]["protection"].strVal == "deny");
    CHECK(j["fields"][std::size_t(1)]["protection"].strVal == "ask");
    CHECK(j.objVal.count("protection") == 0);
}

// ============================== 4. 非法值 / 目标不存在 ==============================

static void test_invalid_and_missing_targets() {
    TempDir t;
    setup_player(t);
    std::string const before = read_all(t.type_file("player"));

    // 非法策略值 → 退出码 2（用法错误）
    RunResult r = run(t.p, {"protect", "set", "player", "ban"});
    CHECK_MSG(r.code == kExitUsage, "非法策略值应返回退出码 2，实际 " + std::to_string(r.code));
    CHECK(contains(r.out + r.err, "allow") || contains(r.out + r.err, "protection"));

    // 字段不存在 → 退出码 1（运行期错误）
    r = run(t.p, {"protect", "set", "player", "--field", "nope", "deny"});
    CHECK_MSG(r.code == kExitError, "字段不存在应返回退出码 1，实际 " + std::to_string(r.code));

    // 类型不存在 → 退出码 1
    r = run(t.p, {"protect", "set", "nobody", "deny"});
    CHECK_MSG(r.code == kExitError, "类型不存在应返回退出码 1，实际 " + std::to_string(r.code));

    // 缺参数 → 退出码 2
    CHECK(run(t.p, {"protect", "set", "player"}).code == kExitUsage);
    CHECK(run(t.p, {"protect", "set"}).code == kExitUsage);
    CHECK(run(t.p, {"protect", "set", "player", "--field", "name"}).code == kExitUsage);

    // 失败路径不得改动登记文件
    CHECK_MSG(read_all(t.type_file("player")) == before, "失败的 protect set 不得写盘");
    CHECK(!contains(read_all(t.type_file("player")), "protection"));
}

// ============================== 5. protect show ==============================

static void test_protect_show() {
    TempDir t;
    setup_player(t);

    // 默认全 allow
    RunResult r = ok_run(t.p, {"protect", "show", "player"});
    CHECK(contains(r.out, "player"));
    CHECK_MSG(contains(r.out, "allow"), "protect show 应展示类型级 allow");
    CHECK(contains(r.out, "name"));
    CHECK(contains(r.out, "level"));

    // 类型级 + 字段级各自展示
    ok_run(t.p, {"protect", "set", "player", "deny"});
    ok_run(t.p, {"protect", "set", "player", "--field", "level", "ask"});
    r = ok_run(t.p, {"protect", "show", "player"});
    CHECK(contains(r.out, "deny"));
    CHECK(contains(r.out, "ask"));
    CHECK(contains(r.out, "level"));

    // 类型不存在 → 1；缺 key → 2
    CHECK(run(t.p, {"protect", "show", "nobody"}).code == kExitError);
    CHECK(run(t.p, {"protect", "show"}).code == kExitUsage);
}

// ============================== 6. v1 迁移后仍无键，随后可设置 ==============================

static void test_v1_migration_then_set() {
    TempDir t;
    ok_run(t.p, {"init"});
    write_all(t.type_file("player"),
              v1_record("player", 1001, "Player", {{"name", "std::string"}, {"level", "i32"}}));

    ok_run(t.p, {"migrate"});
    std::string const migrated = read_all(t.type_file("player"));
    CHECK(contains(migrated, "\"schemaVersion\": 2"));
    CHECK_MSG(!contains(migrated, "protection"), "v1 → v2 迁移不得凭空写入 protection 键");

    // 迁移后的记录可以正常设置策略
    ok_run(t.p, {"protect", "set", "player", "deny"});
    std::string const after = read_all(t.type_file("player"));
    CHECK(contains(after, "\"schemaVersion\": 2"));
    CHECK(contains(after, "\"protection\": \"deny\""));

    TypeRecord rec = load_type_file(t.type_file("player"));
    CHECK(!rec.fields.empty());
}

// ============================== 7. protection 不进生成物 ==============================

static void test_render_bytes_unchanged() {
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

    CHECK_MSG(before.size() == after.size(), "设置策略前后生成物文件集合不得变化");
    for (auto const& [name, content] : before) {
        auto it = after.find(name);
        CHECK_MSG(it != after.end(), "生成物缺失: " + name);
        if (it != after.end()) {
            CHECK_MSG(it->second == content, "生成物必须逐字节一致: " + name);
        }
    }
    for (auto const& [name, content] : after) {
        CHECK_MSG(!contains(content, "protection"), "protection 不得进入生成物: " + name);
    }
}

// ============================== 8. 身份与字段顺序不变 ==============================

static void test_identity_and_order_unchanged() {
    TempDir t;
    setup_player(t);

    TypeRecord const before = load_type_file(t.type_file("player"));
    ok_run(t.p, {"protect", "set", "player", "deny"});
    ok_run(t.p, {"protect", "set", "player", "--field", "level", "ask"});
    TypeRecord const after = load_type_file(t.type_file("player"));

    CHECK_MSG(after.key == before.key, "key 不得变化");
    CHECK_MSG(after.typeId == before.typeId, "typeId 不得变化");
    CHECK_MSG(after.className == before.className, "className 不得变化");
    CHECK_MSG(after.objectId == before.objectId, "类型级 objectId 不得变化");
    CHECK_MSG(after.currentVersion == before.currentVersion, "currentVersion 不得变化");
    CHECK_MSG(after.fields.size() == before.fields.size(), "字段数量不得变化");
    for (std::size_t i = 0; i < std::min(before.fields.size(), after.fields.size()); ++i) {
        CHECK_MSG(after.fields[i].name == before.fields[i].name, "字段顺序不得变化");
        CHECK_MSG(after.fields[i].objectId == before.fields[i].objectId, "字段 objectId 不得变化");
        CHECK_MSG(after.fields[i].type == before.fields[i].type, "字段 type 不得变化");
    }
}

// ============================== 9. 默认输出语义不变 ==============================

static void test_default_outputs_unchanged() {
    TempDir t;
    setup_player(t);

    // list --json / show --json 对默认 allow 记录不得出现 protection（不改变既有契约）
    RunResult lj = ok_run(t.p, {"list", "--json"});
    CHECK_MSG(!contains(lj.out, "protection"), "list --json 默认输出不得新增 protection 键");
    RunResult sj = ok_run(t.p, {"show", "player", "--json"});
    CHECK_MSG(!contains(sj.out, "protection"), "show --json 默认输出不得新增 protection 键");

    // 纯文本 show 的既有字段仍在（只做 contains 断言，不锁定新增展示）
    RunResult st = ok_run(t.p, {"show", "player"});
    CHECK(contains(st.out, "typeId:     1001"));
    CHECK(contains(st.out, "className:  Player"));
}

// ============================== main ==============================

int main() {
    std::cout << "sp-type T-20 protection tests\n";

    struct {
        char const* name;
        void (*fn)();
    } const cases[] = {
        {"默认allow不序列化", test_default_allow_not_serialized},
        {"类型级set", test_type_level_set_and_read_back},
        {"字段级独立", test_field_level_is_independent},
        {"非法值与目标不存在", test_invalid_and_missing_targets},
        {"protect show", test_protect_show},
        {"v1迁移后设置", test_v1_migration_then_set},
        {"生成物不含protection", test_render_bytes_unchanged},
        {"身份与顺序不变", test_identity_and_order_unchanged},
        {"默认输出语义不变", test_default_outputs_unchanged},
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
