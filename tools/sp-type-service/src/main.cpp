// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    T7 可选 ID 分配服务 —— HTTP 入口（计划 §6.2）

    只在「多人 / 多 Agent 并发新增类型」时才需要部署；单用户顺序执行用
    LocalAllocator 即可。服务只负责原子分配 typeId，不保存类型定义、不生成代码。

    最小值实现，不引入第三方 HTTP 库（项目里没有可用的服务端依赖）：
    手写最小 HTTP/1.1 子集 —— 只处理 POST、定长 body、一条请求一个连接。
    shortcut: 仅支持最小 HTTP/1.1 子集（无 keep-alive / chunked / TLS），
              接入生产网关前需补齐，或换成正式 HTTP 框架

    监听 127.0.0.1，端口与数据目录可配：
        sp-type-service [--port 18080] [--data ./data]
      或 环境变量 SP_TYPE_SERVICE_PORT / SP_TYPE_SERVICE_DATA
*/

#include "sp_type_service/allocator.hpp"
#include "sp_type_service/http.hpp"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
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

namespace {

namespace fs = std::filesystem;

using sp_type_service::HttpReply;
using sp_type_service::IdStore;

// 单个请求体上限：分配请求只有几十字节，超过这个数必然是误用
constexpr std::size_t kMaxBody = 1024 * 1024;

bool init_net() {
#ifdef _WIN32
    WSADATA wsa;
    return ::WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
#else
    std::signal(SIGPIPE, SIG_IGN);  // 对端提前断开时不要让 send 杀掉进程
    return true;
#endif
}

void cleanup_net() {
#ifdef _WIN32
    ::WSACleanup();
#endif
}

void close_socket(Socket s) {
#ifdef _WIN32
    ::closesocket(s);
#else
    ::close(s);
#endif
}

void set_reuseaddr(Socket s) {
    int const one = 1;
    ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<char const*>(&one), sizeof(one));
}

bool send_all(Socket s, std::string const& data) {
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

char const* status_text(int status) {
    switch (status) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 413: return "Payload Too Large";
    default: return "Internal Server Error";
    }
}

void send_reply(Socket s, HttpReply const& reply) {
    std::string out = "HTTP/1.1 " + std::to_string(reply.status) + ' ' + status_text(reply.status) +
                      "\r\nContent-Type: application/json\r\nContent-Length: " +
                      std::to_string(reply.body.size()) + "\r\nConnection: close\r\n\r\n" + reply.body;
    send_all(s, out);
}

struct Request {
    std::string method;
    std::string target;
    std::string body;
};

// 读一条完整请求。返回 0=失败（直接断开）、1=成功、2=请求体过大。
int read_request(Socket c, Request& out) {
    std::string buf;
    char        tmp[4096];
    std::size_t header_end = std::string::npos;

    while ((header_end = buf.find("\r\n\r\n")) == std::string::npos) {
        int const n = ::recv(c, tmp, static_cast<int>(sizeof(tmp)), 0);
        if (n <= 0) return 0;
        buf.append(tmp, static_cast<std::size_t>(n));
        if (buf.size() > 64 * 1024) return 0;  // 头部上限，防止无界增长
    }

    std::size_t const line_end  = buf.find("\r\n");
    std::string const req_line  = buf.substr(0, line_end);
    std::size_t const s1        = req_line.find(' ');
    std::size_t const s2        = req_line.rfind(' ');
    if (s1 == std::string::npos || s2 == std::string::npos || s1 == s2) return 0;
    out.method = req_line.substr(0, s1);
    out.target = req_line.substr(s1 + 1, s2 - s1 - 1);

    // 只认 Content-Length；其余头部（含 Transfer-Encoding）忽略
    std::size_t content_length = 0;
    for (std::size_t pos = line_end + 2; pos < header_end;) {
        std::size_t const e = buf.find("\r\n", pos);
        if (e == std::string::npos || e > header_end) break;
        std::string line = buf.substr(pos, e - pos);
        for (char& ch : line) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (line.rfind("content-length:", 0) == 0) {
            content_length = static_cast<std::size_t>(
                std::strtoull(line.c_str() + std::strlen("content-length:"), nullptr, 10));
        }
        pos = e + 2;
    }
    if (content_length > kMaxBody) return 2;

    std::size_t have = buf.size() - (header_end + 4);
    while (have < content_length) {
        int const n = ::recv(c, tmp, static_cast<int>(sizeof(tmp)), 0);
        if (n <= 0) return 0;
        buf.append(tmp, static_cast<std::size_t>(n));
        have += static_cast<std::size_t>(n);
    }
    out.body = buf.substr(header_end + 4, content_length);
    return 1;
}

