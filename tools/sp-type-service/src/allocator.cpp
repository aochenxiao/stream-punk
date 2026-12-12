// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    T7 ID 分配核心实现（计划 §6.2 服务端）

    并发模型：
        allocate / reserve 全程持有一把 std::mutex，读高水位、写日志、推进高水位
        在一个临界区内完成，因此并发请求不会拿到同一个 ID。
        shortcut: 单进程假设（一把进程内锁）；多实例部署需换 DB/etcd 行锁

    顺序保证：
        先写日志并 fflush + fsync/_commit，成功后才推进内存高水位。
        写失败直接抛异常（调用方拿到 5xx），该号不会被发出，也不会重复。

    持久化格式（每行一条 JSON）：
        {"op":"allocate","typeId":1007}
        {"op":"reserve","firstId":1008,"lastId":1027}
        高水位由日志重放得出，不再单独维护计数器文件：
        少一份可能和日志不同步的真源。
*/

#include "sp_type_service/allocator.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace sp_type_service {
namespace {

// 把缓冲刷到磁盘。分配记录很小，每条都同步落盘，换来「重启不回退」的强保证。
void flush_durable(std::FILE* f) {
    if (std::fflush(f) != 0) throw std::runtime_error("分配日志 flush 失败");
#ifdef _WIN32
    if (_commit(_fileno(f)) != 0) throw std::runtime_error("分配日志 fsync 失败");
#else
    if (::fsync(::fileno(f)) != 0) throw std::runtime_error("分配日志 fsync 失败");
#endif
}

std::FILE* open_append(fs::path const& p) {
#ifdef _WIN32
    return ::_wfopen(p.wstring().c_str(), L"ab");
#else
    return std::fopen(p.string().c_str(), "ab");
#endif
}

// 从一条日志记录里取出它占用的最大 typeId；无法识别返回 0。
Sz record_max_id(sp::JsonVal const& rec) {
    auto id_of = [&](char const* field) -> Sz {
        sp::JsonVal const& v = rec[field];
        if (v.type == sp::JsonVal::Uint && v.uVal <= std::numeric_limits<Sz>::max()) {
            return static_cast<Sz>(v.uVal);
        }
        if (v.type == sp::JsonVal::Int && v.iVal > 0 && v.iVal <= std::numeric_limits<Sz>::max()) {
            return static_cast<Sz>(v.iVal);
        }
        return 0;
    };
    return std::max(id_of("typeId"), id_of("lastId"));
}

} // namespace

IdStore::IdStore(fs::path data_dir, Sz first_id)
    : dir_(std::move(data_dir)), log_path_(dir_ / "ids.log"), first_id_(first_id) {
    std::error_code ec;
    fs::create_directories(dir_, ec);
    if (ec) {
        throw std::runtime_error("创建分配数据目录失败: " + dir_.string() + " (" + ec.message() + ")");
    }

    // 重放日志求已记录的最大分配值 —— 「重启不回退」的唯一依据。
    std::ifstream in(log_path_);
    std::string   line;
    std::size_t   line_no = 0;
    while (std::getline(in, line)) {
        ++line_no;
        if (line.empty() || line == "\r") continue;
        try {
            high_ = std::max(high_, record_max_id(sp::JsonVal::parse(line)));
        } catch (std::exception const&) {
            // 进程崩溃可能留下半行；容忍它并告警，其余记录照常生效。
            std::cerr << "[sp-type-service] 忽略无法解析的日志行 " << line_no << "\n";
        }
    }

    next_ = (high_ == 0) ? first_id_ : static_cast<Sz>(high_ + 1);

    log_ = open_append(log_path_);
    if (!log_) throw std::runtime_error("打开分配日志失败: " + log_path_.string());

    // 上次崩溃可能留下没有换行的半行：先补一个换行，
    // 否则后续记录会拼进坏行，让所有新分配一起失效。
    {
        std::ifstream tail(log_path_, std::ios::binary);
        tail.seekg(0, std::ios::end);
        if (tail.tellg() > 0) {
            tail.seekg(-1, std::ios::end);
            char last = '\n';
            tail.read(&last, 1);
            if (last != '\n') {
                std::fputc('\n', log_);
                flush_durable(log_);
            }
        }
    }

    std::cerr << "[sp-type-service] 数据目录 " << dir_.string() << "，下一个 typeId " << next_
              << "（已记录最大 " << high_ << "）\n";
}

IdStore::~IdStore() {
    if (log_) {
        std::fclose(log_);
        log_ = nullptr;
    }
}

void IdStore::append_locked(std::string const& line) {
    if (std::fwrite(line.data(), 1, line.size(), log_) != line.size()) {
        throw std::runtime_error("写分配日志失败: " + log_path_.string());
    }
    if (std::fputc('\n', log_) == EOF) throw std::runtime_error("写分配日志失败: " + log_path_.string());
    flush_durable(log_);
}

Sz IdStore::allocate() {
    std::lock_guard<std::mutex> lock(mu_);
    if (high_ == std::numeric_limits<Sz>::max()) {
        throw std::runtime_error("typeId 已用尽（u32 上限）");
    }

    Sz const    id = next_;
    sp::JsonVal rec;
    rec["op"]     = "allocate";
    rec["typeId"] = id;
    append_locked(rec.dump());  // 先落盘：写失败则不发出该号，避免「发出去却没记录」

    next_ = static_cast<Sz>(id + 1);
    high_ = id;
    return id;
}

std::pair<Sz, Sz> IdStore::reserve(std::size_t count) {
    if (count == 0) throw std::invalid_argument("reserve: count 必须 ≥ 1");

    std::lock_guard<std::mutex> lock(mu_);
    // 号段必须整体落在 u32 内，否则 lastId 会回绕，调用方拿到负长度
    std::size_t const remaining =
        static_cast<std::size_t>(std::numeric_limits<Sz>::max() - next_) + 1;
    if (count > remaining) {
        throw std::invalid_argument("reserve: count 超出 typeId 剩余空间（剩 " +
                                    std::to_string(remaining) + " 个）");
    }

    Sz const    first = next_;
    Sz const    last  = static_cast<Sz>(first + count - 1);
    sp::JsonVal rec;
    rec["op"]      = "reserve";
    rec["firstId"] = first;
    rec["lastId"]  = last;
    append_locked(rec.dump());

    next_ = static_cast<Sz>(last + 1);
    high_ = last;
    return {first, last};
}

Sz IdStore::high_water() const {
    std::lock_guard<std::mutex> lock(mu_);
    return high_;
}

} // namespace sp_type_service
