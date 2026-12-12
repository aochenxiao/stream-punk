// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T7 可选 ID 分配服务测试（计划 §6.2）
//
// 本文件自带 main：不链接 test/test_main.cpp、不把 test/ 放进 include 路径，也不依赖 doctest，
// 与 T1/T2/T5 的测试保持一致。
//
// 并发与持久化直接测分配核心（IdStore）；HTTP 层只测纯函数路由（handle_request），
// 不监听端口 —— 测试环境不抢端口，也不会残留进程。

#include "sp_type_service/allocator.hpp"
#include "test_temp_dir.hpp"
#include "sp_type_service/http.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace sp_type_service;
using sp::JsonVal;

// ============================== 最小断言框架 ==============================

static int g_checks = 0;
static int g_failed = 0;

static void report(bool ok, char const* expr, std::string const& what, int line) {
    ++g_checks;
    if (ok) return;
    ++g_failed;
    std::cerr << "  FAIL (line " << line << "): " << (what.empty() ? expr : what.c_str()) << "   <- "
              << expr << "\n";
}

#define CHECK(expr) report((expr), #expr, "", __LINE__)
#define CHECK_MSG(expr, what) report((expr), #expr, (what), __LINE__)

// 期望一段代码抛异常（用于失败用例）
static void expect_throw(std::string const& what, std::function<void()> const& fn, int line) {
    ++g_checks;
    try {
        fn();
    } catch (std::exception const&) {
        return;  // 期望的失败
    }
    ++g_failed;
    std::cerr << "  FAIL (line " << line << "): 期望失败但成功了 —— " << what << "\n";
}

// ============================== 工具 ==============================

// 临时目录守卫：必须声明在 IdStore 之前，才会在它之后析构 ——
// Windows 上日志文件还开着时删不掉目录。
struct TempDir {
    fs::path p;
    explicit TempDir(fs::path path) : p(std::move(path)) {}
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
};

