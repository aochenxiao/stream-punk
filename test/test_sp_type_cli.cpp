// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T3 CLI 测试：命令分发、参数解析、类型生命周期、check 的过期/冲突检测
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（同 T1/T2/T5 做法）。
// 端到端用例走临时目录 + 直接调用 run_cli()，不 fork 进程；
// main() 由 SP_TYPE_CLI_NO_MAIN 关掉（见 tools/sp-type/CMakeLists.txt 末尾）。

#include "sp_type/cli.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"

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

// JSON 往返后整数可能落在 Uint 或 Int（sp::JsonVal::parse 对无小数点数字给 Int），
// 比较数值本身而不比较 type 标签。
static bool json_is_u64(sp::JsonVal const& v, unsigned long long expect) {
    if (v.type == sp::JsonVal::Uint) return v.uVal == expect;
    if (v.type == sp::JsonVal::Int) return v.iVal >= 0 && static_cast<unsigned long long>(v.iVal) == expect;
    return false;
}

// ============================== 临时目录 ==============================

struct TempDir {
    fs::path p;
    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-t3-" + std::to_string(std::random_device{}()) +
                                         "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
    fs::path types_dir() const { return p / "registry" / "types"; }
    fs::path generated_dir() const { return p / "generated"; }
    fs::path config_file() const { return p / "registry" / "config.json"; }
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

static TypeRecord load_rec(fs::path const& typesDir, std::string const& key) {
    return load_type_file(typesDir / (key + ".json"));
}

// ============================== 测试用例 ==============================

// 1. --help / 每个子命令 --help 都必须正常返回且不崩
static void test_help() {
    TempDir t;

    RunResult r = run(t.p, {"--help"});
    CHECK(r.code == kExitOk);
    CHECK(contains(r.out, "用法"));
    CHECK(contains(r.out, "退出码"));

    char const* subs[] = {"init",  "check",    "render",  "config",    "allocator",
                          "add",   "list",     "show",    "rename",    "delete",
                          "field", "version"};
    for (char const* s : subs) {
        RunResult h = run(t.p, {s, "--help"});
        CHECK_MSG(h.code == kExitOk, std::string("子命令 --help 应成功: ") + s);
        CHECK_MSG(!h.out.empty(), std::string("子命令 --help 应有输出: ") + s);
    }

    // 分组子命令的 --help
    RunResult g = run(t.p, {"config", "set", "--help"});
    CHECK(g.code == kExitOk);
    CHECK(contains(g.out, "config set"));

    // 无参数：打印帮助并按参数错误返回
    RunResult empty = run(t.p, {});
    CHECK(empty.code == kExitUsage);
    CHECK(contains(empty.out, "用法"));
}

// 2. --version
static void test_version() {
    TempDir t;
    RunResult r = run(t.p, {"--version"});
    CHECK(r.code == kExitOk);
    CHECK(contains(r.out, kCliVersion));
}

// 3. 未知命令 / 参数错误
static void test_usage_errors() {
    TempDir t;

    RunResult r = run(t.p, {"frobnicate"});
    CHECK(r.code == kExitUsage);
    CHECK(contains(r.err, "未知命令"));

    struct Case {
        std::vector<std::string> args;
        char const*              why;
    };
    std::vector<Case> cases = {
        {{"add"}, "缺 key"},
        {{"add", "player"}, "缺 --class"},
        {{"add", "player", "--class"}, "缺 --class 取值"},
        {{"add", "player", "--class", "P", "--bogus"}, "未知选项"},
        {{"show"}, "缺 key"},
        {{"rename", "player"}, "缺 --class"},
        {{"delete", "player"}, "缺 --reason"},
        {{"list", "--status", "bogus"}, "非法 status"},
        {{"allocator", "reserve"}, "缺 --count"},
        {{"allocator", "reserve", "--count", "0"}, "count 必须为正"},
        {{"allocator", "reserve", "--count", "abc"}, "count 非数字"},
        {{"config", "set", "bogus", "x"}, "未知配置键"},
        {{"config", "set", "allocator", "bogus"}, "非法分配器取值"},
        {{"config"}, "缺子命令"},
        {{"allocator"}, "缺子命令"},
        {{"config", "bogus"}, "未知子命令"},
    };
    for (auto const& c : cases) {
        RunResult cr = run(t.p, c.args);
        CHECK_MSG(cr.code == kExitUsage, c.why);
        CHECK_MSG(!cr.err.empty(), c.why);
    }
}

// 4. init 建目录 / 建配置，重复执行不覆盖
static void test_init() {
    TempDir t;

    RunResult r = run(t.p, {"init"});
    CHECK(r.code == kExitOk);
    CHECK(fs::is_directory(t.types_dir()));
    CHECK(fs::is_directory(t.generated_dir()));
    CHECK(fs::exists(t.config_file()));
    CHECK(contains(r.out, "初始化完成"));

    std::string cfg = read_all(t.config_file());
    CHECK(contains(cfg, "\"allocator\""));
    CHECK(contains(cfg, "local"));

    RunResult again = run(t.p, {"init"});
    CHECK(again.code == kExitOk);
    CHECK(contains(again.out, "保持不变"));
}

// 5. add 自动分配 ID；show/list --json 可解析
static void test_add_and_json() {
    TempDir t;
    run(t.p, {"init"});

    RunResult a1 = run(t.p, {"add", "player", "--class", "Player"});
    CHECK(a1.code == kExitOk);
    CHECK(contains(a1.out, "1001"));

    RunResult a2 = run(t.p, {"add", "enemy", "--class", "Enemy", "--file", "src/Enemy.hpp"});
    CHECK(a2.code == kExitOk);
    CHECK(contains(a2.out, "1002"));

    TypeRecord p = load_rec(t.types_dir(), "player");
    CHECK(p.key == "player");
    CHECK(p.typeId == 1001);
    CHECK(p.className == "Player");
    CHECK(p.status == TypeStatus::Active);

    TypeRecord e = load_rec(t.types_dir(), "enemy");
    CHECK(e.sourceFile == "src/Enemy.hpp");

    // 重复 key 不能静默覆盖
    RunResult dup = run(t.p, {"add", "player", "--class", "Other"});
    CHECK(dup.code == kExitError);
    CHECK(contains(dup.err, "已存在"));
    CHECK(load_rec(t.types_dir(), "player").className == "Player");

    // key 字符集由 T1 校验兜住
    RunResult bad = run(t.p, {"add", "BadKey!", "--class", "X"});
    CHECK(bad.code == kExitError);

    // --json 必须是可解析的 JSON
    RunResult lj = run(t.p, {"list", "--json"});
    CHECK(lj.code == kExitOk);
    bool parsed = true;
    sp::JsonVal arr;
    try {
        arr = sp::JsonVal::parse(lj.out);
    } catch (std::exception const&) {
        parsed = false;
    }
    CHECK(parsed);
    CHECK(arr.type == sp::JsonVal::Array);
    CHECK(arr.arrVal.size() == 2);

    RunResult sj = run(t.p, {"show", "player", "--json"});
    CHECK(sj.code == kExitOk);
    sp::JsonVal one;
    bool ok2 = true;
    try {
        one = sp::JsonVal::parse(sj.out);
    } catch (std::exception const&) {
        ok2 = false;
    }
    CHECK(ok2);
    CHECK(one["key"].strVal == "player");
    CHECK(json_is_u64(one["typeId"], 1001));

    // 文本输出
    RunResult lt = run(t.p, {"list"});
    CHECK(lt.code == kExitOk);
    CHECK(contains(lt.out, "player"));
    CHECK(contains(lt.out, "active"));
    CHECK(contains(lt.out, "共 2 个类型"));

    RunResult st = run(t.p, {"show", "player"});
    CHECK(st.code == kExitOk);
    CHECK(contains(st.out, "typeId:     1001"));

    RunResult miss = run(t.p, {"show", "nope"});
    CHECK(miss.code == kExitError);
    CHECK(contains(miss.err, "未找到类型"));
}

// 6. rename：key/typeId 不变，旧类名进 aliases
static void test_rename() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});

    RunResult r = run(t.p, {"rename", "player", "--class", "Hero"});
    CHECK(r.code == kExitOk);
    CHECK(contains(r.out, "Player -> Hero"));

    TypeRecord rec = load_rec(t.types_dir(), "player");
    CHECK(rec.key == "player");
    CHECK(rec.typeId == 1001);
    CHECK(rec.className == "Hero");
    CHECK(rec.aliases.size() == 1);
    CHECK(rec.aliases.size() == 1 && rec.aliases[0] == "Player");

    // 再改一次：两个旧名都留在 aliases
    RunResult r2 = run(t.p, {"rename", "player", "--class", "Champion"});
    CHECK(r2.code == kExitOk);
    TypeRecord rec2 = load_rec(t.types_dir(), "player");
    CHECK(rec2.className == "Champion");
    CHECK(rec2.aliases.size() == 2);
    CHECK(rec2.typeId == 1001);

    // 类名不变：成功但不写入
    RunResult same = run(t.p, {"rename", "player", "--class", "Champion"});
    CHECK(same.code == kExitOk);
    CHECK(contains(same.out, "未变化"));

    // 不存在的 key
    RunResult miss = run(t.p, {"rename", "nope", "--class", "X"});
    CHECK(miss.code == kExitError);
}

