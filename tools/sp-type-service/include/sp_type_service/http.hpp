// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    T7 分配服务的 HTTP 路由（纯函数，不含 socket）

    socket 层（main.cpp）与测试共用这一个函数，测试因此不需要监听端口，
    也就不会在 CI 上和别的进程抢端口。

    接口契约（计划 §6.2，T2 客户端已按此实现）：
        POST /v1/ids/allocate   请求 {}                       -> {"typeId": 1007}
        POST /v1/ids/reserve    请求 {"count": 20}            -> {"firstId": 1008, "lastId": 1027}
    非 2xx 一律返回 {"error": "..."}。
*/

#include "sp_type_service/allocator.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <limits>
#include <string>

namespace sp_type_service {

struct HttpReply {
    int         status = 200;
    std::string body;
};

// 解析请求体为 JSON 对象；成功返回 true。空串按「无请求体」处理，也返回 true。
inline bool parse_json_object(std::string const& body, sp::JsonVal& out) {
    if (body.empty()) {
        out = sp::JsonVal{};  // Null：字段查询一律返回 null，reserve 会报 count 缺失
        return true;
    }
    try {
        out = sp::JsonVal::parse(body);
    } catch (std::exception const&) {
        return false;
    }
    return out.type == sp::JsonVal::Object;
}

inline HttpReply handle_request(IdStore& store, std::string const& method, std::string const& target,
                                std::string const& body) {
    auto fail = [](int status, std::string const& msg) {
        sp::JsonVal e;
        e["error"] = msg;
        return HttpReply{status, e.dump()};
    };

    // 服务端不解析任何查询参数，只按路径路由
    std::string const path = target.substr(0, target.find('?'));

    if (method != "POST") return fail(405, "只支持 POST：" + path);

    if (path == "/v1/ids/allocate") {
        sp::JsonVal req;
        if (!parse_json_object(body, req)) return fail(400, "请求体必须是 JSON 对象");
        try {
            sp::JsonVal resp;
            resp["typeId"] = store.allocate();
            return HttpReply{200, resp.dump()};
        } catch (std::exception const& e) {
            return fail(500, e.what());
        }
    }

    if (path == "/v1/ids/reserve") {
        sp::JsonVal req;
        if (!parse_json_object(body, req)) return fail(400, "请求体必须是 JSON 对象");

        sp::JsonVal const& c = req["count"];
        if (c.type != sp::JsonVal::Uint && c.type != sp::JsonVal::Int) {
            return fail(400, "count 必须是整数");
        }
        if (c.type == sp::JsonVal::Int && c.iVal <= 0) return fail(400, "count 必须 ≥ 1");
        if (c.type == sp::JsonVal::Uint && c.uVal == 0) return fail(400, "count 必须 ≥ 1");
        if (c.type == sp::JsonVal::Uint && c.uVal > std::numeric_limits<Sz>::max()) {
            return fail(400, "count 超出 typeId 上限");
        }

        try {
            auto const [first, last] = store.reserve(
                static_cast<std::size_t>(c.type == sp::JsonVal::Uint ? c.uVal
                                                                    : static_cast<std::uint64_t>(c.iVal)));
            sp::JsonVal resp;
            resp["firstId"] = first;
            resp["lastId"]  = last;
            return HttpReply{200, resp.dump()};
        } catch (std::invalid_argument const& e) {
            return fail(400, e.what());
        } catch (std::exception const& e) {
            return fail(500, e.what());  // 落盘失败：号没发出，让调用方重试
        }
    }

    return fail(404, "未知路径: " + path);
}

} // namespace sp_type_service
