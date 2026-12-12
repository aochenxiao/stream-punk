// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type ID 分配器（T2，计划 §6 / §11 Task 2）

    两种实现共用 IdAllocator 接口：
        LocalAllocator    单用户 / 单 Agent，顺序执行，扫登记表取最大值加一
        ServiceAllocator  多人 / 多 Agent 并发，由分配服务保证唯一

    「typeId 永不复用」是硬约束，因此两条路线的失败都用异常报出：
    服务不可用时绝不静默降级为本地分配 —— 那会让两个离线分支拿到同一个 ID，
    而登记表校验要等到 CI 才发现冲突。
*/

#include "sp_type/registry.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sp_type {

// typeId 的宽度：与 TypeRecord::typeId 及 sp::Sz 一致（u32）。
using Sz = std::uint32_t;

// 空登记表（连墓碑都没有）时的首个 typeId，与计划 §5 的 player.json 示例一致。
inline constexpr Sz kFirstTypeId = 1001;

/*
    分配器接口。

    失败一律抛 std::runtime_error（消息带分配器名与原因），与 registry.hpp 中
    load_type_file / save 的失败风格一致。不用「返回 0 表示失败」那种约定：
    typeId 0 本身不是合法身份，靠返回值区分容易漏判。
*/
class IdAllocator {
public:
    virtual ~IdAllocator() = default;

    // 申请一个新 typeId。
    virtual Sz allocate() = 0;

    // 预约 count 个连续 typeId，返回升序号段（大小 == count）。count == 0 返回空。
    virtual std::vector<Sz> reserve(std::size_t count) = 0;
};

/*
    本地分配器（计划 §6.1 / §9.3）。

    每次分配都重扫 typesDir 下全部 *.json，取 max(typeId) + 1；
    status=deleted 的墓碑同样参与计算，所以删掉活动类型不会让 ID 回退。

    高水位落盘（计划 §9.3：next / reserve 调用后留下已分配的 ID）：
    已分配的最大 ID 记在 <typesDir 的父目录>/ids.json —— 默认即 registry/ids.json，
    随登记表一起进 Git。起点取「登记表最大 typeId、落盘高水位、进程内高水位」三者
    的最大值 + 1，所以 allocator next 之后另一个进程不会重发同一个号。
    只存这一份真源（不另存计数器），文件缺失按首次运行处理。

    // shortcut: 落盘不加文件锁，两个进程同时分配仍可能撞号；
    //           并发场景请改用 ServiceAllocator（计划 §6.2）
*/
class LocalAllocator final : public IdAllocator {
public:
    // firstId 为登记表为空时发出的第一个 typeId。
    explicit LocalAllocator(fs::path typesDir, Sz firstId = kFirstTypeId);

    Sz allocate() override;
    std::vector<Sz> reserve(std::size_t count) override;

    /*
        T-31：预测接下来 count 个 typeId（与 take_first 共用同一套计算），
        **不写 ids.json、不推进进程内高水位**。count == 0 返回空。
        dry-run（allocator next/reserve、add）用它报告「将会分配什么」。
    */
    std::vector<Sz> peek_next(std::size_t count) const;

    /*
        T-13：只读探测高水位文件（check 的「高水位回退」提示用）。

        不构造分配器、不分配、不改动任何文件；文件不存在返回 0；内容损坏抛异常。
        解析规则与 read_high_water 同一份实现（read_high_water_file），避免规则分叉。
        参数是 ids.json 的完整路径（WorkspacePaths::idsFile），不是 typesDir。
    */
    static Sz peek_high_water(fs::path const& idsFile);

private:
    // 返回号段首号，并把高水位推进 count（count >= 1）。
    Sz take_first(std::size_t count);

    // 已分配的最大 typeId；文件缺失返回 0。文件损坏直接抛异常：静默当成 0
    // 会退回「登记表最大值 + 1」，把已经发出去的号重发一遍。
    Sz read_high_water() const;

    // 覆盖写高水位。分配时先落盘再返回号，写失败就不发这个号。
    void write_high_water(Sz high) const;

    fs::path dir_;
    fs::path idsFile_;   // 落盘高水位：<typesDir 父目录>/ids.json
    Sz       firstId_;
    Sz       next_ = 0;  // 进程内高水位；0 表示尚未分配
};

/*
    服务分配器（计划 §6.2）—— 只做客户端。
    服务端见 T7（tools/sp-type-service/）。

    传输函数可注入，这样测试不联网就能验证请求体与响应解析：
        std::string transport(std::string const& url, std::string const& body);
    约定：发出一个 POST，返回成功响应的正文；网络错误或非 2xx 抛异常。

    接口契约（计划 §6.2）：
        POST /v1/ids/allocate  -> {"typeId": N}
        POST /v1/ids/reserve   -> {"firstId": A, "lastId": B}
*/
using HttpTransport = std::function<std::string(std::string const& url, std::string const& body)>;

class ServiceAllocator final : public IdAllocator {
public:
    // baseUrl 例如 "http://127.0.0.1:7788"；transport 为空抛 std::invalid_argument。
    ServiceAllocator(std::string baseUrl, HttpTransport transport);

    Sz allocate() override;
    std::vector<Sz> reserve(std::size_t count) override;

private:
    // 拼接 URL 并调用注入的传输函数；失败包装成带 URL 的异常，绝不回退本地分配。
    std::string post(std::string const& path, std::string const& body);

    std::string   baseUrl_;
    HttpTransport transport_;
};

} // namespace sp_type