// 7. delete：写墓碑、保留文件、ID 不复用
static void test_delete_tombstone() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});
    run(t.p, {"add", "enemy", "--class", "Enemy"});

    RunResult d = run(t.p, {"delete", "enemy", "--reason", "removed from product"});
    CHECK(d.code == kExitOk);
    CHECK(contains(d.out, "墓碑"));
    CHECK(contains(d.out, "removed from product"));

    // 文件保留，状态为墓碑
    CHECK(fs::exists(t.types_dir() / "enemy.json"));
    TypeRecord enemy = load_rec(t.types_dir(), "enemy");
    CHECK(enemy.status == TypeStatus::Deleted);
    CHECK(enemy.typeId == 1002);

    // T11：--reason 必须落盘（deletedReason）。只回显不保存 = 接受用户输入却丢掉审计线索
    CHECK_MSG(enemy.deletedReason == "removed from product", "--reason 应落盘到 deletedReason");
    CHECK_MSG(read_all(t.types_dir() / "enemy.json").find("\"deletedReason\"") != std::string::npos,
              "墓碑登记文件应含 deletedReason 键");
    // 没删除过的类型不得凭空多出该字段（旧文件字节保持不变）
    CHECK_MSG(load_rec(t.types_dir(), "player").deletedReason.empty(),
              "活动类型不应带 deletedReason");
    CHECK_MSG(read_all(t.types_dir() / "player.json").find("deletedReason") == std::string::npos,
              "活动类型登记文件不应含 deletedReason 键");

    // show / list --json 都能读回墓碑原因
    RunResult sr = run(t.p, {"show", "enemy", "--json"});
    CHECK(sr.code == kExitOk);
    sp::JsonVal shown;
    bool shownOk = true;
    try {
        shown = sp::JsonVal::parse(sr.out);
    } catch (std::exception const&) {
        shownOk = false;
    }
    CHECK(shownOk);
    CHECK_MSG(shown["deletedReason"].strVal == "removed from product",
              "show --json 应读出 deletedReason");

    RunResult st = run(t.p, {"show", "enemy"});
    CHECK(contains(st.out, "reason:"));
    CHECK(contains(st.out, "removed from product"));

    RunResult lj = run(t.p, {"list", "--status", "deleted", "--json"});
    CHECK(contains(lj.out, "deletedReason"));
    CHECK(contains(lj.out, "removed from product"));

    // list 默认只列 active
    RunResult la = run(t.p, {"list"});
    CHECK(contains(la.out, "player"));
    CHECK(!contains(la.out, "enemy"));

    // --status deleted / all
    RunResult ld = run(t.p, {"list", "--status", "deleted"});
    CHECK(contains(ld.out, "enemy"));
    CHECK(!contains(ld.out, "player"));
    RunResult lall = run(t.p, {"list", "--status", "all"});
    CHECK(contains(lall.out, "共 2 个类型"));

    // 重复删除：幂等，不报错；已有的审计原因不被第二次的 --reason 覆盖
    RunResult d2 = run(t.p, {"delete", "enemy", "--reason", "again"});
    CHECK(d2.code == kExitOk);
    CHECK(contains(d2.out, "已是墓碑"));
    CHECK_MSG(load_rec(t.types_dir(), "enemy").deletedReason == "removed from product",
              "重复 delete 不得改写已有墓碑原因");

    // 新类型不能复用墓碑的 typeId（分配器从磁盘最大值 +1）
    RunResult a3 = run(t.p, {"add", "boss", "--class", "Boss"});
    CHECK(a3.code == kExitOk);
    CHECK(contains(a3.out, "1003"));

    // T1 校验兜底：手工把墓碑的 ID 写给另一个类型必须被拒绝
    Registry reg(t.types_dir());
    TypeRecord zombie;
    zombie.key      = "zombie";
    zombie.typeId   = 1002;
    zombie.className = "Zombie";
    bool threw = false;
    try {
        reg.save(zombie);
    } catch (std::exception const&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(!fs::exists(t.types_dir() / "zombie.json"));

    // 墓碑不可复活
    TypeRecord revived = load_rec(t.types_dir(), "enemy");
    revived.status = TypeStatus::Active;
    bool threw2 = false;
    try {
        reg.save(revived);
    } catch (std::exception const&) {
        threw2 = true;
    }
    CHECK(threw2);
}

