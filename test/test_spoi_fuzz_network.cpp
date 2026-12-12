/*
    test_spoi_fuzz_network.cpp — SPOI TCP 网络层模糊器

    独立可执行文件，自带 main()。
    启动 C++ SPOI 服务器子进程，发送畸形 TCP 包，验证服务器不崩溃。

    攻击类型：
    1. 长度前缀攻击（0, 0xFFFFFFFF, 截断）
    2. 数据变异（SPOI 流经变异引擎修改）
    3. 时序攻击（延迟发送、部分发送后断连）
    4. 连接攻击（快速连/断、空连接、多连接）
*/

#include "test_spoi_fuzz_common.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <thread>
#include <atomic>
#include <sstream>

#pragma comment(lib, "ws2_32.lib")

using namespace sp;
using namespace sp::fuzz;

// ============================================================
// TCP 辅助函数
// ============================================================

static SOCKET connectToServer(const char* host, int port) {
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) return INVALID_SOCKET;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(port));
    inet_pton(AF_INET, host, &addr.sin_addr);

    // 设置超时
    DWORD timeout = 2000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));

    if (connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        closesocket(sock);
        return INVALID_SOCKET;
    }
    return sock;
}

static bool sendWithLength(SOCKET sock, const std::vector<u8>& data) {
    u32 len = static_cast<u32>(data.size());
    if (::send(sock, reinterpret_cast<const char*>(&len), sizeof(len), 0) != sizeof(len)) return false;
    if (!data.empty()) {
        if (::send(sock, reinterpret_cast<const char*>(data.data()), static_cast<int>(data.size()), 0) != static_cast<int>(data.size())) return false;
    }
    return true;
}

static std::vector<u8> recvWithLength(SOCKET sock) {
    u32 len = 0;
    int r = recv(sock, reinterpret_cast<char*>(&len), sizeof(len), 0);
    if (r != sizeof(len)) return {};
    if (len > 100 * 1024 * 1024) return {}; // 拒绝超过 100MB 的响应
    std::vector<u8> data(len);
    if (len > 0) {
        r = recv(sock, reinterpret_cast<char*>(data.data()), static_cast<int>(len), MSG_WAITALL);
        if (r != static_cast<int>(len)) return {};
    }
    return data;
}

// ============================================================
// 合法查询（用于健康检查）
// ============================================================

static std::vector<u8> makeHealthyQuery() {
    // 简单查询：nav 到 players[0]，count
    std::vector<u8> bytes;
    bytes.push_back(0x02); // 2 条指令

    // 指令 0: nav path=[0] (players)
    bytes.push_back(0x00); // e_nav
    bytes.push_back(0x01); // path 长度=1
    bytes.push_back(0x00); // path[0]=0
    bytes.push_back(0x00); // operand 长度=0

    // 指令 1: count
    bytes.push_back(static_cast<u8>(SpoiOp::e_count));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    return bytes;
}

static bool serverHealthCheck(const char* host, int port) {
    SOCKET sock = connectToServer(host, port);
    if (sock == INVALID_SOCKET) return false;
    auto result = sendWithLength(sock, makeHealthyQuery());
    if (!result) { closesocket(sock); return false; }
    auto resp = recvWithLength(sock);
    closesocket(sock);
    return !resp.empty();
}

// ============================================================
// 服务器进程管理
// ============================================================

struct ServerProcess {
    HANDLE handle = nullptr;
    DWORD pid = 0;

    bool start(const std::string& exePath) {
        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};

        if (!CreateProcessA(exePath.c_str(), nullptr, nullptr, nullptr,
                           FALSE, 0, nullptr, nullptr, &si, &pi)) {
            return false;
        }
        CloseHandle(pi.hThread);
        handle = pi.hProcess;
        pid = pi.dwProcessId;
        return true;
    }

    void stop() {
        if (handle) {
            TerminateProcess(handle, 0);
            WaitForSingleObject(handle, 3000);
            CloseHandle(handle);
            handle = nullptr;
        }
    }

    bool isAlive() {
        if (!handle) return false;
        DWORD exitCode;
        if (!GetExitCodeProcess(handle, &exitCode)) return false;
        return exitCode == STILL_ACTIVE;
    }

    ~ServerProcess() { stop(); }
};

