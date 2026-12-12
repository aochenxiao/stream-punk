/*
    test_spoi_fuzz_harness.cpp — SPOI 覆盖率引导模糊器

    独立可执行文件，自带 main()。
    使用自定义变异引擎（不依赖 libFuzzer），在 Windows MSVC 上运行。

    攻击面（每次输入同时测试）：
    1. readVarint — 原始 varint 解码
    2. SpoiCmpExpr::deserialize — 比较表达式反序列化
    3. SpoiResult — 结果反序列化
    4. SpoiStream — 指令流反序列化
    5. SpoiExecutor — 完整执行器

    崩溃检测：
    - __try/__except (SEH) 捕获访问违规
    - std::set_terminate 捕获未处理 C++ 异常
*/

#include "test_spoi_fuzz_common.hpp"
#include "stream-punk/StreamPunkSPOIExecutor.hpp"
#include <windows.h>
#include <future>
#include <thread>
#include <atomic>
#include <csignal>

using namespace sp;
using namespace sp::fuzz;

// ============================================================
// 全局终止标志
// ============================================================

static std::atomic<bool> g_terminateCalled{false};
static std::string g_terminateMsg;

static void terminateHandler() {
    g_terminateCalled = true;
    g_terminateMsg = "std::terminate called";
    // 不调用 abort()，让线程正常结束
}

// ============================================================
// 帮助函数：记录覆盖率
// ============================================================

static void recordCov(FuzzCoverage& cov, CovCat cat, CovSub sub, u32 detail = 0) {
    cov.record(FuzzCoverage::makeFingerprint(
        static_cast<u32>(cat), static_cast<u32>(sub), detail));
}

// ============================================================
// 前向声明
// ============================================================

static int LLVMFuzzerTestOneInputWithCoverage(const uint8_t* data, size_t size, FuzzCoverage& cov);

// ============================================================
// LLVMFuzzerTestOneInput — 兼容 libFuzzer 接口
// ============================================================

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    FuzzCoverage cov;
    return LLVMFuzzerTestOneInputWithCoverage(data, size, cov);
}

// 带覆盖率追踪的版本
static int LLVMFuzzerTestOneInputWithCoverage(const uint8_t* data, size_t size, FuzzCoverage& cov) {
    if (size == 0) {
        recordCov(cov, CovCat::e_readVarint, CovSub::e_emptyInput);
        recordCov(cov, CovCat::e_cmpExpr, CovSub::e_emptyInput);
        recordCov(cov, CovCat::e_spoiResult, CovSub::e_emptyInput);
        recordCov(cov, CovCat::e_spoiStream, CovSub::e_emptyInput);
        recordCov(cov, CovCat::e_executor, CovSub::e_emptyInput);
        return 0;
    }

    // ============================================================
    // 攻击面 1: readVarint — 原始 varint 解码
    // ============================================================
    {
        std::string s(reinterpret_cast<const char*>(data), size);
        std::stringstream ss(s);
        try {
            u32 val = 0;
            int count = 0;
            while (ss.tellg() < static_cast<std::streamoff>(size) && count < 1000) {
                val = readVarint(ss);
                ++count;
                if (ss.fail() || ss.eof()) break;
            }
            recordCov(cov, CovCat::e_readVarint, CovSub::e_success, std::min(count, 255));
        } catch (const std::exception& e) {
            recordCov(cov, CovCat::e_readVarint, CovSub::e_stdException);
            recordCov(cov, CovCat::e_exception, CovSub::e_stdException);
        } catch (...) {
            recordCov(cov, CovCat::e_readVarint, CovSub::e_otherException);
            recordCov(cov, CovCat::e_exception, CovSub::e_otherException);
        }
    }

    // ============================================================
    // 攻击面 2: SpoiCmpExpr::deserialize
    // ============================================================
    {
        std::vector<u8> v(data, data + size);
        try {
            auto expr = SpoiCmpExpr::deserialize(v);
            recordCov(cov, CovCat::e_cmpExpr, CovSub::e_success, expr.cmpOp);
        } catch (const std::exception& e) {
            recordCov(cov, CovCat::e_cmpExpr, CovSub::e_stdException);
        } catch (...) {
            recordCov(cov, CovCat::e_cmpExpr, CovSub::e_otherException);
        }
    }

    // ============================================================
    // 攻击面 3: SpoiResult 反序列化
    // ============================================================
    {
        std::string s(reinterpret_cast<const char*>(data), size);
        std::stringstream ss(s);
        try {
            SpoiResult result;
            I i(ss);
            i >> result;
            recordCov(cov, CovCat::e_spoiResult, CovSub::e_success, result.resultType);
        } catch (const std::exception& e) {
            recordCov(cov, CovCat::e_spoiResult, CovSub::e_stdException);
        } catch (...) {
            recordCov(cov, CovCat::e_spoiResult, CovSub::e_otherException);
        }
    }

    // ============================================================
    // 攻击面 4: SpoiStream 反序列化
    // ============================================================
    {
        std::string s(reinterpret_cast<const char*>(data), size);
        std::stringstream ss(s);
        try {
            SpoiStream stream;
            I i(ss);
            i >> stream;
            recordCov(cov, CovCat::e_spoiStream, CovSub::e_success,
                      static_cast<u32>(stream.instructions.size()));
            // 记录每个操作码
            for (auto& inst : stream.instructions) {
                if (inst.op < kSpoiOpCount) {
                    recordCov(cov, CovCat::e_opcode, CovSub::e_success, inst.op);
                }
            }
        } catch (const std::bad_alloc&) {
            recordCov(cov, CovCat::e_spoiStream, CovSub::e_badAlloc);
            recordCov(cov, CovCat::e_exception, CovSub::e_badAlloc);
        } catch (const std::exception& e) {
            recordCov(cov, CovCat::e_spoiStream, CovSub::e_stdException);
        } catch (...) {
            recordCov(cov, CovCat::e_spoiStream, CovSub::e_otherException);
        }
    }

    // ============================================================
    // 攻击面 5: SpoiExecutor 执行
    // ============================================================
    {
        std::string s(reinterpret_cast<const char*>(data), size);
        std::stringstream ss(s);
        try {
            SpoiExecutor executor(ss);
            SpoiTestState state;
            std::stringstream result;
            executor.execute(state, result);
            recordCov(cov, CovCat::e_executor, CovSub::e_success);
        } catch (const std::bad_alloc&) {
            recordCov(cov, CovCat::e_executor, CovSub::e_badAlloc);
            recordCov(cov, CovCat::e_exception, CovSub::e_badAlloc);
        } catch (const std::runtime_error& e) {
            recordCov(cov, CovCat::e_executor, CovSub::e_runtimeError);
            recordCov(cov, CovCat::e_exception, CovSub::e_runtimeError);
        } catch (const std::exception& e) {
            recordCov(cov, CovCat::e_executor, CovSub::e_stdException);
        } catch (...) {
            recordCov(cov, CovCat::e_executor, CovSub::e_otherException);
            recordCov(cov, CovCat::e_exception, CovSub::e_otherException);
        }
    }

    return 0;
}