// 7b. check 覆盖契约 C7 的 .typeid.inc / .typedesc.inc（T11）
//     删类型后的残留由 test_render_cleans_stale 覆盖；这里锁「内容被改坏 / 文件缺失」也要报。
static void test_check_covers_new_fragments() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});
    run(t.p, {"render"});

    CHECK(run(t.p, {"check"}).code == kExitOk);
    CHECK(fs::exists(t.generated_dir() / "player.typeid.inc"));
    CHECK(fs::exists(t.generated_dir() / "player.typedesc.inc"));

    // 手改 .typedesc.inc：check 必须报过期
    {
        std::ofstream f(t.generated_dir() / "player.typedesc.inc",
                        std::ios::binary | std::ios::app);
        f << "// tampered\n";
    }
    RunResult c1 = run(t.p, {"check"});
    CHECK(c1.code == kExitCheckFailed);
    CHECK_MSG(contains(c1.out, "player.typedesc.inc"), "被改坏的 .typedesc.inc 应被报过期");
    CHECK(contains(c1.out, "内容与登记表不一致"));

    // 删掉 .typeid.inc：check 必须报缺失
    run(t.p, {"render"});
    fs::remove(t.generated_dir() / "player.typeid.inc");
    RunResult c2 = run(t.p, {"check"});
    CHECK(c2.code == kExitCheckFailed);
    CHECK_MSG(contains(c2.out, "player.typeid.inc"), "缺失的 .typeid.inc 应被报出来");
    CHECK(contains(c2.out, "缺失"));

    // render 后恢复通过
    run(t.p, {"render"});
    CHECK(run(t.p, {"check"}).code == kExitOk);
}

// 8. check：能发现「生成物过期」，render 后恢复通过
static void test_check_stale_generated() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});

    // 未 render：生成物缺失
    RunResult c1 = run(t.p, {"check"});
    CHECK(c1.code == kExitCheckFailed);
    CHECK(contains(c1.out, "过期"));
    CHECK(contains(c1.out, "registry.gen.hpp"));

    RunResult r = run(t.p, {"render"});
    CHECK(r.code == kExitOk);
    CHECK(contains(r.out, "已生成"));
    CHECK(fs::exists(t.generated_dir() / "registry.gen.hpp"));
    CHECK(fs::exists(t.generated_dir() / "player.fields.inc"));

    RunResult c2 = run(t.p, {"check"});
    CHECK(c2.code == kExitOk);
    CHECK(contains(c2.out, "检查通过"));

    // 登记表变了但不 render：内容过期
    run(t.p, {"rename", "player", "--class", "Hero"});
    RunResult c3 = run(t.p, {"check"});
    CHECK(c3.code == kExitCheckFailed);
    CHECK(contains(c3.out, "内容与登记表不一致"));

    // 生成物被外部改坏也算过期
    run(t.p, {"render"});
    {
        std::ofstream f(t.generated_dir() / "registry.gen.hpp", std::ios::binary | std::ios::trunc);
        f << "// tampered\n";
    }
    RunResult c4 = run(t.p, {"check"});
    CHECK(c4.code == kExitCheckFailed);

    // 缺文件
    run(t.p, {"render"});
    fs::remove(t.generated_dir() / "registry.gen.hpp");
    RunResult c5 = run(t.p, {"check"});
    CHECK(c5.code == kExitCheckFailed);
    CHECK(contains(c5.out, "缺失"));
}

// 9. check：能发现重复 typeId
static void test_check_duplicate_id() {
    TempDir t;
    run(t.p, {"init"});

    // 绕过 Registry::save 的唯一性检查，直接写两个同 ID 的文件模拟手工冲突
    TypeRecord a;
    a.key = "alpha";
    a.typeId = 1001;
    a.className = "Alpha";
    save_type_file(t.types_dir() / "alpha.json", a);

    TypeRecord b;
    b.key = "beta";
    b.typeId = 1001;
    b.className = "Beta";
    save_type_file(t.types_dir() / "beta.json", b);

    RunResult c = run(t.p, {"check"});
    CHECK(c.code == kExitCheckFailed);
    CHECK(contains(c.out, "typeId 全局重复"));
    CHECK(contains(c.out, "永不复用"));
}

