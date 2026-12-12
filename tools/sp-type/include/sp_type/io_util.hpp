// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type 落盘可靠性原语（T-13）：原子替换写 + 跨进程排他锁

    ============================ 为什么需要 ============================

    T-13 之前，五处落盘都是「直接以 trunc 打开目标文件再写」：
        core.cpp（config.json）/ registry.cpp（登记文件）/ version_store.cpp（版本快照）
        / allocator_local.cpp（ids.json）/ generator.cpp（generated/ 产物）

    这条路径有三个真源损坏风险：
      1. 写一半就崩（断电 / 被杀 / 磁盘满）→ 目标文件变成半截 JSON，读都读不进来；
      2. 流错误只在部分位置检查 → 可能出现「打印已写入但数据没落盘」；
      3. 两个进程同时「读-改-写」ids.json / 登记表 → 撞号或互相覆盖。

    本模块只提供两个原语，规则判断仍然留在各模块：

      atomic_write_file  同目录临时文件 → 写入 → flush/close 检查 → 回读自检 → rename 覆盖。
                         任何一步失败都删除临时文件、保留原文件，抛 IoRetryable。
      FileLock           本地文件上的跨进程排他锁（Windows: LockFileEx；POSIX: flock）。

    ============================ 承诺边界 ============================

    **单机多进程可靠；跨主机共享写不承诺（UNKNOWN）。**
    锁依赖本地文件系统的锁语义（SMB / NFS 上的 LockFileEx / flock 行为不在本模块保证范围内）。
    原子替换依赖同目录 rename 的原子性：临时文件必须与目标同目录，否则退化为拷贝。

    ============================ 临时文件命名 ============================

    临时文件固定为「目标文件名 + .tmp」（如 player.json.tmp）。
    扩展名必须是 .tmp 而不是 .json：登记表扫描只认 *.json，否则半个临时文件会被当成一条记录。
    强杀进程可能留下 .tmp；下一次写同一路径时先删除它再重写（本模块负责），
    因此残留不会累积，也不会被任何读取路径拾取。
*/

#include "sp_type/registry.hpp"   // fs / RegistryError / ErrorCode

#include <cstdint>
#include <string>

namespace sp_type {

/*
    回读自检方式。
      None        不校验（仅用于调用方已自行保证内容的场合）
      JsonParse   回读内容必须是合法 JSON（registry/config/ids/快照 用）
      ExactBytes  回读内容必须与写入字节逐字相同（generated/ 产物用）
*/
enum class AtomicVerify { None, JsonParse, ExactBytes };

/*
    原子替换写。

    实现顺序：创建父目录（ec 检查）→ 删除旧临时文件 → 写临时文件 → flush →
    close 后检查流状态 → 回读临时文件并按 verify 自检 → rename 覆盖目标。

    失败语义（关键）：
      - 任何一步失败都会删除临时文件，**目标文件保持原内容**；
      - 抛出 RegistryError(ErrorCode::IoRetryable)，消息含「可重试」，调用方可以重试；
      - 绝不出现「部分写」的目标文件：可见内容要么是旧的，要么是新的完整内容。

    rename 覆盖在 Windows 上用 MoveFileEx(MOVEFILE_REPLACE_EXISTING)；
    目标被别的进程占用（不允许删除共享）时 move 失败 → IoRetryable + 原文件完好。
*/
void atomic_write_file(fs::path const& path,
                       std::string const& content,
                       AtomicVerify verify = AtomicVerify::None);

/*
    跨进程排他锁（本地文件）。

    物理路径统一为 <root>/registry/.lock（见 WorkspacePaths::lockFile）：
      - 构造即获取（50ms 轮询，超时抛 RegistryError(LockTimeout)，消息含锁路径与等待毫秒数）；
      - 析构释放并关闭句柄；
      - 锁文件只创建、不删除（删除会让两个进程各自持有一把「同名但不同 inode」的锁）。

    不可拷贝/移动：锁的持有期必须与对象生命周期一一对应。

    职责划分：**CoreApi 自身不隐式加锁**（避免 GUI 调 Core 时与 CLI 层双重加锁），
    由前端在「写命令」入口持有到命令结束；未来 GUI 的写路径必须同样持有这把锁。
*/
class FileLock {
public:
    explicit FileLock(fs::path const& lockFile, std::uint32_t timeoutMs = 5000);
    ~FileLock();

    FileLock(FileLock const&) = delete;
    FileLock& operator=(FileLock const&) = delete;
    FileLock(FileLock&&) = delete;
    FileLock& operator=(FileLock&&) = delete;

private:
    // 尝试立即获取一次；忙返回 false，其它失败抛 IoError。
    bool try_acquire();
    // 释放并关闭（幂等，析构与构造失败路径共用）。
    void release() noexcept;

    fs::path path_;
#ifdef _WIN32
    void* handle_ = nullptr;   // HANDLE；用 void* 避免在头文件里泄漏 <windows.h>
#else
    int fd_ = -1;
#endif
};

} // namespace sp_type