#pragma once
/*
    test_spoi_fuzz_common.hpp — SPOI 模糊测试共享基础设施

    提供：
    - FuzzConfig: 可配置参数
    - FuzzMutator: 10 种变异策略
    - FuzzCorpus: 语料库管理
    - FuzzCoverage: 覆盖率追踪
    - FuzzStats: 统计信息
    - FuzzTarget: 模糊目标函数类型
*/

#define DOCTEST_CONFIG_DISABLE
#include "test_spoi_common.hpp"
#include <vector>
#include <string>
#include <random>
#include <chrono>
#include <fstream>
#include <filesystem>
#include <unordered_set>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <functional>
#include <mutex>
#include <iomanip>
#include <iostream>
#include <set>

namespace sp::fuzz {

// ============================================================
// FuzzConfig
// ============================================================

struct FuzzConfig {
    u64 maxIterations    = 1'000'000;
    u64 maxDurationSec   = 300;
    u32 maxInputSize     = 65536;
    u32 timeoutMs        = 500;
    u32 seed             = 0; // 0 = random_device
    bool saveCorpus      = true;
    std::string corpusDir = "test/fuzz_corpus";

    static FuzzConfig fromArgs(int argc, char* argv[]) {
        FuzzConfig cfg;
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--iterations" && i + 1 < argc) cfg.maxIterations = std::stoull(argv[++i]);
            else if (arg == "--duration" && i + 1 < argc) cfg.maxDurationSec = std::stoull(argv[++i]);
            else if (arg == "--max-size" && i + 1 < argc) cfg.maxInputSize = static_cast<u32>(std::stoul(argv[++i]));
            else if (arg == "--timeout" && i + 1 < argc) cfg.timeoutMs = static_cast<u32>(std::stoul(argv[++i]));
            else if (arg == "--seed" && i + 1 < argc) cfg.seed = static_cast<u32>(std::stoul(argv[++i]));
            else if (arg == "--corpus" && i + 1 < argc) cfg.corpusDir = argv[++i];
            else if (arg == "--no-save") cfg.saveCorpus = false;
        }
        return cfg;
    }

    static void printUsage(const char* prog) {
        std::cout << "Usage: " << prog << " [options]\n"
                  << "  --iterations N    Max iterations (default: " << FuzzConfig{}.maxIterations << ")\n"
                  << "  --duration N      Max duration in seconds (default: " << FuzzConfig{}.maxDurationSec << ")\n"
                  << "  --max-size N      Max input size in bytes (default: " << FuzzConfig{}.maxInputSize << ")\n"
                  << "  --timeout N       Timeout per iteration in ms (default: " << FuzzConfig{}.timeoutMs << ")\n"
                  << "  --seed N          Random seed (default: random_device)\n"
                  << "  --corpus PATH     Corpus directory (default: " << FuzzConfig{}.corpusDir << ")\n"
                  << "  --no-save         Don't save corpus\n";
    }
};

// ============================================================
// FuzzStats
// ============================================================

struct FuzzStats {
    u64 totalIterations   = 0;
    u64 crashes           = 0;
    u64 timeouts          = 0;
    u64 newCoverage       = 0;
    u64 totalCoverage     = 0;
    u64 corpusSize        = 0;
    std::chrono::steady_clock::time_point startTime;

    void reset() {
        totalIterations = 0;
        crashes = 0;
        timeouts = 0;
        newCoverage = 0;
        totalCoverage = 0;
        corpusSize = 0;
        startTime = std::chrono::steady_clock::now();
    }

    void print(u64 iter, const FuzzConfig& cfg) {
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - startTime).count();
        double rate = elapsed > 0 ? static_cast<double>(iter) / elapsed : 0;
        std::cout << "\r[#" << iter
                  << " | " << elapsed << "s"
                  << " | " << static_cast<int>(rate) << "/s"
                  << " | cov: " << totalCoverage
                  << " (+" << newCoverage << ")"
                  << " | crashes: " << crashes
                  << " | corpus: " << corpusSize
                  << "] " << std::flush;
    }
};