// ============================================================
// 畸形包生成器
// ============================================================

// 生成畸形 TCP 帧（不包含长度前缀，直接发送裸数据）
static std::vector<u8> makeMalformedRaw(FuzzMutator& mutator, const std::vector<u8>& seed) {
    return mutator.mutate(seed);
}

// 生成畸形长度前缀
static u32 makeMalformedLength(std::mt19937_64& rng) {
    static const u32 values[] = {
        0, 1, 0x7F, 0x80, 0xFF, 0xFFFF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF
    };
    return values[std::uniform_int_distribution<int>(0, 8)(rng)];
}

// ============================================================
// 主模糊循环
// ============================================================

int main(int argc, char* argv[]) {
    FuzzConfig cfg = FuzzConfig::fromArgs(argc, argv);
    cfg.maxDurationSec = std::min(cfg.maxDurationSec, 300ULL); // 限制最多 5 分钟

    // 解析服务器路径
    std::string serverExe;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--server" && i + 1 < argc) {
            serverExe = argv[++i];
        }
    }
    if (serverExe.empty()) {
        // 默认路径
        serverExe = "examples/09-spoi-cross-lang-all/build/Release/spoi-cross-server-09.exe";
    }

    const char* host = "127.0.0.1";
    const int port = 19999; // 使用不同端口避免冲突

    std::cout << "=== SPOI Network Fuzzer ===\n";
    std::cout << "Server:  " << serverExe << "\n";
    std::cout << "Target:  " << host << ":" << port << "\n";
    std::cout << "Config:  " << cfg.maxDurationSec << "s, " << cfg.maxIterations << " iters\n\n";

    // 初始化 Winsock
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    // 初始化
    std::mt19937_64 rng(cfg.seed > 0 ? cfg.seed : std::random_device{}());
    FuzzMutator mutator(rng);
    FuzzCorpus corpus;
    FuzzCoverage coverage;
    FuzzStats stats;

    corpus.init(cfg.corpusDir + "-network", cfg.saveCorpus);

    // 种子：合法查询 + 各种畸形数据
    corpus.addSeed(makeHealthyQuery());
    corpus.addSeeds(defaultSeeds());

    std::cout << "Initial corpus: " << corpus.size() << " seeds\n";

    // 启动服务器
    ServerProcess server;
    std::cout << "Starting server...\n";
    if (!server.start(serverExe)) {
        std::cerr << "Failed to start server: " << serverExe << "\n";
        WSACleanup();
        return 1;
    }
    std::cout << "Server started (PID: " << server.pid << "), waiting for it to listen...\n";
    std::this_thread::sleep_for(std::chrono::seconds(2));

    // 验证服务器可用
    if (!serverHealthCheck(host, port)) {
        std::cerr << "Server health check failed! Is the server listening on port " << port << "?\n";
        server.stop();
        WSACleanup();
        return 1;
    }
    std::cout << "Server health check passed.\n\n";

    stats.reset();
    auto startTime = std::chrono::steady_clock::now();
    stats.startTime = startTime;
    u64 lastPrintIter = 0;
    u64 restartCount = 0;

    for (u64 iter = 0; iter < cfg.maxIterations; ++iter) {
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - startTime).count();
        if (static_cast<u64>(elapsed) >= cfg.maxDurationSec) {
            std::cout << "\n[INFO] Duration limit reached\n";
            break;
        }

        stats.totalIterations = iter + 1;

        // 选择语料
        const auto& entry = corpus.select(rng);
        if (entry.data.empty()) continue;

        if (corpus.size() > 1) {
            const auto& other = corpus.select(rng);
            mutator.setSpliceSource(&other.data);
        }

        // 决定攻击类型
        int attackType = std::uniform_int_distribution<int>(0, 6)(rng);

        try {
            SOCKET sock = connectToServer(host, port);
            if (sock == INVALID_SOCKET) {
                // 服务器可能挂了
                if (!server.isAlive()) {
                    std::cerr << "\n[SERVER DIED] at iter " << iter << ", restarting...\n";
                    server.stop();
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    if (server.start(serverExe)) {
                        ++restartCount;
                        std::this_thread::sleep_for(std::chrono::seconds(2));
                    }
                }
                continue;
            }

            switch (attackType) {
            case 0: { // 长度前缀攻击
                u32 malLen = makeMalformedLength(rng);
                ::send(sock, reinterpret_cast<const char*>(&malLen), sizeof(malLen), 0);
                if (malLen > 0 && malLen < 65536) {
                    std::vector<u8> payload(malLen, 0x00);
                    ::send(sock, reinterpret_cast<const char*>(payload.data()), static_cast<int>(malLen), 0);
                }
                break;
            }
            case 1: { // 截断长度前缀（只发 1-3 字节）
                u32 len = 0xFFFFFFFF;
                int nBytes = std::uniform_int_distribution<int>(1, 3)(rng);
                ::send(sock, reinterpret_cast<const char*>(&len), nBytes, 0);
                break;
            }
            case 2: { // 正常长度前缀 + 变异数据
                auto mutated = mutator.mutate(entry.data);
                sendWithLength(sock, mutated);
                break;
            }
            case 3: { // 正常长度前缀 + 随机垃圾
                u32 len = std::uniform_int_distribution<u32>(0, 1024)(rng);
                std::vector<u8> garbage(len);
                for (u32 i = 0; i < len; ++i) {
                    garbage[i] = static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng));
                }
                sendWithLength(sock, garbage);
                break;
            }
            case 4: { // 发送长度前缀后立即断连
                u32 len = std::uniform_int_distribution<u32>(1, 65536)(rng);
                ::send(sock, reinterpret_cast<const char*>(&len), sizeof(len), 0);
                closesocket(sock);
                sock = INVALID_SOCKET;
                break;
            }
            case 5: { // 发送部分数据后断连
                auto mutated = mutator.mutate(entry.data);
                u32 len = static_cast<u32>(mutated.size());
                ::send(sock, reinterpret_cast<const char*>(&len), sizeof(len), 0);
                if (mutated.size() > 1) {
                    u32 half = static_cast<u32>(mutated.size()) / 2;
                    ::send(sock, reinterpret_cast<const char*>(mutated.data()), half, 0);
                }
                closesocket(sock);
                sock = INVALID_SOCKET;
                break;
            }
            case 6: { // 正常查询（健康检查）
                sendWithLength(sock, makeHealthyQuery());
                break;
            }
            }

            if (sock != INVALID_SOCKET) {
                closesocket(sock);
            }
        } catch (...) {
            // 忽略网络异常
        }

        // 每 500 次迭代做健康检查
        if (iter % 500 == 0 && iter > 0) {
            if (!serverHealthCheck(host, port)) {
                if (!server.isAlive()) {
                    std::cerr << "\n[SERVER CRASH] at iter " << iter << "\n";
                    ++stats.crashes;
                    corpus.saveCrash(entry.data, "network-" + std::to_string(iter));
                    server.stop();
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    if (server.start(serverExe)) {
                        ++restartCount;
                        std::this_thread::sleep_for(std::chrono::seconds(2));
                    }
                }
            }
        }

        // 每 1000 次打印
        if (iter - lastPrintIter >= 1000) {
            stats.print(iter, cfg);
            lastPrintIter = iter;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    server.stop();
    WSACleanup();

    std::cout << "\n\n=== Final Results ===\n";
    auto totalElapsed = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now() - startTime).count();
    std::cout << "Iterations:   " << stats.totalIterations << "\n";
    std::cout << "Duration:     " << totalElapsed << "s\n";
    std::cout << "Crashes:      " << stats.crashes << "\n";
    std::cout << "Restarts:     " << restartCount << "\n";

    if (stats.crashes > 0) {
        std::cerr << "\n*** " << stats.crashes << " CRASH(ES) FOUND! ***\n";
        return 1;
    }
    std::cout << "\nNo crashes found.\n";
    return 0;
}