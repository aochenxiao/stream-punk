// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T2 分配器测试：LocalAllocator（计划 §6.1）+ ServiceAllocator（计划 §6.2 客户端）
//
// 本文件自带 main：不链接 test/test_main.cpp，也不把 test/ 放进 include 路径，
// 因此不依赖 test/custom_type.hpp，照 T1 的 test_sp_type_registry.cpp 做法。
// 断言使用手写最小实现（无需 doctest）。
//
// 服务分配器用注入的假传输验证，不联网、不依赖 T7 的服务端。

#include "sp_type/allocator.hpp"
#include "test_temp_dir.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <random>
#include <stdexcept>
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

static std::string error_text(std::function<void()> const& fn) {
    try {
        fn();
    } catch (std::exception const& e) {
        return e.what();
    }
    return "";
}

// 临时目录，析构自动清理
struct TempDir {
    fs::path p;
    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-t2-" + std::to_string(std::random_device{}()) +
                                         "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
};

// 读文件原文（比较高水位文件是否被改写）
static std::string read_text(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// ============================== 测试数据 ==============================

// 用 T1 的 Registry::save 造登记文件，顺带吃一遍它的校验规则（save 不建目录）
static void write_type(fs::path const& typesDir, std::string const& key, Sz id,
                       TypeStatus status = TypeStatus::Active) {
    fs::create_directories(typesDir);
    TypeRecord r;
    r.key = key;
    r.typeId = id;
    r.className = key + "_C";
    r.status = status;
    Registry(typesDir).save(r);
}

// ============================== 本地分配器 ==============================

// 1. 空登记表（目录都不存在）从起始值开始；起始值可配置
static void test_local_empty_registry() {
    std::cout << "[1] 空登记表从起始值开始\n";
    TempDir td;

    LocalAllocator a(td.p / "does-not-exist");
    CHECK_MSG(a.allocate() == kFirstTypeId, "空登记表首个 ID 应等于 kFirstTypeId(1001)");

    LocalAllocator custom(td.p / "does-not-exist", 2000);
    CHECK_MSG(custom.allocate() == 2000, "起始值应可通过构造函数配置");
}

// 2. 已有 1001/1002 → 分配 1003
static void test_local_after_existing() {
    std::cout << "[2] 已有活动类型取最大值加一\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "player", 1001);
    write_type(dir, "monster", 1002);

    LocalAllocator a(dir);
    CHECK_MSG(a.allocate() == 1003, "活动类型最大 1002 时应分配 1003");
}

// 3. 墓碑参与：活动最大 1002、墓碑 1005 → 1006（不是 1003）
static void test_local_tombstone_counted() {
    std::cout << "[3] 墓碑参与计算，删除活动类型不让 ID 回退\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "player", 1001);
    write_type(dir, "monster", 1002);
    write_type(dir, "old_thing", 1005, TypeStatus::Deleted);

    LocalAllocator a(dir);
    CHECK_MSG(a.allocate() == 1006, "墓碑 1005 存在时应分配 1006，而不是 1003");
}

// 4. 空洞不补：1001、1005 存在（1005 为活动）→ 仍分配 1006
static void test_local_hole_not_filled() {
    std::cout << "[4] 空洞不补\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "player", 1001);
    write_type(dir, "late", 1005);

    LocalAllocator a(dir);
    CHECK_MSG(a.allocate() == 1006, "存在空洞 1002..1004 时应分配 1006，允许留空号");
}

// 5. 同一进程内删掉登记文件也不回退（进程内高水位）
static void test_local_no_regression_in_process() {
    std::cout << "[5] 登记文件被删后进程内不回退\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "late", 1005, TypeStatus::Deleted);

    LocalAllocator a(dir);
    Sz const first = a.allocate();
    CHECK_MSG(first == 1006, "首个分配应为 1006");

    // 模拟「分配的号没写成登记文件 / 文件被人删了」：再次分配不得回到 1006
    fs::remove(dir / "late.json");
    CHECK_MSG(a.allocate() == 1007, "文件删除后同一分配器不得重发 1006");
}

// 6. reserve(20) 连续、长度正确；之后 allocate 不与预约号段重叠
static void test_local_reserve() {
    std::cout << "[6] reserve 号段与后续 allocate 不重叠\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "player", 1001);

    LocalAllocator a(dir);
    std::vector<Sz> seg = a.reserve(20);
    CHECK_MSG(seg.size() == 20, "reserve(20) 应返回 20 个 ID");
    CHECK_MSG(!seg.empty() && seg.front() == 1002, "号段应从 1002 开始");
    CHECK_MSG(seg.size() == 20 && seg.back() - seg.front() + 1 == 20,
              "lastId - firstId + 1 应等于 20");

    bool contiguous = true;
    for (std::size_t i = 1; i < seg.size(); ++i) {
        if (seg[i] != seg[i - 1] + 1) contiguous = false;
    }
    CHECK_MSG(contiguous, "号段应连续递增");

    Sz const next = a.allocate();
    CHECK_MSG(next == 1022, "reserve 之后 allocate 应得 1022（1002+20）");
    CHECK_MSG(!seg.empty() && next > seg.back(), "allocate 结果不得落在已预约号段内");

    std::vector<Sz> seg2 = a.reserve(3);
    CHECK_MSG(seg2.size() == 3 && seg2.front() == 1023, "第二次 reserve 应紧接上一号段");
    CHECK_MSG(!seg2.empty() && !seg.empty() && seg2.front() > seg.back(),
              "两次 reserve 号段不得重叠");

    CHECK_MSG(a.reserve(0).empty(), "reserve(0) 应返回空号段");
}

// ============================== 服务分配器 ==============================

// 假传输：记录收到的请求，按预设返回
struct FakeTransport {
    std::vector<std::pair<std::string, std::string>> calls;  // (url, body)
    std::map<std::string, std::string> responses;            // path -> body
    std::string throwOnPath;                                 // 非空则该 path 抛网络错误

    HttpTransport fn() {
        return [this](std::string const& url, std::string const& body) -> std::string {
            calls.emplace_back(url, body);
            if (!throwOnPath.empty() && url.find(throwOnPath) != std::string::npos) {
                throw std::runtime_error("connect: connection refused");
            }
            for (auto const& kv : responses) {
                if (url.find(kv.first) != std::string::npos) return kv.second;
            }
            throw std::runtime_error("HTTP 500");
        };
    }
};

// 7. allocate：请求打到 /v1/ids/allocate，解析 typeId
static void test_service_allocate() {
    std::cout << "[7] 服务分配器 allocate 请求与解析\n";
    FakeTransport t;
    t.responses["/v1/ids/allocate"] = R"({"typeId": 1007})";

    ServiceAllocator a("http://127.0.0.1:7788", t.fn());
    CHECK_MSG(a.allocate() == 1007, "应解析出 typeId=1007");
    CHECK_MSG(t.calls.size() == 1, "应只发一次请求");
    CHECK_MSG(!t.calls.empty() && t.calls[0].first == "http://127.0.0.1:7788/v1/ids/allocate",
              "URL 应为 baseUrl + /v1/ids/allocate");
    CHECK_MSG(!t.calls.empty() && t.calls[0].second == "{}", "allocate 请求体应为 {}");

    // baseUrl 末尾带斜杠不应拼出 //v1
    FakeTransport t2;
    t2.responses["/v1/ids/allocate"] = R"({"typeId": 42})";
    ServiceAllocator a2("http://127.0.0.1:7788/", t2.fn());
    CHECK_MSG(a2.allocate() == 42, "带尾斜杠的 baseUrl 也应正常");
    CHECK_MSG(!t2.calls.empty() && t2.calls[0].first == "http://127.0.0.1:7788/v1/ids/allocate",
              "尾斜杠应被去掉，不得出现 //v1");
}

// 8. reserve：请求体带 count，解析 firstId/lastId
static void test_service_reserve() {
    std::cout << "[8] 服务分配器 reserve 请求与解析\n";
    FakeTransport t;
    t.responses["/v1/ids/reserve"] = R"({"firstId": 1008, "lastId": 1027})";

    ServiceAllocator a("http://127.0.0.1:7788", t.fn());
    std::vector<Sz> seg = a.reserve(20);

    CHECK_MSG(seg.size() == 20, "应返回 20 个 ID");
    CHECK_MSG(!seg.empty() && seg.front() == 1008, "号段应从 1008 开始");
    CHECK_MSG(seg.size() == 20 && seg.back() == 1027, "号段应到 1027 结束");
    CHECK_MSG(seg.size() == 20 && seg.back() - seg.front() + 1 == 20,
              "lastId - firstId + 1 应等于 20");
    CHECK_MSG(!t.calls.empty() && t.calls[0].first == "http://127.0.0.1:7788/v1/ids/reserve",
              "URL 应为 baseUrl + /v1/ids/reserve");
    // 请求体内容用 JSON 复查，不依赖 json 序列化的空白格式
    CHECK_MSG(!t.calls.empty() && t.calls[0].second.find("count") != std::string::npos,
              "请求体应包含 count 字段");
    CHECK_MSG(!t.calls.empty() && t.calls[0].second.find("20") != std::string::npos,
              "请求体应包含 count=20");

    CHECK_MSG(a.reserve(0).empty(), "reserve(0) 不应发请求");
    CHECK_MSG(t.calls.size() == 1, "reserve(0) 后请求数仍为 1");
}

// 9. 服务失败不得静默回退本地分配
static void test_service_no_silent_fallback() {
    std::cout << "[9] 服务不可用/响应异常时不得静默回退\n";

    // 9a 网络层失败：抛异常，而不是返回某个本地推算的 ID
    {
        FakeTransport t;
        t.throwOnPath = "/v1/ids/allocate";
        ServiceAllocator a("http://127.0.0.1:7788", t.fn());
        std::string msg = error_text([&] { (void)a.allocate(); });
        CHECK_MSG(!msg.empty(), "服务不可用时 allocate 应抛异常（不得静默回退本地）");
        CHECK_MSG(msg.find("不可用") != std::string::npos, "异常应明确说明分配服务不可用");
    }

    // 9b 服务返回错误体（无 typeId）：抛异常
    {
        FakeTransport t;
        t.responses["/v1/ids/allocate"] = R"({"error": "quota exceeded"})";
        ServiceAllocator a("http://127.0.0.1:7788", t.fn());
        CHECK_MSG(!error_text([&] { (void)a.allocate(); }).empty(),
                  "响应缺 typeId 时 allocate 应抛异常");
    }

    // 9c 响应不是 JSON：抛异常
    {
        FakeTransport t;
        t.responses["/v1/ids/allocate"] = "<html>502 Bad Gateway</html>";
        ServiceAllocator a("http://127.0.0.1:7788", t.fn());
        CHECK_MSG(!error_text([&] { (void)a.allocate(); }).empty(),
                  "响应非 JSON 时 allocate 应抛异常");
    }

    // 9d 号段长度与请求不符：抛异常，避免调用方误以为整段 ID 归自己
    {
        FakeTransport t;
        t.responses["/v1/ids/reserve"] = R"({"firstId": 1008, "lastId": 1012})";
        ServiceAllocator a("http://127.0.0.1:7788", t.fn());
        CHECK_MSG(!error_text([&] { (void)a.reserve(20); }).empty(),
                  "服务返回 5 个号却请求 20 个时应抛异常");
    }

    // 9e 传输函数为空：构造即失败
    expect_throw("传输函数为空应抛 std::invalid_argument",
                 [] { ServiceAllocator a("http://127.0.0.1:7788", HttpTransport{}); (void)a; },
                 __LINE__);
}

// 10. 高水位落盘（计划 §9.3 / T11）：换实例、删登记文件都不得重发
static void test_local_high_water_persisted() {
    std::cout << "[10] 高水位跨实例落盘\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "player", 1001);

    {
        LocalAllocator first(dir);
        CHECK_MSG(first.allocate() == 1002, "已有 1001 时应分配 1002");
    }
    CHECK_MSG(fs::exists(td.p / "ids.json"),
              "高水位应落盘到 types 的父目录（registry/ids.json）");

    // 新建实例 = 另一个进程：不得重发上一实例发过的 1002
    {
        LocalAllocator second(dir);
        CHECK_MSG(second.allocate() == 1003, "新实例不得重发已落盘的 1002");
    }

    // 登记文件全删（模拟删类型 / 未提交）：高水位仍在，不得回退到 1001
    fs::remove_all(dir);
    {
        LocalAllocator third(dir);
        CHECK_MSG(third.allocate() == 1004, "登记文件删光后仍不得回退（落盘高水位兜底）");
    }

    // 预约号段同样落盘，跨实例不重叠
    {
        LocalAllocator fourth(dir);
        std::vector<Sz> seg = fourth.reserve(3);
        CHECK_MSG(seg.size() == 3 && seg.front() == 1005, "预约应从落盘高水位之后开始");
    }
    {
        LocalAllocator fifth(dir);
        CHECK_MSG(fifth.allocate() == 1008, "已预约的 1005..1007 不得再发放");
    }

    // 高水位文件损坏时明确失败，不得静默当成「没分配过」而重发旧的号
    {
        std::ofstream f(td.p / "ids.json", std::ios::binary | std::ios::trunc);
        f << "{ not json ";
    }
    LocalAllocator broken(dir);
    std::string msg = error_text([&] { (void)broken.allocate(); });
    CHECK_MSG(!msg.empty(), "高水位文件损坏时 allocate 应抛异常（不得回退重发）");
    CHECK_MSG(msg.find("高水位") != std::string::npos, "异常应指出高水位文件损坏");
}

// 11. 起点取「登记表最大 typeId、落盘高水位、进程内高水位」三者最大值 + 1
//     规格来源：使用指南 §8「本地分配器的起点取三者最大值 + 1」。
static void test_local_start_point_is_max_of_three() {
    std::cout << "[11] 起点取登记表与落盘高水位的较大者\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "player", 1001);

    {
        LocalAllocator first(dir);
        CHECK_MSG(first.allocate() == 1002, "已有 1001 时首个分配应为 1002（并把高水位推到 1002）");
    }

    // 另一条分支合并进来，带着更大的 id：登记表最大 1050 > 落盘高水位 1002
    write_type(dir, "late", 1050);

    LocalAllocator second(dir);
    CHECK_MSG(second.allocate() == 1051, "登记表最大 1050 应压过落盘高水位 1002 → 分配 1051");
}

// 12. ids.json 内容不可用必须报错：静默当 0 会退回「登记表最大值 + 1」并重发已发出的号
//     规格来源：使用指南 §8「ids.json 损坏会直接抛异常，不会静默当成 0」；
//     计划 §6.2「服务重启不能重置计数器…不能从当前最大 ID 重新推算后直接回退」。
static void test_local_corrupt_high_water_content() {
    std::cout << "[12] ids.json 内容不可用必须报错\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "player", 1001);

    struct Case {
        char const* name;
        char const* text;
    };
    Case const cases[] = {
        {"根不是对象", "[1, 2, 3]"},
        {"highWater 是字符串", "{\"highWater\": \"1002\"}"},
        {"highWater 是负数", "{\"highWater\": -1}"},
        {"缺 highWater 字段", "{}"},
    };

    for (auto const& c : cases) {
        {
            std::ofstream f(td.p / "ids.json", std::ios::binary | std::ios::trunc);
            f << c.text;
        }
        LocalAllocator a(dir);
        std::string const msg = error_text([&] { (void)a.allocate(); });
        CHECK_MSG(!msg.empty(), std::string("ids.json 不可用（") + c.name + "）应抛异常，不得静默当 0 重发号");
        CHECK_MSG(msg.find("高水位") != std::string::npos,
                  std::string("异常应指出高水位文件问题（") + c.name + "），实际: " + msg);
        CHECK_MSG(read_text(td.p / "ids.json") == c.text,
                  std::string("报错时不得覆盖高水位文件（") + c.name + "）");
    }
}

// 13. reserve(0) 是空操作：不发号、不推进高水位
//     规格来源：allocator.hpp「reserve(count)…count == 0 返回空」；
//     计划 §9.3「next / reserve 调用后会留下已分配 ID」只针对真正分配出去的号。
static void test_local_reserve_zero_consumes_nothing() {
    std::cout << "[13] reserve(0) 不消耗号\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "player", 1001);

    LocalAllocator a(dir);
    CHECK_MSG(a.reserve(0).empty(), "reserve(0) 应返回空号段");
    CHECK_MSG(!fs::exists(td.p / "ids.json"), "reserve(0) 不应写出高水位文件（没有号被分配）");
    CHECK_MSG(a.allocate() == 1002, "reserve(0) 之后的 allocate 仍应从 1002 开始");
}

// 14. 进程内高水位兜底：同一次运行中即使落盘高水位与登记文件都被删，也不重发已发出的号
//     规格来源：allocator.hpp「起点取三者最大值 + 1」中的「进程内高水位」；
//     使用指南 §8「所以 allocator next 之后另一个进程不会重发同一个号」。
static void test_local_in_process_floor_after_deletions() {
    std::cout << "[14] 落盘与登记文件都被删后仍不重发\n";
    TempDir td;
    fs::path dir = td.p / "types";
    write_type(dir, "late", 1005, TypeStatus::Deleted);

    LocalAllocator a(dir);
    CHECK_MSG(a.allocate() == 1006, "墓碑 1005 存在时首个分配应为 1006");

    // 外部把落盘高水位删掉，同时把登记表也删光（模拟未提交 / 被 checkout 覆盖）
    fs::remove(td.p / "ids.json");
    fs::remove_all(dir);

    CHECK_MSG(a.allocate() == 1007, "同一实例内删除落盘高水位与登记文件后也不得重发 1006");
    CHECK_MSG(fs::exists(td.p / "ids.json"), "再次分配应重建高水位文件");
}

// 15. 高水位文件位置：typesDir 的父目录，不落在 typesDir 内部
//     规格来源：使用指南 §3「registry/ids.json 的位置是 typesDir 的父目录…改 typesDir 会跟着走」
//     + §8 表格「高水位落盘 registry/ids.json（typesDir 的父目录）」。
static void test_local_high_water_location() {
    std::cout << "[15] 高水位文件位置在 typesDir 的父目录\n";
    TempDir td;
    fs::path dir = td.p / "registry" / "types";   // 父目录 registry/
    write_type(dir, "player", 1001);

    {
        LocalAllocator a(dir);
        CHECK_MSG(a.allocate() == 1002, "已有 1001 时应分配 1002");
    }
    CHECK_MSG(fs::exists(td.p / "registry" / "ids.json"),
              "高水位应落在 typesDir 的父目录（registry/ids.json）");
    CHECK_MSG(!fs::exists(dir / "ids.json"),
              "高水位不得落在 typesDir 内部（否则会被当成一条登记文件扫描）");

    // 跨实例仍然从落盘值继续
    {
        LocalAllocator b(dir);
        CHECK_MSG(b.allocate() == 1003, "新实例应接着落盘高水位分配 1003");
    }
}

int main() {
    std::cout << "===== T2 ID 分配器测试 =====\n";
    test_local_empty_registry();
    test_local_after_existing();
    test_local_tombstone_counted();
    test_local_hole_not_filled();
    test_local_no_regression_in_process();
    test_local_reserve();
    test_service_allocate();
    test_service_reserve();
    test_service_no_silent_fallback();
    test_local_high_water_persisted();
    test_local_start_point_is_max_of_three();
    test_local_corrupt_high_water_content();
    test_local_reserve_zero_consumes_nothing();
    test_local_in_process_floor_after_deletions();
    test_local_high_water_location();

    std::cout << "===== " << (g_failed == 0 ? "全部通过" : "存在失败") << "：共 "
              << g_checks << " 项检查，失败 " << g_failed << " 项 =====\n";
    return g_failed == 0 ? 0 : 1;
}