// 10. render 清理已无对应类型的旧生成物；delete 后 check 仍能通过
static void test_render_cleans_stale() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});
    run(t.p, {"add", "enemy", "--class", "Enemy"});
    run(t.p, {"render"});
    CHECK(fs::exists(t.generated_dir() / "enemy.fields.inc"));

    run(t.p, {"delete", "enemy", "--reason", "legacy"});

    // 删除后、render 前：残留文件应被 check 判为过期
    RunResult c1 = run(t.p, {"check"});
    CHECK(c1.code == kExitCheckFailed);
    CHECK(contains(c1.out, "已无对应类型"));
    // T11：契约 C7 之后生成器还产出 .typeid.inc / .typedesc.inc，
    // 它们同样属于残留生成物，不能被漏报（否则 render 也不会清理它们）
    CHECK_MSG(contains(c1.out, "enemy.typeid.inc"), "残留的 .typeid.inc 应被报为过期");
    CHECK_MSG(contains(c1.out, "enemy.typedesc.inc"), "残留的 .typedesc.inc 应被报为过期");

    RunResult r = run(t.p, {"render"});
    CHECK(r.code == kExitOk);
    CHECK(contains(r.out, "已清理"));
    CHECK(!fs::exists(t.generated_dir() / "enemy.fields.inc"));
    CHECK(!fs::exists(t.generated_dir() / "enemy.typeid.inc"));
    CHECK(!fs::exists(t.generated_dir() / "enemy.typedesc.inc"));
    CHECK(fs::exists(t.generated_dir() / "player.fields.inc"));
    CHECK(fs::exists(t.generated_dir() / "player.typeid.inc"));
    CHECK(fs::exists(t.generated_dir() / "player.typedesc.inc"));

    RunResult c2 = run(t.p, {"check"});
    CHECK(c2.code == kExitOk);

    // 生成目录里的非生成物不能被 render 误删
    {
        std::ofstream f(t.generated_dir() / "handwritten.txt", std::ios::binary | std::ios::trunc);
        f << "keep me\n";
    }
    run(t.p, {"render"});
    CHECK(fs::exists(t.generated_dir() / "handwritten.txt"));
}

// 11. 分配器命令与服务分配器的明确失败
static void test_allocator() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});

    RunResult st = run(t.p, {"allocator", "status"});
    CHECK(st.code == kExitOk);
    CHECK(contains(st.out, "local"));
    CHECK(contains(st.out, "可用"));

    RunResult nx = run(t.p, {"allocator", "next"});
    CHECK(nx.code == kExitOk);
    CHECK(contains(nx.out, "1002"));

    // T11 语义变更（计划 §9.3）：next 会把高水位落盘，该号已消耗，
    // 所以 reserve 必须从 1003 起。旧断言「1002..1004」依赖进程内高水位，
    // 那正是 §9.3 要求消除的「调用后不留下 ID」缺口，故按契约收紧而非放宽。
    RunResult rs = run(t.p, {"allocator", "reserve", "--count", "3"});
    CHECK(rs.code == kExitOk);
    CHECK_MSG(contains(rs.out, "1003..1005"), "next 已消耗 1002，reserve 应从 1003 起");

    // 落盘的号跨进程也不再发放：下一次 next 紧接预约号段
    RunResult nx2 = run(t.p, {"allocator", "next"});
    CHECK(nx2.code == kExitOk);
    CHECK_MSG(contains(nx2.out, "1006"), "预约 1003..1005 后 next 应得 1006");

    // 切到 service：配置能成功，但真正分配必须明确报错，不能静默退回本地
    RunResult url = run(t.p, {"config", "set", "service.url", "http://127.0.0.1:7788"});
    CHECK(url.code == kExitOk);
    RunResult show = run(t.p, {"config", "show"});
    CHECK(contains(show.out, "http://127.0.0.1:7788"));

    RunResult set = run(t.p, {"config", "set", "allocator", "service"});
    CHECK(set.code == kExitOk);
    CHECK(contains(set.out, "service"));

    RunResult nxs = run(t.p, {"allocator", "next"});
    CHECK(nxs.code == kExitError);
    CHECK(contains(nxs.err, "未提供 HTTP 传输实现"));

    RunResult adds = run(t.p, {"add", "boss", "--class", "Boss"});
    CHECK(adds.code == kExitError);
    CHECK(contains(adds.err, "未提供 HTTP 传输实现"));
    CHECK(!fs::exists(t.types_dir() / "boss.json"));

    RunResult sts = run(t.p, {"allocator", "status"});
    CHECK(contains(sts.out, "不可用"));

    run(t.p, {"config", "set", "allocator", "local"});
    RunResult back = run(t.p, {"allocator", "next"});
    CHECK(back.code == kExitOk);
    CHECK_MSG(contains(back.out, "1007"), "中间失败的服务分配不该消耗号，next 应得 1007");
}

// 11b. service 分配器缺地址时也要给明确提示（不复用上一段的临时目录）
static void test_allocator_service_without_url() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"config", "set", "allocator", "service"});

    RunResult r = run(t.p, {"allocator", "next"});
    CHECK(r.code == kExitError);
    CHECK(contains(r.err, "service.url"));
}

// 12. field / version 由 T4 实现：不再返回「未实现」，命令分发必须落到真实子命令
static void test_field_version_implemented() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});

    RunResult r = run(t.p, {"field", "list", "player"});
    CHECK(r.code == kExitOk);

    r = run(t.p, {"field", "add", "player", "title", "--type", "std::string"});
    CHECK(r.code == kExitOk);

    r = run(t.p, {"version", "list", "player"});
    CHECK(r.code == kExitOk);

    // 未知子命令仍然是用法错误，不能被静默接受
    CHECK(run(t.p, {"field", "bogus"}).code == kExitUsage);
    CHECK(run(t.p, {"version", "bogus"}).code == kExitUsage);
}

// 13. config show / set 的基本行为
static void test_config() {
    TempDir t;
    run(t.p, {"init"});

    RunResult s = run(t.p, {"config", "show"});
    CHECK(s.code == kExitOk);
    CHECK(contains(s.out, "allocator:    local"));
    CHECK(contains(s.out, "generatedDir: generated"));

    RunResult set = run(t.p, {"config", "set", "service.url", "http://example:1"});
    CHECK(set.code == kExitOk);

    // 配置落盘且可分页读取
    std::string cfg = read_all(t.config_file());
    CHECK(contains(cfg, "http://example:1"));
    RunResult s2 = run(t.p, {"config", "show"});
    CHECK(contains(s2.out, "http://example:1"));
}