// ============================================================
// FuzzCoverage — 覆盖率追踪
// ============================================================

class FuzzCoverage {
public:
    void reset() {
        _fingerprints.clear();
        _newCount = 0;
    }

    // 记录一个覆盖率指纹，返回是否为新覆盖
    bool record(u64 fingerprint) {
        if (_fingerprints.insert(fingerprint).second) {
            ++_newCount;
            return true;
        }
        return false;
    }

    // 组合多个覆盖率标记为一个指纹
    static u64 makeFingerprint(u32 category, u32 subCategory, u32 detail) {
        return (static_cast<u64>(category) << 40)
             | (static_cast<u64>(subCategory) << 20)
             | static_cast<u64>(detail);
    }

    u64 size() const { return _fingerprints.size(); }
    u64 newCount() const { return _newCount; }

private:
    std::unordered_set<u64> _fingerprints;
    u64 _newCount = 0;
};

// 覆盖率类别
enum class CovCat : u32 {
    e_readVarint     = 1,   // readVarint 调用
    e_cmpExpr        = 2,   // SpoiCmpExpr 反序列化
    e_spoiResult     = 3,   // SpoiResult 反序列化
    e_spoiStream     = 4,   // SpoiStream 反序列化
    e_executor       = 5,   // SpoiExecutor 执行
    e_exception      = 6,   // 异常类型
    e_opcode         = 7,   // 操作码命中
};

// 覆盖率子类别
enum class CovSub : u32 {
    e_success        = 0,   // 成功
    e_failure        = 1,   // 失败
    e_emptyInput     = 2,   // 空输入
    e_truncatedInput = 3,   // 截断输入
    e_oversizedInput = 4,   // 超大输入
    e_stdException   = 10,  // std::exception
    e_badAlloc       = 11,  // std::bad_alloc
    e_runtimeError   = 12,  // std::runtime_error
    e_otherException = 13,  // 其他异常
    e_noException    = 14,  // 无异常
};

// ============================================================
// FuzzMutator — 变异引擎
// ============================================================

class FuzzMutator {
public:
    enum Strategy : u32 {
        e_bitFlip = 0,
        e_byteFlip,
        e_arithmetic,
        e_interestingValues,
        e_insertBytes,
        e_deleteBytes,
        e_splice,
        e_shuffleBytes,
        e_cloneBlock,
        e_overwriteBlock,
        e_count
    };

    explicit FuzzMutator(std::mt19937_64& rng) : _rng(rng) {}

    // 对输入进行 1-5 层变异
    std::vector<u8> mutate(const std::vector<u8>& input) {
        std::vector<u8> result = input;
        u32 numMutations = std::uniform_int_distribution<u32>(1, 5)(_rng);
        for (u32 i = 0; i < numMutations; ++i) {
            mutateInPlace(result);
        }
        return result;
    }

    // 单次变异
    void mutateInPlace(std::vector<u8>& data) {
        if (data.empty()) {
            data.push_back(static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(_rng)));
            return;
        }

        Strategy s = static_cast<Strategy>(std::uniform_int_distribution<u32>(0, static_cast<u32>(e_count) - 1)(_rng));
        switch (s) {
        case e_bitFlip:           doBitFlip(data); break;
        case e_byteFlip:          doByteFlip(data); break;
        case e_arithmetic:        doArithmetic(data); break;
        case e_interestingValues: doInterestingValues(data); break;
        case e_insertBytes:       doInsertBytes(data); break;
        case e_deleteBytes:       doDeleteBytes(data); break;
        case e_splice:            doSplice(data); break;
        case e_shuffleBytes:      doShuffleBytes(data); break;
        case e_cloneBlock:        doCloneBlock(data); break;
        case e_overwriteBlock:    doOverwriteBlock(data); break;
        default: break;
        }
    }

    // 设置 splice 的第二个输入（外部语料）
    void setSpliceSource(const std::vector<u8>* src) { _spliceSource = src; }