// 每次用唯一临时目录，避免并行跑测试时互相踩
static fs::path make_dir(char const* tag) {
    static std::mt19937_64 rng(
        static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::path p = sp_test::temp_root() /
                 (std::string("sp-type-service-test-") + tag + "-" + std::to_string(rng()));
    std::error_code ec;
    fs::remove_all(p, ec);
    return p;
}

static Sz id_of(std::string const& body, char const* field) {
    JsonVal v = JsonVal::parse(body);
    JsonVal const& f = v[field];
    if (f.type == JsonVal::Uint) return static_cast<Sz>(f.uVal);
    if (f.type == JsonVal::Int && f.iVal > 0) return static_cast<Sz>(f.iVal);
    return 0;
}

static bool has_error_field(std::string const& body) {
    return body.find("\"error\"") != std::string::npos;
}

// ============================== 分配核心 ==============================

static void test_allocate_increments() {
    TempDir const tmp{make_dir("increments")};
    fs::path const dir = tmp.p;
    IdStore        s(dir);
    CHECK_MSG(s.high_water() == 0, "日志为空时高水位应为 0");
    CHECK(s.allocate() == sp_type::kFirstTypeId);
    CHECK(s.allocate() == sp_type::kFirstTypeId + 1);
    CHECK(s.allocate() == sp_type::kFirstTypeId + 2);
    CHECK_MSG(s.high_water() == sp_type::kFirstTypeId + 2, "高水位应等于最后一次分配值");
}

static void test_reserve_range() {
    TempDir const tmp{make_dir("reserve")};
    fs::path const dir = tmp.p;
    IdStore        s(dir);

    auto const [r1first, r1last] = s.reserve(20);
    CHECK_MSG(r1first == sp_type::kFirstTypeId, "首个号段从首个 typeId 开始");
    CHECK_MSG(r1last == r1first + 19, "号段长度必须正好等于请求量");
    CHECK(r1last - r1first + 1 == 20);

    auto const [r2first, r2last] = s.reserve(3);  // 不重叠，紧跟上一段
    CHECK(r2first == r1last + 1);
    CHECK(r2last == r1last + 3);

    CHECK_MSG(s.allocate() == r2last + 1, "单发应接在预约段之后");

    expect_throw("reserve(0) 应报错", [&] { (void)s.reserve(0); }, __LINE__);
    expect_throw("reserve 超出 u32 剩余空间应报错",
                 [&] { (void)s.reserve(std::numeric_limits<std::size_t>::max()); }, __LINE__);

    // 失败不消耗号
    CHECK_MSG(s.allocate() == r2last + 2, "失败请求不得吞掉 typeId");
}

// 允许空号：预约后不「使用」，后续分配仍从预约末尾继续
static void test_holes_allowed() {
    TempDir const tmp{make_dir("holes")};
    fs::path const dir = tmp.p;
    IdStore        s(dir);
    auto const [first, last] = s.reserve(5);
    CHECK(first == sp_type::kFirstTypeId && last == first + 4);
    CHECK_MSG(s.allocate() == last + 1, "预约段内不用掉的号不应被补洞复用");
}

// 重启不回退：销毁并重建实例，下一个 ID 必须大于之前已分配的最大值
static void test_restart_no_regression() {
    TempDir const tmp{make_dir("restart")};
    fs::path const dir = tmp.p;

    Sz last = 0;
    {
        IdStore s(dir);
        for (int i = 0; i < 5; ++i) last = s.allocate();
        CHECK(last == sp_type::kFirstTypeId + 4);
    }
    {
        IdStore s(dir);  // 重读持久化
        CHECK_MSG(s.high_water() == last, "重启后高水位应等于日志记录的最大值");
        CHECK_MSG(s.allocate() == last + 1, "重启后不得回退");
        auto const [rfirst, rlast] = s.reserve(2);
        CHECK(rfirst == last + 2);
        last = rlast;
    }
    {
        IdStore s(dir);
        // 预约段（即使调用方从未落成类型文件）同样不回退
        CHECK_MSG(s.allocate() == last + 1, "预约过的号重启后不得重发");
    }
}

// 崩溃可能留下半行：忽略它，其余记录照常生效，且不越过已记录的最大值
static void test_torn_log_line() {
    TempDir const tmp{make_dir("torn")};
    fs::path const dir = tmp.p;
    {
        IdStore s(dir);
        (void)s.allocate();  // 1001
        (void)s.allocate();  // 1002
    }
    {
        std::ofstream out(dir / "ids.log", std::ios::app | std::ios::binary);
        out << R"({"op":"allocate","typeId":1003,)" << "10";  // 断在半行，无换行
    }
    {
        IdStore s(dir);
        CHECK_MSG(s.high_water() == sp_type::kFirstTypeId + 1, "未写完的半行不应计入高水位");
        CHECK_MSG(s.allocate() == sp_type::kFirstTypeId + 2, "残行被忽略后仍从 1003 继续");
    }
    {
        // 新记录必须写在补好的换行之后，否则会和残行粘成一条谁也读不懂的记录
        IdStore s(dir);
        CHECK_MSG(s.high_water() == sp_type::kFirstTypeId + 2, "残行之后的分配应能正常重放");
    }
}

// 并发：8 线程 × 50 次 allocate → 400 个唯一 ID
static void test_concurrent_allocate() {
    TempDir const tmp{make_dir("concurrent")};
    fs::path const dir = tmp.p;
    IdStore        s(dir);

    constexpr int kThreads = 8;
    constexpr int kPerThread = 50;

    std::vector<std::vector<Sz>> got(kThreads);
    std::vector<std::thread>     threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&s, &got, t] {
            got[t].reserve(kPerThread);
            for (int i = 0; i < kPerThread; ++i) got[t].push_back(s.allocate());
        });
    }
    for (auto& th : threads) th.join();

    std::set<Sz> unique;
    for (auto const& v : got) unique.insert(v.begin(), v.end());

    CHECK_MSG(unique.size() == static_cast<std::size_t>(kThreads * kPerThread),
              "并发分配出现重复 ID");
    CHECK_MSG(*unique.begin() == sp_type::kFirstTypeId, "并发首个 ID 应为 1001");
    CHECK_MSG(*unique.rbegin() == sp_type::kFirstTypeId + kThreads * kPerThread - 1,
              "并发分配应恰好用满连续号段");

    // 落盘同样完整：日志条数 == 分配次数
    std::size_t lines = 0;
    {
        std::ifstream in(dir / "ids.log");
        std::string   line;
        while (std::getline(in, line)) {
            if (!line.empty()) ++lines;
        }
    }
    CHECK_MSG(lines == static_cast<std::size_t>(kThreads * kPerThread), "每条分配都应落盘");
}

// ============================== HTTP 路由 ==============================