// ==================== 验收标准 #6：后端不可用时的行为（P0） ====================
//
// 规格来源：
//   - 计划 §12 验收标准 6：「后端不可用时，已有类型编辑和生成不受影响。」
//   - 使用指南 §8「服务不可用时的行为」：「不会静默回退本地……服务请求失败直接抛异常」。
//   - 使用指南 §6 退出码表：1 = 运行期错误（IO / 登记表读写 / 分配器不可用）。
//
// 逐条独立成测试，共 8 条（2 条必须失败 + 6 条必须照常成功）。

// 准备「既有类型 + 服务分配器指向不可达地址」的现场。
// 已有类型必须在切到 service 之前用本地分配器建好（服务不可用时 add 本就不能工作）。
static void scene_service_allocator_down(TempDir const& t, std::string const& url = "http://127.0.0.1:9") {
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});
    run(t.p, {"config", "set", "allocator", "service"});
    run(t.p, {"config", "set", "service.url", url});
}

// 14. 服务分配器不可用时，add 必须失败（exit 1）、报错明确、且不得静默回退本地。
static void test_service_down_add_fails() {
    TempDir t;
    scene_service_allocator_down(t);

    // 回退本地与否的判据：本地分配器的高水位文件（registry/ids.json）不得被这次失败尝试改动。
    std::string const highwater_before = read_all(t.p / "registry" / "ids.json");
    CHECK_MSG(!highwater_before.empty(), "本地分配器应已落盘高水位（add player 之后）");

    RunResult a = run(t.p, {"add", "boss", "--class", "Boss"});
    CHECK_MSG(a.code == kExitError, "服务分配器不可用时 add 必须是运行期错误（exit 1）");
    CHECK_MSG(!a.err.empty(), "必须给出明确错误，不能静默失败");
    CHECK_MSG(contains(a.err, "不可用"), "错误文本应说明分配器不可用");
    CHECK_MSG(!fs::exists(t.types_dir() / "boss.json"), "分配失败不得写出类型文件");
    CHECK_MSG(read_all(t.p / "registry" / "ids.json") == highwater_before,
              "服务分配失败不得消耗本地号（静默回退本地的证据）");

    // 既有类型没被这次失败波及
    TypeRecord player = load_rec(t.types_dir(), "player");
    CHECK(player.typeId == 1001);
    CHECK(player.status == TypeStatus::Active);
}

// 15. 服务分配器不可用时，allocator next 必须失败（exit 1），且不发放任何号。
static void test_service_down_allocator_next_fails() {
    TempDir t;
    scene_service_allocator_down(t);

    std::string const highwater_before = read_all(t.p / "registry" / "ids.json");

    RunResult nx = run(t.p, {"allocator", "next"});
    CHECK_MSG(nx.code == kExitError, "服务分配器不可用时 allocator next 必须是 exit 1");
    CHECK_MSG(!nx.err.empty(), "必须给出明确错误");
    CHECK_MSG(contains(nx.err, "不可用"), "错误文本应说明分配器不可用");
    CHECK_MSG(nx.out.find("1002") == std::string::npos, "失败时不得把下一个号当成已分配报出来");
    CHECK_MSG(read_all(t.p / "registry" / "ids.json") == highwater_before,
              "服务分配失败不得消耗本地号（静默回退本地的证据）");

    // 切回 local 后号仍从 1002 起：证明上面那次失败没吃掉号
    run(t.p, {"config", "set", "allocator", "local"});
    RunResult back = run(t.p, {"allocator", "next"});
    CHECK(back.code == kExitOk);
    CHECK_MSG(contains(back.out, "1002"), "失败的服务分配不得消耗号，切回 local 后仍是 1002");
}

// 16. 服务分配器不可用时，list 必须照常成功（只读登记表，不碰分配器）。
static void test_service_down_list_ok() {
    TempDir t;
    scene_service_allocator_down(t);

    RunResult l = run(t.p, {"list"});
    CHECK_MSG(l.code == kExitOk, "服务分配器不可用时 list 必须 exit 0");
    CHECK(contains(l.out, "player"));
    CHECK_MSG(contains(l.out, "共 1 个类型"), "list 应照常列出既有类型");

    RunResult lj = run(t.p, {"list", "--json"});
    CHECK_MSG(lj.code == kExitOk, "服务分配器不可用时 list --json 必须 exit 0");
    sp::JsonVal arr;
    bool      parsed = true;
    try {
        arr = sp::JsonVal::parse(lj.out);
    } catch (std::exception const&) {
        parsed = false;
    }
    CHECK(parsed);
    CHECK_MSG(arr.type == sp::JsonVal::Array && arr.arrVal.size() == 1,
              "list --json 应照常给出 1 条登记");
}

// 17. 服务分配器不可用时，show 必须照常成功（读登记表，不分配）。
static void test_service_down_show_ok() {
    TempDir t;
    scene_service_allocator_down(t);

    RunResult s = run(t.p, {"show", "player"});
    CHECK_MSG(s.code == kExitOk, "服务分配器不可用时 show 必须 exit 0");
    CHECK(contains(s.out, "player"));
    CHECK(contains(s.out, "Player"));

    RunResult sj = run(t.p, {"show", "player", "--json"});
    CHECK_MSG(sj.code == kExitOk, "服务分配器不可用时 show --json 必须 exit 0");
    sp::JsonVal o;
    bool      parsed = true;
    try {
        o = sp::JsonVal::parse(sj.out);
    } catch (std::exception const&) {
        parsed = false;
    }
    CHECK(parsed);
    if (parsed) {
        CHECK(o["key"].strVal == "player");
        CHECK(json_is_u64(o["typeId"], 1001));
        CHECK(o["className"].strVal == "Player");
        CHECK(o["status"].strVal == "active");
    }
}