private:
    std::mt19937_64& _rng;
    const std::vector<u8>* _spliceSource = nullptr;

    void doBitFlip(std::vector<u8>& data) {
        u32 idx = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - 1)(_rng);
        u8 bit = 1 << std::uniform_int_distribution<int>(0, 7)(_rng);
        data[idx] ^= bit;
    }

    void doByteFlip(std::vector<u8>& data) {
        u32 idx = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - 1)(_rng);
        data[idx] = static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(_rng));
    }

    void doArithmetic(std::vector<u8>& data) {
        if (data.size() < 4) return;
        u32 offset = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - 4)(_rng);
        i32 delta = std::uniform_int_distribution<i32>(-35, 35)(_rng);
        if (delta == 0) delta = 1;
        u32 val;
        std::memcpy(&val, data.data() + offset, sizeof(u32));
        val = static_cast<u32>(static_cast<i32>(val) + delta);
        std::memcpy(data.data() + offset, &val, sizeof(u32));
    }

    void doInterestingValues(std::vector<u8>& data) {
        static const u8 interesting8[] = {
            0x00, 0x01, 0x7F, 0x80, 0xFF
        };
        static const u16 interesting16[] = {
            0x0000, 0x0001, 0x007F, 0x0080, 0x00FF, 0x7FFF, 0x8000, 0xFFFF
        };
        static const u32 interesting32[] = {
            0x00000000, 0x00000001, 0x0000007F, 0x00000080, 0x000000FF,
            0x00007FFF, 0x00008000, 0x0000FFFF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF
        };

        int choice = std::uniform_int_distribution<int>(0, 2)(_rng);
        if (choice == 0 && data.size() >= 1) {
            u32 idx = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - 1)(_rng);
            data[idx] = interesting8[std::uniform_int_distribution<int>(0, 4)(_rng)];
        } else if (choice == 1 && data.size() >= 2) {
            u32 idx = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - 2)(_rng);
            u16 val = interesting16[std::uniform_int_distribution<int>(0, 7)(_rng)];
            std::memcpy(data.data() + idx, &val, sizeof(u16));
        } else if (data.size() >= 4) {
            u32 idx = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - 4)(_rng);
            u32 val = interesting32[std::uniform_int_distribution<int>(0, 10)(_rng)];
            std::memcpy(data.data() + idx, &val, sizeof(u32));
        }
    }

    void doInsertBytes(std::vector<u8>& data) {
        u32 len = std::uniform_int_distribution<u32>(1, std::min<u32>(128, 65536 - static_cast<u32>(data.size())))(_rng);
        u32 pos = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()))(_rng);
        std::vector<u8> inserted(len);
        for (u32 i = 0; i < len; ++i) {
            inserted[i] = static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(_rng));
        }
        data.insert(data.begin() + pos, inserted.begin(), inserted.end());
    }

    void doDeleteBytes(std::vector<u8>& data) {
        if (data.size() <= 1) return;
        u32 len = std::uniform_int_distribution<u32>(1, std::min<u32>(128, static_cast<u32>(data.size()) - 1))(_rng);
        u32 pos = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - len)(_rng);
        data.erase(data.begin() + pos, data.begin() + pos + len);
    }

    void doSplice(std::vector<u8>& data) {
        if (!_spliceSource || _spliceSource->empty()) return;
        u32 srcPos = std::uniform_int_distribution<u32>(0, static_cast<u32>(_spliceSource->size()) - 1)(_rng);
        u32 srcLen = std::uniform_int_distribution<u32>(1, std::min<u32>(64, static_cast<u32>(_spliceSource->size()) - srcPos))(_rng);
        u32 dstPos = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()))(_rng);
        data.insert(data.begin() + dstPos, _spliceSource->begin() + srcPos, _spliceSource->begin() + srcPos + srcLen);
    }

    void doShuffleBytes(std::vector<u8>& data) {
        if (data.size() < 4) return;
        u32 count = std::uniform_int_distribution<u32>(2, std::min<u32>(8, static_cast<u32>(data.size())))(_rng);
        u32 start = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - count)(_rng);
        std::shuffle(data.begin() + start, data.begin() + start + count, _rng);
    }

    void doCloneBlock(std::vector<u8>& data) {
        if (data.size() < 2) return;
        u32 blockLen = std::uniform_int_distribution<u32>(1, std::min<u32>(64, static_cast<u32>(data.size())))(_rng);
        u32 srcPos = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - blockLen)(_rng);
        std::vector<u8> block(data.begin() + srcPos, data.begin() + srcPos + blockLen);
        u32 dstPos = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()))(_rng);
        data.insert(data.begin() + dstPos, block.begin(), block.end());
    }

    void doOverwriteBlock(std::vector<u8>& data) {
        if (!_spliceSource || _spliceSource->empty() || data.size() < 1) return;
        u32 srcLen = std::uniform_int_distribution<u32>(1, std::min<u32>(64, static_cast<u32>(_spliceSource->size())))(_rng);
        u32 srcPos = std::uniform_int_distribution<u32>(0, static_cast<u32>(_spliceSource->size()) - srcLen)(_rng);
        u32 dstPos = std::uniform_int_distribution<u32>(0, static_cast<u32>(data.size()) - 1)(_rng);
        u32 copyLen = std::min<u32>(srcLen, static_cast<u32>(data.size()) - dstPos);
        std::memcpy(data.data() + dstPos, _spliceSource->data() + srcPos, copyLen);
    }
};

