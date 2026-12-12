// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-13：原子写 + 跨进程写锁的单元测试
//
// 覆盖任务书 §4 的规格：
//   1. 原子写成功：内容正确、目录无 .tmp 残留
//   2. JsonParse 自检失败（写入非法 JSON）：抛 IoRetryable、原文件字节不变、无临时残留
//   3. ExactBytes 校验一致（非 JSON 的生成物也能原子落盘）
//   4. rename 失败（Windows：目标被只共享读的句柄占用）：抛 IoRetryable、原文件完好、无临时残留
//   5. FileLock：取得后第二次构造在短超时内抛 LockTimeout；析构后可再次取得
//   6. 锁文件只创建不删除（删除会引入竞态）
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（沿用 sp-type 既有测试做法）。
// 只使用 io_util / registry / error_code 的公开 API。

#include "sp_type/error_code.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/io_util.hpp"
#include "sp_type/registry.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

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

// ============================== 临时目录 ==============================

struct TempDir {
    fs::path p;

    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() /
            ("sp-type-atomic-" + std::to_string(std::random_device{}()) + "-" +
             std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
};

static std::string read_all(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static void write_all(fs::path const& p, std::string const& s) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << s;
    out.flush();
}

static bool path_exists(fs::path const& p) {
    std::error_code ec;
    return fs::exists(p, ec);
}

// 与实现约定的临时文件名：<文件名>.tmp（扩展名必须不是 .json）
static fs::path tmp_of(fs::path const& target) {
    fs::path name = target.filename();
    name += ".tmp";
    return target.parent_path() / name;
}

// ============================== 用例 ==============================

// 1) 原子写成功：内容正确、父目录自动创建、无 .tmp 残留
static void test_atomic_write_success() {
    TempDir d;
    fs::path const    target = d.p / "registry" / "config.json";
    std::string const text   = "{\n  \"allocator\": \"local\"\n}\n";

    atomic_write_file(target, text, AtomicVerify::JsonParse);

    CHECK_MSG(path_exists(target), "目标文件应已创建");
    CHECK_MSG(read_all(target) == text, "目标内容应与写入内容一致");
    CHECK_MSG(!path_exists(tmp_of(target)), "成功后不应留下 .tmp");
}

// 2) JsonParse 自检失败：抛 IoRetryable、原文件字节不变、无临时残留
static void test_json_verify_failure_keeps_original() {
    TempDir d;
    fs::path const    target   = d.p / "types" / "player.json";
    std::string const original = "{\n  \"key\": \"player\"\n}\n";
    write_all(target, original);

    bool      threw = false;
    ErrorCode code  = ErrorCode::Ok;
    try {
        atomic_write_file(target, "{\"key\": ", AtomicVerify::JsonParse);  // 非法 JSON
    } catch (RegistryError const& e) {
        threw = true;
        code  = e.code();
    }

    CHECK_MSG(threw, "非法 JSON 应使自检失败并抛错");
    CHECK_MSG(code == ErrorCode::IoRetryable, "失败码应为 IoRetryable（可重试）");
    CHECK_MSG(read_all(target) == original, "原文件必须逐字节保持不变");
    CHECK_MSG(!path_exists(tmp_of(target)), "失败后不应留下 .tmp");
}

// 3) ExactBytes：非 JSON 内容按字节校验并原子替换
static void test_exact_bytes() {
    TempDir d;
    fs::path const    target = d.p / "generated" / "registry.gen.hpp";
    std::string const text   = "#pragma once\n// generated\n";

    atomic_write_file(target, text, AtomicVerify::ExactBytes);

    CHECK(read_all(target) == text);
    CHECK(!path_exists(tmp_of(target)));

    // 覆盖写（目标已存在）同样必须原子替换：内容更新、无残留
    std::string const second = "#pragma once\n// regenerated\n";
    atomic_write_file(target, second, AtomicVerify::ExactBytes);
    CHECK(read_all(target) == second);
    CHECK(!path_exists(tmp_of(target)));
}

// 4) rename 失败模拟：目标被占用（Windows 不给删除共享）→ IoRetryable + 原文件完好
static void test_rename_failure_keeps_original() {
    TempDir d;
    fs::path const    target   = d.p / "registry" / "ids.json";
    std::string const original = "{\n  \"highWater\": 1001\n}\n";
    write_all(target, original);

#ifdef _WIN32
    // 只共享读：任何删除/替换该文件的请求都会被拒绝（ERROR_SHARING_VIOLATION）
    HANDLE h = CreateFileW(target.wstring().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK_MSG(h != INVALID_HANDLE_VALUE, "测试前置：应能打开目标文件");

    bool      threw = false;
    ErrorCode code  = ErrorCode::Ok;
    try {
        atomic_write_file(target, "{\n  \"highWater\": 1002\n}\n", AtomicVerify::JsonParse);
    } catch (RegistryError const& e) {
        threw = true;
        code  = e.code();
    }

    CHECK_MSG(threw, "目标被占用时 rename 应失败并抛错");
    CHECK_MSG(code == ErrorCode::IoRetryable, "rename 失败的码应为 IoRetryable");
    CHECK_MSG(read_all(target) == original, "rename 失败后原文件必须完好");
    CHECK_MSG(!path_exists(tmp_of(target)), "rename 失败后不应留下 .tmp");

    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
#else
    // POSIX 的 rename 会替换已打开的文件，无法用同样手法制造失败；
    // 该路径由 Windows 构建覆盖。
    std::cout << "  [skip] rename 失败模拟仅 Windows 实现\n";
#endif
}

// 5) FileLock：同进程第二个锁在短超时内 LockTimeout；析构后可再次取得
static void test_file_lock_timeout_and_release() {
    TempDir d;
    fs::path const lockFile = d.p / "registry" / ".lock";

    {
        FileLock held(lockFile, 1000);

        auto const begin = std::chrono::steady_clock::now();
        bool       threw = false;
        ErrorCode  code  = ErrorCode::Ok;
        try {
            FileLock second(lockFile, 300);  // 同进程另一句柄：必须等不到
        } catch (RegistryError const& e) {
            threw = true;
            code  = e.code();
        }
        auto const elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - begin)
                                 .count();

        CHECK_MSG(threw, "锁被占用时应超时抛错");
        CHECK_MSG(code == ErrorCode::LockTimeout, "超时码应为 LockTimeout");
        CHECK_MSG(elapsed >= 250, "应至少等待到超时时间附近才放弃");
        CHECK_MSG(path_exists(lockFile), "锁文件只创建不删除");
    }

    // 析构释放后，同一路径必须能再次取得
    bool acquired = false;
    try {
        FileLock again(lockFile, 1000);
        acquired = true;
    } catch (std::exception const&) {
        acquired = false;
    }
    CHECK_MSG(acquired, "前一个锁析构后应能再次取得");
}

int main() {
    struct Case {
        char const* name;
        void (*fn)();
    } cases[] = {
        {"原子写成功（无 .tmp 残留）", test_atomic_write_success},
        {"JsonParse 自检失败保留原文件", test_json_verify_failure_keeps_original},
        {"ExactBytes 校验与覆盖写", test_exact_bytes},
        {"rename 失败保留原文件", test_rename_failure_keeps_original},
        {"FileLock 超时与释放", test_file_lock_timeout_and_release},
    };

    for (auto const& c : cases) {
        std::cout << "[ RUN      ] " << c.name << "\n";
        c.fn();
        std::cout << "[       OK ] " << c.name << "\n";
    }

    std::cout << "checks=" << g_checks << " failed=" << g_failed << "\n";
    if (g_failed != 0) {
        std::cout << "RESULT: FAILED\n";
        return 1;
    }
    std::cout << "RESULT: PASSED\n";
    return 0;
}