// 18. 服务分配器不可用时，field add 必须照常成功并落盘（编辑既有类型不需要分配器）。
static void test_service_down_field_add_ok() {
    TempDir t;
    scene_service_allocator_down(t);

    // 命令与取值照抄计划 §9.5 示例：field add player title --type "std::string" --default "\"\""
    RunResult a = run(t.p, {"field", "add", "player", "title", "--type", "std::string",
                            "--default", "\"\""});
    CHECK_MSG(a.code == kExitOk, "服务分配器不可用时 field add 必须 exit 0");
    CHECK(contains(a.out, "title"));

    TypeRecord rec = load_rec(t.types_dir(), "player");
    CHECK_MSG(rec.fields.size() == 1, "field add 必须把字段写进登记文件");
    if (rec.fields.size() == 1) {
        CHECK(rec.fields[0].name == "title");
        CHECK(rec.fields[0].type == "std::string");
        CHECK(rec.fields[0].defaultValue == "\"\"");
    }
    CHECK_MSG(rec.typeId == 1001, "编辑字段不得改动 typeId");
}

// 19. 服务分配器不可用时，field list 必须照常成功（列字段，不分配）。
static void test_service_down_field_list_ok() {
    TempDir t;
    scene_service_allocator_down(t);
    run(t.p, {"field", "add", "player", "title", "--type", "std::string"});

    RunResult l = run(t.p, {"field", "list", "player"});
    CHECK_MSG(l.code == kExitOk, "服务分配器不可用时 field list 必须 exit 0");
    CHECK(contains(l.out, "title"));
    CHECK(contains(l.out, "std::string"));

    RunResult lj = run(t.p, {"field", "list", "player", "--json"});
    CHECK_MSG(lj.code == kExitOk, "field list --json 也必须 exit 0");
    sp::JsonVal o;
    bool      parsed = true;
    try {
        o = sp::JsonVal::parse(lj.out);
    } catch (std::exception const&) {
        parsed = false;
    }
    CHECK(parsed);
    if (parsed) {
        CHECK(o["key"].strVal == "player");
        CHECK(o["fields"].type == sp::JsonVal::Array && o["fields"].arrVal.size() == 1);
    }
}

// 20. 服务分配器不可用时，version publish 必须照常成功并落盘快照。
//     规格：计划 §9.6「publish：固化版本元数据」；指南 §7.3「快照只追加、不覆盖」。
static void test_service_down_version_publish_ok() {
    TempDir t;
    scene_service_allocator_down(t);
    run(t.p, {"field", "add", "player", "level", "--type", "sp::i32", "--default", "0"});

    RunResult p = run(t.p, {"version", "publish", "player", "--version", "1"});
    CHECK_MSG(p.code == kExitOk, "服务分配器不可用时 version publish 必须 exit 0");
    CHECK(contains(p.out, "已发布"));

    fs::path snap = t.p / "registry" / "versions" / "player" / "1.json";
    CHECK_MSG(fs::exists(snap), "publish 必须写出 registry/versions/player/1.json");
    CHECK_MSG(load_rec(t.types_dir(), "player").currentVersion == 1,
              "publish 必须把登记表的 currentVersion 同步为 1");

    RunResult vl = run(t.p, {"version", "list", "player"});
    CHECK(vl.code == kExitOk);
    CHECK_MSG(contains(vl.out, "1"), "version list 应列出已发布的版本 1");
}

// 21. 服务分配器不可用时，render 必须照常成功并产出全部生成物。
//     规格：计划 §9.2「render：重新生成注册表和字段片段」；指南 §3 生成物清单。
static void test_service_down_render_ok() {
    TempDir t;
    scene_service_allocator_down(t);
    run(t.p, {"field", "add", "player", "level", "--type", "sp::i32"});

    RunResult r = run(t.p, {"render"});
    CHECK_MSG(r.code == kExitOk, "服务分配器不可用时 render 必须 exit 0");
    CHECK(contains(r.out, "已生成"));
    CHECK_MSG(fs::exists(t.generated_dir() / "registry.gen.hpp"), "必须生成 registry.gen.hpp");
    CHECK_MSG(fs::exists(t.generated_dir() / "player.fields.inc"), "必须生成 player.fields.inc");
    CHECK_MSG(fs::exists(t.generated_dir() / "player.typeid.inc"), "必须生成 player.typeid.inc");
    CHECK_MSG(fs::exists(t.generated_dir() / "player.typedesc.inc"), "必须生成 player.typedesc.inc");
}

// 22. 服务分配器不可用时，check 必须照常成功（CI 闸门不能依赖分配服务）。
//     规格：计划 §9.2 + §12 验收标准 6/7（check 是合并前的统一闸门）。
static void test_service_down_check_ok() {
    TempDir t;
    scene_service_allocator_down(t);
    run(t.p, {"field", "add", "player", "level", "--type", "sp::i32"});
    run(t.p, {"render"});

    RunResult c = run(t.p, {"check"});
    CHECK_MSG(c.code == kExitOk, "服务分配器不可用时 check 必须 exit 0（无问题时）");
    CHECK(contains(c.out, "检查通过"));

    // 但 check 的失败判据不能被服务不可用掩盖：有真问题仍是 3
    run(t.p, {"rename", "player", "--class", "Hero"}); // 改了登记表但不 render → 生成物过期
    RunResult c2 = run(t.p, {"check"});
    CHECK_MSG(c2.code == kExitCheckFailed, "服务分配器不可用时 check 仍须能报出真问题（exit 3）");
    CHECK(contains(c2.out, "过期"));
}

// ==================== P1：退出码与参数校验一致性 ====================