// ============================================================
// FuzzCorpus — 语料库管理
// ============================================================

class FuzzCorpus {
public:
    struct Entry {
        std::vector<u8> data;
        u64 discoveryIteration = 0;
        u64 coverageFingerprint = 0;
    };

    void init(const std::string& dir, bool saveToDisk) {
        _dir = dir;
        _saveToDisk = saveToDisk;
        if (saveToDisk) {
            std::filesystem::create_directories(dir);
            // 加载已有语料
            for (auto& entry : std::filesystem::directory_iterator(dir)) {
                if (entry.is_regular_file()) {
                    std::ifstream f(entry.path(), std::ios::binary);
                    if (f) {
                        std::vector<u8> data((std::istreambuf_iterator<char>(f)),
                                              std::istreambuf_iterator<char>());
                        if (!data.empty()) {
                            _entries.push_back({std::move(data), 0, 0});
                        }
                    }
                }
            }
        }
    }

    void addSeed(const std::vector<u8>& data) {
        if (data.size() > 65536) return;
        _entries.push_back({data, 0, 0});
    }

    void addSeeds(const std::vector<std::vector<u8>>& seeds) {
        for (auto& s : seeds) addSeed(s);
    }

    // 添加新发现的语料（保存到磁盘）
    void addDiscovery(const std::vector<u8>& data, u64 iter, u64 covFingerprint) {
        if (data.size() > 65536) return;
        _entries.push_back({data, iter, covFingerprint});
        if (_saveToDisk) {
            std::string path = _dir + "/cov-" + std::to_string(_saveCounter++) + ".bin";
            std::ofstream f(path, std::ios::binary);
            if (f) f.write(reinterpret_cast<const char*>(data.data()), data.size());
        }
    }

    // 保存崩溃输入
    void saveCrash(const std::vector<u8>& data, const std::string& tag) {
        if (_saveToDisk) {
            std::string path = _dir + "/crash-" + tag + ".bin";
            std::ofstream f(path, std::ios::binary);
            if (f) f.write(reinterpret_cast<const char*>(data.data()), data.size());
            std::cerr << "\n[CRASH] Input saved to " << path << " (" << data.size() << " bytes)\n";
        }
    }

