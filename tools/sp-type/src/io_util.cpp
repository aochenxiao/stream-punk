// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    T-13 落盘可靠性原语实现：原子替换写 + 跨进程排他锁。

    平台差异只在两处：
      - 替换目标：Windows 用 MoveFileEx(MOVEFILE_REPLACE_EXISTING)（std::filesystem::rename
        在 Windows 上目标已存在时会失败，不能用来覆盖）；POSIX 用 rename（原子替换）。
      - 锁：Windows 用 CreateFileW + LockFileEx（锁 1 字节，独占）；POSIX 用 open + flock。

    日志：只在 SP_TYPE_DEBUG=1 时输出，避免改变既有命令的 stderr（T-10 的契约）。

    承诺边界：单机多进程可靠；跨主机共享写（SMB/NFS）不承诺。
*/

#include "sp_type/io_util.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace sp_type {
namespace {

namespace js = sp;

// 锁等待轮询间隔（任务书 §2.1：50ms）
constexpr std::uint32_t kLockPollMs = 50;

bool debug_enabled() {
    static bool const on = [] {
        char const* v = std::getenv("SP_TYPE_DEBUG");
        return v != nullptr && v[0] != '\0' && std::string(v) != "0";
    }();
    return on;
}

void debug_log(std::string const& msg) {
    if (!debug_enabled()) return;
    std::cerr << "[sp-type:io] " << msg << "\n";
}

// 临时文件：<目标文件名>.tmp（扩展名必须不是 .json，避免被登记表扫描拾取）
fs::path temp_path_for(fs::path const& target) {
    fs::path name = target.filename();
    name += ".tmp";
    return target.parent_path() / name;
}

void remove_quiet(fs::path const& p) noexcept {
    std::error_code ec;
    fs::remove(p, ec);
}

} // namespace

// ============================ 原子写 ============================

void atomic_write_file(fs::path const& path, std::string const& content, AtomicVerify verify) {
    fs::path const tmp = temp_path_for(path);

    // 统一失败出口：删掉临时文件，抛可重试错误。目标文件一律保持原内容。
    auto const fail = [&](std::string const& why) {
        remove_quiet(tmp);
        debug_log("原子写失败: " + path.string() + " — " + why);
        throw RegistryError(ErrorCode::IoRetryable,
                            "原子写失败（可重试）: " + path.string() + " — " + why +
                                "；目标文件保持原内容，稍后重试");
    };

    std::error_code ec;
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path(), ec);
        if (ec) fail("创建目录失败: " + ec.message());
    }

    // 上一次被强杀可能留下临时文件：先清掉，保证本次写入从干净状态开始。
    // （每次写同一路径时都会走到这里，因此 .tmp 残留不会累积。）
    remove_quiet(tmp);

    // ---- 1) 写临时文件，并检查 flush / close ----
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) fail("无法创建临时文件: " + tmp.string());
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        if (!out) {
            // close 前先记录失败；随后丢弃这个半截临时文件
            out.close();
            fail("写入临时文件失败（flush 后流状态异常）: " + tmp.string());
        }
        out.close();
        if (!out) fail("关闭临时文件失败（数据可能未落盘）: " + tmp.string());
    }

    // ---- 2) 回读自检 ----
    std::string back;
    {
        std::ifstream in(tmp, std::ios::binary);
        if (!in) fail("回读临时文件失败: " + tmp.string());
        std::ostringstream ss;
        ss << in.rdbuf();
        if (in.bad()) fail("回读临时文件失败（读取出错）: " + tmp.string());
        back = ss.str();
    }

    if (verify == AtomicVerify::ExactBytes && back != content) {
        fail("回读内容与期望字节不一致（长度 " + std::to_string(back.size()) + " vs " +
             std::to_string(content.size()) + "）");
    }
    if (verify == AtomicVerify::JsonParse) {
        try {
            (void)js::JsonVal::parse(back);
        } catch (std::exception const& e) {
            fail(std::string("回读 JSON 解析失败: ") + e.what());
        }
    }

    // ---- 3) 原子替换目标 ----