// 23. 每个命令（含分组子命令）的 `<cmd> --help` 都必须 exit 0 且有该命令自己的帮助。
//     规格：计划 §9.1「sp-type --help」+ 指南 §6「查看帮助的正确写法：sp-type <命令> --help」；
//           指南 §6 同时说明：帮助开关写在前面（--help <命令>）只会打印全局帮助。
static void test_help_every_command() {
    TempDir t;

    struct Case {
        std::vector<std::string> args;
        char const*              name;
    };
    std::vector<Case> cases = {
        {{"init", "--help"}, "init"},
        {{"check", "--help"}, "check"},
        {{"render", "--help"}, "render"},
        {{"config", "show", "--help"}, "config show"},
        {{"config", "set", "--help"}, "config set"},
        {{"allocator", "status", "--help"}, "allocator status"},
        {{"allocator", "next", "--help"}, "allocator next"},
        {{"allocator", "reserve", "--help"}, "allocator reserve"},
        {{"add", "--help"}, "add"},
        {{"list", "--help"}, "list"},
        {{"show", "--help"}, "show"},
        {{"rename", "--help"}, "rename"},
        {{"delete", "--help"}, "delete"},
        {{"field", "list", "--help"}, "field list"},
        {{"field", "add", "--help"}, "field add"},
        {{"field", "remove", "--help"}, "field remove"},
        {{"field", "rename", "--help"}, "field rename"},
        {{"field", "set-type", "--help"}, "field set-type"},
        {{"field", "set-default", "--help"}, "field set-default"},
        {{"field", "move", "--help"}, "field move"},
        {{"version", "list", "--help"}, "version list"},
        {{"version", "show", "--help"}, "version show"},
        {{"version", "diff", "--help"}, "version diff"},
        {{"version", "preview", "--help"}, "version preview"},
        {{"version", "publish", "--help"}, "version publish"},
    };
    for (auto const& c : cases) {
        RunResult h = run(t.p, c.args);
        std::string what = c.name;
        CHECK_MSG(h.code == kExitOk, what + " --help 必须 exit 0");
        CHECK_MSG(!h.out.empty(), what + " --help 必须有输出");
        CHECK_MSG(contains(h.out, "用法"), what + " --help 应给出用法说明");
        // 单命令帮助不能退化成全局帮助：全局帮助里有整张退出码表，单命令帮助没有
        CHECK_MSG(!contains(h.out, "退出码:"), what + " --help 得到的是全局帮助，不是该命令的帮助");
    }

    // 帮助开关放在前面（--help <命令>）：按指南 §6 打印的是全局帮助
    RunResult wrong = run(t.p, {"--help", "add"});
    CHECK_MSG(wrong.code == kExitOk, "--help <命令> 按指南仍是 exit 0");
    CHECK_MSG(contains(wrong.out, "退出码:"), "--help <命令> 打印的应是全局帮助（含退出码表）");
}

// 24. 非法取值一律 exit 2（不是 1，也不是 0）。
//     规格：指南 §6 退出码表「2 = 参数错误（未知命令、缺参数、非法取值）」。
static void test_usage_invalid_values() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});
    run(t.p, {"field", "add", "player", "name", "--type", "std::string"});

    struct Case {
        std::vector<std::string> args;
        char const*              why;
    };
    std::vector<Case> cases = {
        {{"allocator", "reserve", "--count", "-1"}, "负的 --count 是非法取值"},
        {{"field", "move", "player", "name", "--to", "-1"}, "负的 --to 是非法取值"},
        {{"field", "move", "player", "name", "--to", "9"}, "越界的 --to 是非法取值"},
        {{"version", "publish", "player", "--version", "0"}, "版本号 0 是非法取值"},
        {{"version", "publish", "player", "--version", "abc"}, "版本号非数字是非法取值"},
        {{"list", "--status", "bogus"}, "非法 status"},
    };
    for (auto const& c : cases) {
        RunResult r = run(t.p, c.args);
        CHECK_MSG(r.code == kExitUsage, std::string(c.why) + " → exit 2");
        CHECK_MSG(!r.err.empty(), std::string(c.why) + " 必须有错误输出");
    }

    // 非法取值不得改坏登记表/生成物
    CHECK_MSG(load_rec(t.types_dir(), "player").fields.size() == 1, "非法参数不得改动登记表");
}

// ==================== P2：CLI 语义正确性 ====================

// 25. add 之后 show --json 能读出 key / typeId / className / status。
//     规格：计划 §9.4「add 自动分配 ID」+ 模型三身份（指南 §2 表：key/typeId/className 三个身份）。
static void test_add_then_show_json_identity() {
    TempDir t;
    run(t.p, {"init"});

    RunResult a = run(t.p, {"add", "inventory", "--class", "game::Inventory",
                            "--file", "include/game/Inventory.hpp"});
    CHECK_MSG(a.code == kExitOk, "add 必须成功");

    RunResult s = run(t.p, {"show", "inventory", "--json"});
    CHECK_MSG(s.code == kExitOk, "show --json 必须成功");
    sp::JsonVal o;
    bool      parsed = true;
    try {
        o = sp::JsonVal::parse(s.out);
    } catch (std::exception const&) {
        parsed = false;
    }
    CHECK(parsed);
    if (parsed) {
        CHECK_MSG(o["key"].strVal == "inventory", "show --json 的 key 应是登记名");
        CHECK_MSG(json_is_u64(o["typeId"], 1001), "show --json 的 typeId 应是分配的 1001");
        CHECK_MSG(o["className"].strVal == "game::Inventory", "show --json 的 className 应是 --class 原样");
        CHECK_MSG(o["status"].strVal == "active", "新登记类型的 status 必须是 active");
        CHECK_MSG(o["sourceFile"].strVal == "include/game/Inventory.hpp", "--file 应被登记");
    }
}

// 取 field list --json 的字段顺序（失败返回空）。
static std::vector<std::string> field_order(TempDir const& t, std::string const& key) {
    std::vector<std::string> names;
    RunResult                r = run(t.p, {"field", "list", key, "--json"});
    if (r.code != kExitOk) return names;
    try {
        sp::JsonVal o = sp::JsonVal::parse(r.out);
        for (auto const& f : o["fields"].arrVal) names.push_back(f["name"].strVal);
    } catch (std::exception const&) {
        names.clear();
    }
    return names;
}

