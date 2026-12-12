// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    T7 可选 ID 分配服务 —— 分配核心（计划 §6.2 服务端）

    只做一件事：原子地发出唯一 typeId，并把每次分配落到追加日志。
    不保存类型定义、不做代码生成 —— 类型文件的真源仍然是 Git 里的登记表。

    持久化：<data_dir>/ids.log，一行一条 JSON（op=allocate / op=reserve）。
    启动时重放求最大值，所以重启后从「已记录的最大分配值」继续，
    而不是从磁盘上现有类型文件的最大 typeId 重新推算：
    预约但还没落成类型文件的号段、以及调用方 Git 提交失败留下的空号都不会回退。

    shortcut: 单进程假设 + 进程内 mutex，多实例部署前需换成 DB 行锁或 etcd，
              否则两个进程各自重放日志会发出重复 ID
*/

#include "sp_type/allocator.hpp"

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>
#include <utility>

namespace sp_type_service {

namespace fs = std::filesystem;

// typeId 宽度与 T1/T2 保持一致（u32，来自 sp_type::Sz）。
using sp_type::Sz;

class IdStore {
public:
    // data_dir 不存在时创建。first_id 只在日志为空时生效（默认 1001，与计划 §5 一致）。
    explicit IdStore(fs::path data_dir, Sz first_id = sp_type::kFirstTypeId);
    ~IdStore();

    IdStore(IdStore const&) = delete;
    IdStore& operator=(IdStore const&) = delete;

    // 发一个新 typeId 并落盘。写日志失败抛 std::runtime_error（此时不发出该号）。
    Sz allocate();

    // 预约 count 个连续 typeId，返回 {firstId, lastId}。
    // count == 0 或号段超出 u32 抛 std::invalid_argument。
    std::pair<Sz, Sz> reserve(std::size_t count);

    // 已记录的最大分配值；日志为空时返回 0。仅用于测试与诊断。
    Sz high_water() const;

private:
    // 追加一条记录并强制落盘；失败抛 std::runtime_error。调用方必须已持有 mu_。
    void append_locked(std::string const& line);

    fs::path     dir_;
    fs::path     log_path_;
    Sz           first_id_;
    Sz           next_ = 0;  // 下一个可发的号
    Sz           high_ = 0;  // 已发过的最大值，0 表示还没发过
    mutable std::mutex mu_;
    std::FILE*   log_ = nullptr;
};

} // namespace sp_type_service