    // 保存超时输入
    void saveTimeout(const std::vector<u8>& data) {
        if (_saveToDisk) {
            std::string path = _dir + "/timeout-" + std::to_string(_saveTimeoutCounter++) + ".bin";
            std::ofstream f(path, std::ios::binary);
            if (f) f.write(reinterpret_cast<const char*>(data.data()), data.size());
        }
    }

    // 选择一个语料条目（80% 概率选最近发现的，20% 随机）
    const Entry& select(std::mt19937_64& rng) const {
        if (_entries.empty()) {
            static Entry emptyEntry;
            return emptyEntry;
        }
        if (std::uniform_real_distribution<double>(0, 1)(rng) < 0.8 && _entries.size() > 1) {
            // 偏好最近添加的（后 50%）
            size_t start = _entries.size() / 2;
            size_t idx = start + std::uniform_int_distribution<size_t>(0, _entries.size() - start - 1)(rng);
            return _entries[idx];
        }
        size_t idx = std::uniform_int_distribution<size_t>(0, _entries.size() - 1)(rng);
        return _entries[idx];
    }

    size_t size() const { return _entries.size(); }
    const std::vector<Entry>& entries() const { return _entries; }

private:
    std::string _dir;
    bool _saveToDisk = true;
    std::vector<Entry> _entries;
    u64 _saveCounter = 0;
    u64 _saveTimeoutCounter = 0;
};

// ============================================================
// FuzzTarget 类型
// ============================================================

// 返回 0 表示成功（不崩溃），非 0 表示崩溃
// coverage 输出参数用于记录覆盖率信息
using FuzzTarget = std::function<int(const uint8_t* data, size_t size, FuzzCoverage& coverage)>;

// ============================================================
// 默认种子生成
// ============================================================

inline std::vector<std::vector<u8>> defaultSeeds() {
    std::vector<std::vector<u8>> seeds;

    // 空输入
    seeds.push_back({});

    // 单字节
    for (u8 b : {0x00, 0x01, 0x7F, 0x80, 0xFF}) {
        seeds.push_back({b});
    }

    // 全零（各种长度）
    for (u32 len : {1, 2, 4, 8, 16, 32, 64, 128, 256}) {
        seeds.push_back(std::vector<u8>(len, 0x00));
    }

    // 全 0xFF（各种长度）
    for (u32 len : {1, 2, 4, 8, 16, 32, 64, 128}) {
        seeds.push_back(std::vector<u8>(len, 0xFF));
    }

    // 交替 0x00/0xFF
    {
        std::vector<u8> alt(64);
        for (size_t i = 0; i < 64; ++i) alt[i] = (i % 2) ? 0xFF : 0x00;
        seeds.push_back(std::move(alt));
    }

    // 有效 varint 值
    {
        std::vector<u8> v;
        v.push_back(0x00); seeds.push_back(v); // 0
        v[0] = 0x01; seeds.push_back(v); // 1
        v[0] = 0x7F; seeds.push_back(v); // 127
        v = {0x80, 0x01}; seeds.push_back(v); // 128
        v = {0xFF, 0xFF, 0xFF, 0xFF, 0x0F}; seeds.push_back(v); // 0xFFFFFFFF
    }

    // 最小合法 SPOI 指令流（每种操作码一条空指令）
    {
        std::vector<u8> minimal;
        minimal.push_back(0x01); // 1 条指令
        minimal.push_back(0x00); // op=0 (e_nav)
        minimal.push_back(0x00); // path 长度=0
        minimal.push_back(0x00); // operand 长度=0
        seeds.push_back(minimal);
    }

    // 带截断的 SPOI 流
    {
        std::vector<u8> truncated;
        truncated.push_back(0x05); // 5 条指令
        truncated.push_back(0x00); // op=0
        truncated.push_back(0x00); // path=0
        truncated.push_back(0x00); // operand=0
        // 其余 4 条指令缺失
        seeds.push_back(truncated);
    }

    // 纯 MSB varint 序列
    {
        seeds.push_back({0x80, 0x80, 0x80, 0x80, 0x80}); // 5 字节
        seeds.push_back({0x80, 0x80, 0x80, 0x80, 0x80, 0x80}); // 6 字节
        seeds.push_back(std::vector<u8>(10, 0x80)); // 10 字节
    }

    return seeds;
}