#ifdef _WIN32
    if (!MoveFileExW(tmp.wstring().c_str(), path.wstring().c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DWORD const err = GetLastError();
        fail("替换目标文件失败（MoveFileEx 错误 " + std::to_string(err) +
             "，目标可能被其它进程占用）");
    }
#else
    if (::rename(tmp.c_str(), path.c_str()) != 0) {
        int const err = errno;
        fail(std::string("替换目标文件失败（rename: ") + std::strerror(err) + "）");
    }
#endif

    debug_log("原子写完成: " + path.string() + "（" + std::to_string(content.size()) + " 字节）");
}

// ============================ 文件锁 ============================

FileLock::FileLock(fs::path const& lockFile, std::uint32_t timeoutMs) : path_(lockFile) {
    std::error_code ec;
    if (lockFile.has_parent_path()) {
        fs::create_directories(lockFile.parent_path(), ec);
        if (ec) {
            throw RegistryError(ErrorCode::IoError, "创建锁目录失败: " +
                                                        lockFile.parent_path().string() + " (" +
                                                        ec.message() + ")");
        }
    }

    auto const deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    for (;;) {
        if (try_acquire()) {
            debug_log("已获取文件锁: " + path_.string());
            return;
        }
        if (std::chrono::steady_clock::now() >= deadline) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(kLockPollMs));
    }

    release();
    throw RegistryError(ErrorCode::LockTimeout,
                        "等待文件锁超时（已等待 " + std::to_string(timeoutMs) + " ms）: " +
                            lockFile.string() + "；另一进程可能正在写登记表，稍后重试");
}

FileLock::~FileLock() { release(); }

bool FileLock::try_acquire() {
#ifdef _WIN32
    if (handle_ == nullptr) {
        // 共享读+写：让多个进程都能打开同一个锁文件，互斥由 LockFileEx 提供。
        // 不共享删除：锁文件只创建不删除，避免「删掉再建」产生的双锁竞态。
        HANDLE h = CreateFileW(path_.wstring().c_str(), GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            throw RegistryError(ErrorCode::IoError,
                                "无法打开锁文件: " + path_.string() + "（Windows 错误 " +
                                    std::to_string(GetLastError()) + "）");
        }
        handle_ = h;
    }

    OVERLAPPED ov{};
    if (LockFileEx(static_cast<HANDLE>(handle_),
                   LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &ov)) {
        return true;
    }

    DWORD const err = GetLastError();
    if (err == ERROR_LOCK_VIOLATION || err == ERROR_SHARING_VIOLATION) return false;  // 别人持有
    // 其它错误（句柄失效、权限、文件系统不支持）明确报出，不静默当成「忙」
    throw RegistryError(ErrorCode::IoError, "获取文件锁失败: " + path_.string() +
                                                "（Windows 错误 " + std::to_string(err) + "）");
#else
    if (fd_ < 0) {
        int fd = ::open(path_.c_str(), O_CREAT | O_RDWR, 0666);
        if (fd < 0) {
            throw RegistryError(ErrorCode::IoError, "无法打开锁文件: " + path_.string() + "（" +
                                                        std::strerror(errno) + "）");
        }
        fd_ = fd;
    }

    if (::flock(fd_, LOCK_EX | LOCK_NB) == 0) return true;
    if (errno == EWOULDBLOCK || errno == EAGAIN) return false;  // 别人持有
    throw RegistryError(ErrorCode::IoError, "获取文件锁失败: " + path_.string() + "（" +
                                                std::strerror(errno) + "）");
#endif
}

void FileLock::release() noexcept {
#ifdef _WIN32
    if (handle_ != nullptr) {
        OVERLAPPED ov{};
        UnlockFileEx(static_cast<HANDLE>(handle_), 0, 1, 0, &ov);
        CloseHandle(static_cast<HANDLE>(handle_));
        handle_ = nullptr;
    }
#else
    if (fd_ >= 0) {
        ::flock(fd_, LOCK_UN);
        ::close(fd_);
        fd_ = -1;
    }
#endif
}

} // namespace sp_type