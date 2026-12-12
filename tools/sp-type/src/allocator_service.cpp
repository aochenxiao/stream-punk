// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    服务 ID 分配器实现（T2，计划 §6.2）—— 客户端侧

    网络不写死：真正的 HTTP 由注入的 HttpTransport 完成，本文件只负责
    拼 URL、发请求、校验响应。测试用假传输即可离线验证请求体与解析。

    JSON 复用项目已有的 sp::JsonVal（include/stream-punk/StreamPunkJson.hpp），
    与 registry.cpp 一致，不引入第三方依赖。
*/

#include "sp_type/allocator.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace sp_type {
namespace {

namespace js = sp;

char const* const kAllocatePath = "/v1/ids/allocate";
char const* const kReservePath  = "/v1/ids/reserve";

// 从响应对象取一个合法的非 0 u32 字段。
// shortcut: 只校验请求涉及的那几个字段，服务端返回结构变化时升级为完整 schema 校验
Sz read_id(js::JsonVal const& obj, char const* field, std::string const& body) {
    js::JsonVal const& v = obj[field];
    std::uint64_t n = 0;
    if (v.type == js::JsonVal::Uint) {
        n = v.uVal;
    } else if (v.type == js::JsonVal::Int && v.iVal > 0) {
        n = static_cast<std::uint64_t>(v.iVal);
    } else {
        throw std::runtime_error(std::string("分配服务响应缺少合法的 \"") + field + "\": " + body);
    }
    if (n == 0 || n > std::numeric_limits<Sz>::max()) {
        throw std::runtime_error(std::string("分配服务返回的 \"") + field + "\" 超出 typeId 范围: " +
                                 body);
    }
    return static_cast<Sz>(n);
}

js::JsonVal parse_body(std::string const& body) {
    try {
        return js::JsonVal::parse(body);
    } catch (std::exception const& e) {
        throw std::runtime_error(std::string("分配服务响应不是合法 JSON: ") + e.what() + " <- " + body);
    }
}

} // namespace

ServiceAllocator::ServiceAllocator(std::string baseUrl, HttpTransport transport)
    : baseUrl_(std::move(baseUrl)), transport_(std::move(transport)) {
    if (!transport_) {
        throw std::invalid_argument("ServiceAllocator: 传输函数不能为空");
    }
}

std::string ServiceAllocator::post(std::string const& path, std::string const& body) {
    std::string url = baseUrl_;
    if (!url.empty() && url.back() == '/') url.pop_back();  // 避免 //v1/...
    url += path;

    std::cerr << "[sp-type] 请求 " << url << " 体=" << body << "\n";
    try {
        return transport_(url, body);
    } catch (std::exception const& e) {
        // 关键：服务不可用时直接失败。绝不在这里回退本地分配 —— 那会和别的分支撞号，
        // 而冲突要到 sp-type check / CI 才暴露。
        throw std::runtime_error("ID 分配服务不可用（" + url + "）: " + e.what());
    }
}

Sz ServiceAllocator::allocate() {
    // 计划 §6.2 的 allocate 没有请求字段；发 "{}" 而不是空串，服务端按 JSON 解析更稳
    std::string const body = post(kAllocatePath, "{}");
    return read_id(parse_body(body), "typeId", body);
}

std::vector<Sz> ServiceAllocator::reserve(std::size_t count) {
    if (count == 0) return {};
    if (count > std::numeric_limits<Sz>::max()) {
        throw std::invalid_argument("ServiceAllocator: reserve 数量超出 typeId 上限");
    }

    js::JsonVal req;
    req["count"] = static_cast<std::uint64_t>(count);
    std::string const body = post(kReservePath, req.dump());

    js::JsonVal resp = parse_body(body);
    Sz const first = read_id(resp, "firstId", body);
    Sz const last  = read_id(resp, "lastId", body);

    // 号段长度必须正好等于请求量，否则调用方无法判断哪些 ID 真的归自己
    std::uint64_t const span = (last < first) ? 0 : static_cast<std::uint64_t>(last - first) + 1;
    if (span != count) {
        throw std::runtime_error("分配服务返回的号段长度与请求不符（请求 " + std::to_string(count) +
                                 " 个）: " + body);
    }

    std::vector<Sz> ids;
    ids.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        ids.push_back(static_cast<Sz>(first + i));
    }
    return ids;
}

} // namespace sp_type