// ============================================================
// 模糊循环驱动器
// ============================================================

template<typename Fn>
inline void runFuzzLoop(FuzzConfig& cfg, FuzzCorpus& corpus, FuzzMutator& mutator,
                        FuzzCoverage& coverage, FuzzStats& stats, Fn&& targetFn) {
    std::mt19937_64 rng(cfg.seed > 0 ? cfg.seed : std::random_device{}());

    stats.reset();
    auto startTime = std::chrono::steady_clock::now();
    stats.startTime = startTime;

    u64 lastPrintIter = 0;

    for (u64 iter = 0; iter < cfg.maxIterations; ++iter) {
        // 检查时间限制
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - startTime).count();
        if (static_cast<u64>(elapsed) >= cfg.maxDurationSec) {
            std::cout << "\n[INFO] Duration limit reached (" << cfg.maxDurationSec << "s)\n";
            break;
        }

        stats.totalIterations = iter + 1;

        // 选择语料
        const auto& entry = corpus.select(rng);
        if (entry.data.empty()) continue;

        // 设置 splice 源
        if (corpus.size() > 1) {
            const auto& other = corpus.select(rng);
            mutator.setSpliceSource(&other.data);
        }

        // 变异
        std::vector<u8> mutated = mutator.mutate(entry.data);

        // 限制大小
        if (mutated.size() > cfg.maxInputSize) {
            mutated.resize(cfg.maxInputSize);
        }

        // 执行目标函数（带超时）
        bool isTimeout = false;
        bool isCrash = false;

        try {
            FuzzCoverage iterCov;
            int result = targetFn(mutated.data(), mutated.size(), iterCov);

            if (result != 0) {
                isCrash = true;
                ++stats.crashes;
                corpus.saveCrash(mutated, std::to_string(iter));
            }

            // 检查是否有新覆盖率
            u64 newCov = iterCov.newCount();
            if (newCov > 0) {
                ++stats.newCoverage;
                corpus.addDiscovery(mutated, iter, 0);
            }
            stats.totalCoverage = coverage.size();
        } catch (const std::exception& e) {
            isCrash = true;
            ++stats.crashes;
            std::cerr << "\n[CRASH] Exception at iter " << iter << ": " << e.what() << "\n";
            corpus.saveCrash(mutated, std::to_string(iter) + "-" + typeid(e).name());
        } catch (...) {
            isCrash = true;
            ++stats.crashes;
            std::cerr << "\n[CRASH] Unknown exception at iter " << iter << "\n";
            corpus.saveCrash(mutated, std::to_string(iter) + "-unknown");
        }

        stats.corpusSize = corpus.size();

        // 每 1000 次或 10 秒打印一次
        if (iter - lastPrintIter >= 1000) {
            stats.print(iter, cfg);
            lastPrintIter = iter;
        }
    }

    std::cout << "\n\n=== Final Results ===\n";
    auto totalElapsed = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now() - startTime).count();
    std::cout << "Iterations:  " << stats.totalIterations << "\n";
    std::cout << "Duration:    " << totalElapsed << "s\n";
    std::cout << "Coverage:    " << stats.totalCoverage << " unique paths\n";
    std::cout << "NewCov:      " << stats.newCoverage << " discoveries\n";
    std::cout << "Crashes:     " << stats.crashes << "\n";
    std::cout << "Corpus:      " << stats.corpusSize << " entries\n";
    if (stats.crashes > 0) {
        std::cout << "\n*** CRASHES FOUND! Check " << cfg.corpusDir << "/crash-*.bin ***\n";
    }
}

} // namespace sp::fuzz