// ============================================================
// SEH 包装器 — 在 Windows 上捕获访问违规
// ============================================================

static int runWithSEH(const uint8_t* data, size_t size, FuzzCoverage& cov) {
    __try {
        return LLVMFuzzerTestOneInputWithCoverage(data, size, cov);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        recordCov(cov, CovCat::e_exception, CovSub::e_otherException, GetExceptionCode());
        return 1; // 崩溃
    }
}

// ============================================================
// 带超时的目标函数包装
// ============================================================

static int runWithTimeout(const uint8_t* data, size_t size, FuzzCoverage& cov, u32 timeoutMs) {
    g_terminateCalled = false;

    std::atomic<bool> done{false};
    int result = 0;

    std::thread worker([&]() {
        result = runWithSEH(data, size, cov);
        done = true;
    });

    // 等待完成或超时
    auto start = std::chrono::steady_clock::now();
    while (!done && !g_terminateCalled) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        if (static_cast<u32>(elapsed) >= timeoutMs) {
            // 超时 — 分离线程（无法安全终止）
            worker.detach();
            return -1; // 超时代码
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    if (g_terminateCalled) {
        worker.detach();
        return 1; // 崩溃
    }

    worker.join();
    return result;
}

// ============================================================
// main — 模糊循环入口
// ============================================================

int main(int argc, char* argv[]) {
    std::set_terminate(terminateHandler);

    FuzzConfig cfg = FuzzConfig::fromArgs(argc, argv);

    std::cout << "=== SPOI Coverage-Guided Fuzzer ===\n";
    std::cout << "Config:\n";
    std::cout << "  Iterations: " << cfg.maxIterations << "\n";
    std::cout << "  Duration:   " << cfg.maxDurationSec << "s\n";
    std::cout << "  MaxSize:    " << cfg.maxInputSize << " bytes\n";
    std::cout << "  Timeout:    " << cfg.timeoutMs << "ms\n";
    std::cout << "  Seed:       " << cfg.seed << "\n";
    std::cout << "  Corpus:     " << cfg.corpusDir << "\n";
    std::cout << "  SaveToDisk: " << (cfg.saveCorpus ? "yes" : "no") << "\n";
    std::cout << "\n";

    // 初始化
    std::mt19937_64 rng(cfg.seed > 0 ? cfg.seed : std::random_device{}());
    FuzzMutator mutator(rng);
    FuzzCorpus corpus;
    FuzzCoverage coverage;
    FuzzStats stats;

    corpus.init(cfg.corpusDir, cfg.saveCorpus);
    corpus.addSeeds(defaultSeeds());

    std::cout << "Initial corpus: " << corpus.size() << " seeds\n";
    std::cout << "Starting fuzzing...\n\n";

    // 运行模糊循环
    auto targetFn = [&](const uint8_t* data, size_t size, FuzzCoverage& cov) -> int {
        return runWithTimeout(data, size, cov, cfg.timeoutMs);
    };

    runFuzzLoop(cfg, corpus, mutator, coverage, stats, targetFn);

    if (stats.crashes > 0) {
        std::cerr << "\n*** " << stats.crashes << " CRASH(ES) FOUND! ***\n";
        std::cerr << "Check " << cfg.corpusDir << "/crash-*.bin for reproducers\n";
        return 1;
    }

    std::cout << "\nNo crashes found. Fuzzing completed successfully.\n";
    return 0;
}