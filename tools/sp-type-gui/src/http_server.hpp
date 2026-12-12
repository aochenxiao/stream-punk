// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    T-40/T-41 最小 HTTP/1.1 子集（仿 tools/sp-type-service/src/main.cpp）

    一条请求一个连接；解析请求行、头部与 Content-Length 指定的 body；头部上限 64KB。
    响应只带 Content-Type / Content-Length / Connection: close。

    T-41：写接口需要 body 与 Origin / X-SP-Token / Content-Type，因此这里补上
    头部表与按 Content-Length 读取 body。body 最多读到 64KB+1 字节，让
    write_api 能按「>64KB」返回 400，而不是在 socket 层直接断开。

    shortcut: 无 keep-alive / chunked / TLS —— 本地 GUI，够用即可。
*/

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <map>
#include <string>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using Socket = SOCKET;
static constexpr Socket kBadSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <csignal>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using Socket = int;
static constexpr Socket kBadSocket = -1;
#endif

namespace sp_type_gui::http {

inline bool init_net() {
#ifdef _WIN32
    WSADATA wsa;
    return ::WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
#else
    std::signal(SIGPIPE, SIG_IGN);   // 对端提前断开时不要让 send 杀掉进程
    return true;
#endif
}

inline void cleanup_net() {
#ifdef _WIN32
    ::WSACleanup();
#endif
}

inline void close_socket(Socket s) {
#ifdef _WIN32
    ::closesocket(s);
#else
    ::close(s);
#endif
}

inline void set_reuseaddr(Socket s) {
    int const one = 1;
    ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<char const*>(&one), sizeof(one));
}

inline bool send_all(Socket s, std::string const& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
#ifdef _WIN32
        int const n = ::send(s, data.data() + sent, static_cast<int>(data.size() - sent), 0);
#else
        auto const n = ::send(s, data.data() + sent, data.size() - sent, 0);
#endif
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

inline char const* status_text(int status) {
    switch (status) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 413: return "Payload Too Large";
    case 500: return "Internal Server Error";
    case 501: return "Not Implemented";
    default: return "Internal Server Error";
    }
}

struct Reply {
    int         status = 200;
    std::string content_type = "application/json; charset=utf-8";
    std::string body;
};

inline void send_reply(Socket s, Reply const& reply) {
    std::string out = "HTTP/1.1 " + std::to_string(reply.status) + ' ' +
                      status_text(reply.status) + "\r\nContent-Type: " + reply.content_type +
                      "\r\nContent-Length: " + std::to_string(reply.body.size()) +
                      "\r\nConnection: close\r\n\r\n" + reply.body;
    send_all(s, out);
}

struct Request {
    std::string                        method;
    std::string                        target;
    std::map<std::string, std::string> headers;   // 键统一转小写
    std::string                        body;

    // 头部名大小写不敏感。
    std::string header(std::string const& name) const {
        std::string key = name;
        for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        auto it = headers.find(key);
        return it == headers.end() ? std::string() : it->second;
    }
};

// 读一条请求（请求行 + 头部 + Content-Length 指定的 body）。返回 false 表示直接断开。
inline bool read_request(Socket c, Request& out) {
    std::string buf;
    char        tmp[4096];
    std::size_t header_end = std::string::npos;

    while ((header_end = buf.find("\r\n\r\n")) == std::string::npos) {
        int const n = ::recv(c, tmp, static_cast<int>(sizeof(tmp)), 0);
        if (n <= 0) return false;
        buf.append(tmp, static_cast<std::size_t>(n));
        if (buf.size() > 64 * 1024) return false;   // 头部上限，防止无界增长
    }

    std::string const head = buf.substr(0, header_end);
    std::size_t const line_end = head.find("\r\n");
    std::string const req_line = head.substr(0, line_end);
    std::size_t const s1       = req_line.find(' ');
    std::size_t const s2       = req_line.rfind(' ');
    if (s1 == std::string::npos || s2 == std::string::npos || s1 == s2) return false;
    out.method = req_line.substr(0, s1);
    out.target = req_line.substr(s1 + 1, s2 - s1 - 1);

    // 解析头部（每行 "Name: value"），键转小写。
    std::size_t pos = (line_end == std::string::npos) ? head.size() : line_end + 2;
    while (pos < head.size()) {
        std::size_t const end = head.find("\r\n", pos);
        std::string const line =
            head.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
        std::size_t const colon = line.find(':');
        if (colon != std::string::npos) {
            std::string name  = line.substr(0, colon);
            std::string value = line.substr(colon + 1);
            for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            std::size_t b = 0;
            while (b < value.size() && (value[b] == ' ' || value[b] == '\t')) ++b;
            out.headers[name] = value.substr(b);
        }
        if (end == std::string::npos) break;
        pos = end + 2;
    }

    // 按 Content-Length 读取 body；最多读 64KB+1，超限交给 write_api 返回 400。
    std::size_t content_length = 0;
    std::string const cl       = out.header("content-length");
    if (!cl.empty()) {
        try {
            content_length = static_cast<std::size_t>(std::stoull(cl));
        } catch (std::exception const&) {
            content_length = 0;
        }
    }
    std::size_t const body_start = header_end + 4;
    std::size_t const want       = std::min<std::size_t>(content_length, 64 * 1024 + 1);
    std::size_t       have       = buf.size() > body_start ? buf.size() - body_start : 0;
    while (have < want) {
        int const n = ::recv(c, tmp, static_cast<int>(sizeof(tmp)), 0);
        if (n <= 0) break;
        buf.append(tmp, static_cast<std::size_t>(n));
        have = buf.size() - body_start;
    }
    if (have > want) have = want;
    out.body = buf.substr(body_start, have);
    return true;
}

} // namespace sp_type_gui::http