static void test_http_routes() {
    TempDir const tmp{make_dir("http")};
    fs::path const dir = tmp.p;
    IdStore        store(dir);

    // 1) allocate：T2 客户端发的是空 JSON 对象 "{}"
    {
        HttpReply const r = handle_request(store, "POST", "/v1/ids/allocate", "{}");
        std::cout << "  allocate 请求体 {} -> " << r.status << ' ' << r.body << "\n";
        CHECK(r.status == 200);
        CHECK(id_of(r.body, "typeId") == sp_type::kFirstTypeId);
    }

    // 2) allocate：空请求体同样接受（服务端只关心方法+路径）
    {
        HttpReply const r = handle_request(store, "POST", "/v1/ids/allocate", "");
        CHECK(r.status == 200);
        CHECK(id_of(r.body, "typeId") == sp_type::kFirstTypeId + 1);
    }

    // 3) reserve：号段长度 == count
    {
        HttpReply const r = handle_request(store, "POST", "/v1/ids/reserve", R"({"count": 3})");
        std::cout << "  reserve 请求体 {count:3} -> " << r.status << ' ' << r.body << "\n";
        CHECK(r.status == 200);
        Sz const first = id_of(r.body, "firstId");
        Sz const last = id_of(r.body, "lastId");
        CHECK(first == sp_type::kFirstTypeId + 2);
        CHECK_MSG(last - first + 1 == 3, "lastId - firstId + 1 必须等于 count");
    }

    // 4) 查询串不影响路由
    {
        HttpReply const r = handle_request(store, "POST", "/v1/ids/allocate?x=1", "{}");
        CHECK(r.status == 200);
    }

    // 5) 未知路径 → 404 + error 字段
    {
        HttpReply const r = handle_request(store, "POST", "/v1/nope", "{}");
        CHECK(r.status == 404);
        CHECK_MSG(has_error_field(r.body), "错误响应必须含 error 字段");
    }

    // 6) 非 POST → 405
    {
        HttpReply const r = handle_request(store, "GET", "/v1/ids/allocate", "");
        CHECK(r.status == 405);
        CHECK_MSG(has_error_field(r.body), "错误响应必须含 error 字段");
    }

    // 7) 各类非法 reserve 请求 → 400，且不消耗号
    struct BadReserve {
        char const* body;
        char const* why;
    };
    BadReserve const bad[] = {
        {"{", "body 不是合法 JSON"},
        {R"({"count": 0})", "count = 0"},
        {R"({"count": -1})", "count 为负"},
        {R"({"count": "3"})", "count 不是数字"},
        {"{}", "缺少 count"},
        {"", "空请求体"},
        {R"({"data": {"count": 3}})", "count 不在顶层"},
    };
    for (auto const& b : bad) {
        HttpReply const r = handle_request(store, "POST", "/v1/ids/reserve", b.body);
        CHECK_MSG(r.status == 400, std::string("应拒绝：") + b.why);
        CHECK_MSG(has_error_field(r.body), std::string("错误响应必须含 error 字段：") + b.why);
    }

    // 8) allocate 的非法 body → 400（合法 JSON 但不是对象也算非法）
    {
        HttpReply const r = handle_request(store, "POST", "/v1/ids/allocate", "not-json");
        CHECK(r.status == 400);
        CHECK_MSG(has_error_field(r.body), "错误响应必须含 error 字段");
        HttpReply const r2 = handle_request(store, "POST", "/v1/ids/allocate", "[1,2]");
        CHECK(r2.status == 400);
    }

    // 9) 失败请求没有消耗号：上面已经发到 1006（1001/1002 单发、1003..1005 预约、1006 带查询串的单发），
    //    下一个应是 1007
    {
        HttpReply const r = handle_request(store, "POST", "/v1/ids/allocate", "{}");
        CHECK_MSG(id_of(r.body, "typeId") == sp_type::kFirstTypeId + 6, "错误请求不得吞掉 typeId");
    }
}

// ============================== main ==============================

int main() {
    std::cout << "===== T7 ID 分配服务测试 =====\n";

    test_allocate_increments();
    test_reserve_range();
    test_holes_allowed();
    test_restart_no_regression();
    test_torn_log_line();
    test_concurrent_allocate();
    test_http_routes();

    std::cout << "===== " << (g_failed == 0 ? "全部通过" : "存在失败") << "：共 " << g_checks
              << " 项检查，失败 " << g_failed << " 项 =====\n";
    return g_failed == 0 ? 0 : 1;
}