struct Config {
    int    port     = 18080;
    fs::path data_dir = "data";
};

Config parse_config(int argc, char** argv) {
    Config cfg;
    if (char const* p = std::getenv("SP_TYPE_SERVICE_PORT")) cfg.port = std::atoi(p);
    if (char const* d = std::getenv("SP_TYPE_SERVICE_DATA")) cfg.data_dir = d;
    for (int i = 1; i < argc; ++i) {
        std::string const a = argv[i];
        if (a == "--port" && i + 1 < argc) {
            cfg.port = std::atoi(argv[++i]);
        } else if (a == "--data" && i + 1 < argc) {
            cfg.data_dir = argv[++i];
        } else if (a == "--help" || a == "-h") {
            std::cout << "用法: sp-type-service [--port 18080] [--data ./data]\n";
            std::exit(0);
        } else {
            throw std::invalid_argument("未知参数: " + a);
        }
    }
    if (cfg.port <= 0 || cfg.port > 65535) {
        throw std::invalid_argument("端口超出范围: " + std::to_string(cfg.port));
    }
    return cfg;
}

} // namespace

int main(int argc, char** argv) {
    try {
        Config cfg = parse_config(argc, argv);

        // 先加载分配器：日志坏了要在监听之前失败，别对外提供会重复发号的实例
        IdStore store(cfg.data_dir);

        if (!init_net()) {
            std::cerr << "[sp-type-service] 网络初始化失败\n";
            return 1;
        }

        Socket const srv = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (srv == kBadSocket) {
            std::cerr << "[sp-type-service] socket 创建失败\n";
            cleanup_net();
            return 1;
        }
        set_reuseaddr(srv);

        sockaddr_in addr{};
        addr.sin_family      = AF_INET;
        addr.sin_port        = htons(static_cast<unsigned short>(cfg.port));
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // 只监听回环，不对外暴露

        if (::bind(srv, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
            std::cerr << "[sp-type-service] bind 127.0.0.1:" << cfg.port << " 失败\n";
            close_socket(srv);
            cleanup_net();
            return 1;
        }
        if (::listen(srv, 64) != 0) {
            std::cerr << "[sp-type-service] listen 失败\n";
            close_socket(srv);
            cleanup_net();
            return 1;
        }

        std::cerr << "[sp-type-service] 监听 http://127.0.0.1:" << cfg.port << "\n";

        // shortcut: 串行处理连接（分配本身加锁且很快）；高并发部署前改成线程池
        for (;;) {
            Socket const c = ::accept(srv, nullptr, nullptr);
            if (c == kBadSocket) continue;

            Request req;
            int const st = read_request(c, req);
            if (st == 0) {
                close_socket(c);
                continue;
            }

            HttpReply const reply =
                (st == 2) ? HttpReply{413, R"({"error":"请求体过大"})"}
                          : sp_type_service::handle_request(store, req.method, req.target, req.body);

            send_reply(c, reply);
            std::cerr << "[sp-type-service] " << req.method << ' ' << req.target << " -> "
                      << reply.status << ' ' << reply.body << '\n';
            close_socket(c);
        }
    } catch (std::exception const& e) {
        std::cerr << "[sp-type-service] 启动失败: " << e.what() << "\n";
        cleanup_net();
        return 1;
    }
}