// 26. field move --to：合法下标真的改变成员顺序；越界是参数错误（exit 2）且不改数据。
//     规格：计划 §9.5「field move <key> <field> --to <index>」+「fields 顺序就是 C++ 成员顺序」，
//           指南 §6「index 为 0-based，越界报错」+ 退出码表「非法取值 = 2」。
static void test_field_move_order_and_bounds() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});
    run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    run(t.p, {"field", "add", "player", "level", "--type", "sp::i32"});
    run(t.p, {"field", "add", "player", "title", "--type", "std::string"});
    CHECK(field_order(t, "player") == std::vector<std::string>({"name", "level", "title"}));

    // 把最后一个字段移到首位
    RunResult m = run(t.p, {"field", "move", "player", "title", "--to", "0"});
    CHECK_MSG(m.code == kExitOk, "合法的 field move 必须 exit 0");
    CHECK_MSG(field_order(t, "player") == std::vector<std::string>({"title", "name", "level"}),
              "field move --to 0 后 title 应成为第一个成员");

    // 再把中间字段后移一位
    RunResult m2 = run(t.p, {"field", "move", "player", "title", "--to", "2"});
    CHECK_MSG(m2.code == kExitOk, "合法的 field move 必须 exit 0");
    CHECK_MSG(field_order(t, "player") == std::vector<std::string>({"name", "level", "title"}),
              "field move --to 2 后 title 应回到最后");

    // 越界（3 个字段的合法下标是 0..2）
    RunResult bad = run(t.p, {"field", "move", "player", "name", "--to", "3"});
    CHECK_MSG(bad.code == kExitUsage, "越界 --to 必须是参数错误（exit 2）");
    CHECK_MSG(!bad.err.empty(), "越界 --to 必须有错误输出");
    CHECK_MSG(field_order(t, "player") == std::vector<std::string>({"name", "level", "title"}),
              "越界 move 不得改动字段顺序");
}

// 27. version publish 的三条拒绝路径都必须是运行期错误（exit 1）且不写快照。
//     规格：指南 §7.2「任一失败即拒绝，且不写文件」：
//       规则1 版本号必须连续（首次为 1，之后为 最新+1；同版本号已存在即失败）
//       规则3 删字段必须声明 --allow-drop
static void test_version_publish_rejections() {
    TempDir t;
    run(t.p, {"init"});
    run(t.p, {"add", "player", "--class", "Player"});
    run(t.p, {"field", "add", "player", "name", "--type", "std::string"});
    run(t.p, {"field", "add", "player", "level", "--type", "sp::i32"});

    fs::path versions = t.p / "registry" / "versions" / "player";

    RunResult p1 = run(t.p, {"version", "publish", "player", "--version", "1"});
    CHECK_MSG(p1.code == kExitOk, "首次发布版本 1 必须成功");
    CHECK(fs::exists(versions / "1.json"));
    std::string const v1_bytes = read_all(versions / "1.json");

    // (a) 重复版本号
    RunResult dup = run(t.p, {"version", "publish", "player", "--version", "1"});
    CHECK_MSG(dup.code == kExitError, "重复版本号必须 exit 1");
    CHECK_MSG(contains(dup.err, "已存在"), "重复版本号应说明版本已存在");
    CHECK_MSG(read_all(versions / "1.json") == v1_bytes, "被拒绝的重复发布不得改写已有快照");

    // (b) 跳号（最新是 1，下一个只能是 2）
    RunResult skip = run(t.p, {"version", "publish", "player", "--version", "3"});
    CHECK_MSG(skip.code == kExitError, "跳号必须 exit 1");
    CHECK_MSG(contains(skip.err, "连续"), "跳号应说明版本号必须连续");
    CHECK_MSG(!fs::exists(versions / "3.json"), "被拒绝的跳号不得写出快照");

    // (c) 删字段但不声明 --allow-drop
    CHECK_MSG(run(t.p, {"field", "remove", "player", "level", "--allow-drop"}).code == kExitOk,
              "field remove --allow-drop 应成功");
    RunResult drop = run(t.p, {"version", "publish", "player", "--version", "2"});
    CHECK_MSG(drop.code == kExitError, "删除字段未声明 --allow-drop 必须 exit 1");
    CHECK_MSG(contains(drop.err, "--allow-drop"), "拒绝原因应点名 --allow-drop");
    CHECK_MSG(!fs::exists(versions / "2.json"), "被拒绝的发布不得写出快照");
    CHECK_MSG(load_rec(t.types_dir(), "player").currentVersion == 1,
              "被拒绝的发布不得改动 currentVersion");

    // 补齐声明后同一条命令必须成功（证明上面的拒绝是「缺声明」而不是别的原因）
    RunResult ok = run(t.p, {"version", "publish", "player", "--version", "2", "--allow-drop", "level"});
    CHECK_MSG(ok.code == kExitOk, "补齐 --allow-drop 后发布必须成功");
    CHECK(fs::exists(versions / "2.json"));
    CHECK(load_rec(t.types_dir(), "player").currentVersion == 2);
}

int main() {
    std::cout << "== sp-type CLI (T3) ==\n";

    test_help();
    test_version();
    test_usage_errors();
    test_init();
    test_add_and_json();
    test_rename();
    test_delete_tombstone();
    test_check_covers_new_fragments();
    test_check_stale_generated();
    test_check_duplicate_id();
    test_render_cleans_stale();
    test_allocator();
    test_allocator_service_without_url();
    test_field_version_implemented();
    test_config();

    test_service_down_add_fails();
    test_service_down_allocator_next_fails();
    test_service_down_list_ok();
    test_service_down_show_ok();
    test_service_down_field_add_ok();
    test_service_down_field_list_ok();
    test_service_down_version_publish_ok();
    test_service_down_render_ok();
    test_service_down_check_ok();

    test_help_every_command();
    test_usage_invalid_values();

    test_add_then_show_json_identity();
    test_field_move_order_and_bounds();
    test_version_publish_rejections();

    std::cout << "检查项 " << g_checks << " 个，失败 " << g_failed << " 个\n";
    if (g_failed != 0) {
        std::cerr << "FAILED\n";
        return 1;
    }
    std::cout << "OK\n";
    return 0;
}
