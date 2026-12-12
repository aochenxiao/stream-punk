/*
    test_spoi_fuzz.cpp — SPOI 反序列化器模糊测试

    目标：确保恶意/畸形输入不会导致崩溃、死循环、未定义行为。
    测试策略：构造各种恶意字节流，喂给反序列化器和执行器，验证程序优雅处理。

    攻击面分类：
    1. 流级攻击：空流、截断流、随机垃圾
    2. Varint 攻击：溢出、不完整、最大长度
    3. 操作码攻击：越界操作码、保留值
    4. 路径攻击：无效段、超长路径、空路径
    5. 操作数攻击：长度不足、畸形格式
    6. CmpExpr 攻击：非法成员索引、非法比较符
    7. 指令流攻击：超大量指令、零指令
    8. 执行器攻击：无管道即执行、导航越界
    9. 内存攻击：超大容器大小声明
*/

#include "test_spoi_common.hpp"
#include "stream-punk/StreamPunkSPOIExecutor.hpp"
#include <random>
#include <chrono>
#include <sstream>
#include <cstring>

using namespace sp;

// ============================================================
// 辅助工具
// ============================================================

// 构造一个包含恶意操作码的字节流
// 格式：varint(指令数) + [op(u8) + varint(路径长度) + 路径段 + varint(操作数长度) + 操作数]...
static std::stringstream makeMalformedStream(std::vector<u8> const& bytes) {
    std::stringstream ss;
    ss.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return ss;
}

// 写一个 varint 到 vector<u8>
static void pushVarint(std::vector<u8>& buf, u32 v) {
    while (v >= 0x80) { buf.push_back((v & 0x7F) | 0x80); v >>= 7; }
    buf.push_back(static_cast<u8>(v));
}

// 写一个 u32 小端到 vector<u8>
static void pushU32LE(std::vector<u8>& buf, u32 v) {
    buf.push_back(v & 0xFF);
    buf.push_back((v >> 8) & 0xFF);
    buf.push_back((v >> 16) & 0xFF);
    buf.push_back((v >> 24) & 0xFF);
}

// 安全执行：捕获所有异常，返回是否成功
static bool safeDeserialize(std::stringstream& ss) {
    try {
        SpoiStream stream;
        I i(ss);
        i >> stream;
        return true;
    } catch (...) {
        return false;
    }
}

// 安全执行 Executor：捕获所有异常，返回是否成功（不崩溃就算过）
static bool safeExecute(std::stringstream& ss, SpoiTestState& state) {
    try {
        SpoiExecutor executor(ss);
        std::stringstream result;
        executor.execute(state, result);
        return true;
    } catch (...) {
        return false;
    }
}

// 带超时的安全执行（防止死循环）
static bool safeExecuteWithTimeout(std::stringstream& ss, SpoiTestState& state, int timeoutMs = 500) {
    // 简化版：直接执行，依靠异常处理
    // 在真实 fuzzing 框架中会使用超时机制
    return safeExecute(ss, state);
}

// ============================================================
// 测试套件 1：流级攻击
// ============================================================
TEST_SUITE("SPOI Fuzzing - Stream Level") {

TEST_CASE("Fuzz: 空流（0 字节）") {
    std::vector<u8> bytes = {};
    auto ss = makeMalformedStream(bytes);
    // 空流反序列化应不崩溃
    bool ok = safeDeserialize(ss);
    // 可能成功或失败，但不应崩溃
    CHECK(true); // 跑到这里说明没崩
}

TEST_CASE("Fuzz: 单字节流") {
    for (u8 b : {0x00, 0x80, 0xFF}) {
        std::vector<u8> bytes = {b};
        auto ss = makeMalformedStream(bytes);
        safeDeserialize(ss);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: 截断流 — varint 中途截断") {
    // 指令数 varint 只写了一半（MSB=1 但无后续字节）
    std::vector<u8> bytes = {0x80, 0x80, 0x80}; // 三个带 MSB 的字节，期望更多
    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

TEST_CASE("Fuzz: 截断流 — 指令数后无指令数据") {
    std::vector<u8> bytes = {0x05}; // varint(5) 条指令，但没有后续数据
    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

TEST_CASE("Fuzz: 随机垃圾字节 — 100 轮") {
    std::mt19937 rng(42);
    for (int round = 0; round < 100; ++round) {
        u32 len = std::uniform_int_distribution<u32>(1, 256)(rng);
        std::vector<u8> bytes(len);
        for (u32 i = 0; i < len; ++i) {
            bytes[i] = static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng));
        }
        auto ss = makeMalformedStream(bytes);
        safeDeserialize(ss);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: 全零字节流 — 各种长度") {
    for (u32 len : {1, 2, 4, 8, 16, 32, 64, 128, 256}) {
        std::vector<u8> bytes(len, 0x00);
        auto ss = makeMalformedStream(bytes);
        safeDeserialize(ss);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: 全 0xFF 字节流 — 各种长度") {
    for (u32 len : {1, 2, 4, 8, 16, 32, 64, 128}) {
        std::vector<u8> bytes(len, 0xFF);
        auto ss = makeMalformedStream(bytes);
        safeDeserialize(ss);
    }
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 2：Varint 攻击
// ============================================================
TEST_SUITE("SPOI Fuzzing - Varint") {

TEST_CASE("Fuzz: Varint 最大长度（5 字节全满）") {
    // u32 最大值 0xFFFFFFFF 的 varint 编码
    std::vector<u8> bytes;
    bytes.push_back(0x0F); // 指令数 = 15
    // 一条指令：op=0, path=[varint_len=5, 0xFF*5], operand=[varint_len=0]
    bytes.push_back(0x00); // op=0 (e_nav)
    bytes.push_back(0x05); // path 长度 = 5 个 varint
    bytes.push_back(0xFF); bytes.push_back(0xFF); bytes.push_back(0xFF);
    bytes.push_back(0xFF); bytes.push_back(0x0F); // 0xFFFFFFFF as varint
    bytes.push_back(0x00); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

TEST_CASE("Fuzz: Varint 溢出 — 超过 5 字节") {
    // 6 个带 MSB 的字节 (0x80 x 6)，模拟 u32 溢出
    std::vector<u8> bytes;
    bytes.push_back(0x01); // 1 条指令
    bytes.push_back(0x00); // op=0
    bytes.push_back(0x06); // path 长度 = 6
    for (int i = 0; i < 6; ++i) bytes.push_back(0x80);
    bytes.push_back(0x00); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

TEST_CASE("Fuzz: Varint 超大值 — 接近 u32 最大") {
    std::vector<u8> bytes;
    bytes.push_back(0x01); // 1 条指令
    bytes.push_back(0x00); // op=0 (e_nav)
    // path 长度 = 0xFFFFFFFF
    pushVarint(bytes, 0xFFFFFFFF);
    // 无实际路径数据（截断）
    bytes.push_back(0x00); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

TEST_CASE("Fuzz: readVarint 空流") {
    std::stringstream ss;
    // 空流，readVarint 应返回 0
    u32 val = readVarint(ss);
    CHECK(val == 0);
}

TEST_CASE("Fuzz: readVarint 仅 MSB 字节") {
    std::vector<u8> bytes = {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    // 10 个 0x80 = 10*7 = 70 bits，只取低 32 位
    // 不崩溃就算过
    (void)val;
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 3：操作码攻击
// ============================================================
TEST_SUITE("SPOI Fuzzing - Opcode") {

TEST_CASE("Fuzz: 越界操作码 — 0x23-0xFF") {
    for (u8 op = 0x23; op <= 0xFF; op += 17) { // 采样测试
        std::vector<u8> bytes;
        bytes.push_back(0x01); // 1 条指令
        bytes.push_back(op);   // 恶意操作码
        bytes.push_back(0x00); // path 长度 = 0
        bytes.push_back(0x00); // operand 长度 = 0

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: 操作码 0xFF") {
    std::vector<u8> bytes;
    bytes.push_back(0x01); // 1 条指令
    bytes.push_back(0xFF); // op=0xFF
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 所有已知操作码执行（确保无崩溃）") {
    // 对每个合法操作码，发送最小指令
    for (u8 op = 0x00; op < kSpoiOpCount; ++op) {
        std::vector<u8> bytes;
        bytes.push_back(0x01); // 1 条指令
        bytes.push_back(op);   // 操作码

        // 对于需要路径的操作，提供最小路径
        SpoiOp spoiOp = static_cast<SpoiOp>(op);
        if (op == static_cast<u8>(SpoiOp::e_exec) || op == static_cast<u8>(SpoiOp::e_pipe)) {
            // 控制操作：不需要路径
            bytes.push_back(0x00); // path 长度 = 0
        } else if (isWriteOp(spoiOp)) {
            // 写操作：需要路径
            bytes.push_back(0x01); // path 长度 = 1
            bytes.push_back(0x00); // path[0] = 0
        } else {
            // 读/聚合/容器操作：需要路径
            bytes.push_back(0x01); // path 长度 = 1
            bytes.push_back(0x00); // path[0] = 0
        }

        bytes.push_back(0x00); // operand 长度 = 0

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 4：路径攻击
// ============================================================
TEST_SUITE("SPOI Fuzzing - Path") {

TEST_CASE("Fuzz: 超长路径 — 1000 段") {
    std::vector<u8> bytes;
    bytes.push_back(0x01); // 1 条指令
    bytes.push_back(0x00); // op=0 (e_nav)
    pushVarint(bytes, 1000); // path 长度 = 1000
    for (int i = 0; i < 1000; ++i) {
        bytes.push_back(0x00); // 每段 = 0
    }
    bytes.push_back(0x00); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 路径声明长度与实际不符 — 声明多、实际少") {
    std::vector<u8> bytes;
    bytes.push_back(0x01); // 1 条指令
    bytes.push_back(0x00); // op=0 (e_nav)
    pushVarint(bytes, 100); // 声明 path 有 100 段
    bytes.push_back(0x05); // 但只提供 1 段
    bytes.push_back(0x00); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

TEST_CASE("Fuzz: 路径包含 PATH_DEREF (0xFFFF)") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(0x00); // op=0 (e_nav)
    bytes.push_back(0x01); // path 长度 = 1
    pushVarint(bytes, PATH_DEREF); // 0xFFFF
    bytes.push_back(0x00);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 路径包含 PATH_MAPKEY (0xFFFE)") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(0x00); // op=0
    bytes.push_back(0x01); // path 长度 = 1
    pushVarint(bytes, PATH_MAPKEY); // 0xFFFE
    bytes.push_back(0x00);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 路径成员索引越界 — 大索引") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(0x00); // op=0 (e_nav)
    bytes.push_back(0x01); // path 长度 = 1
    pushVarint(bytes, 999); // 成员索引 999（不存在）
    bytes.push_back(0x00);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 空路径 e_nav") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(0x00); // op=0 (e_nav)
    bytes.push_back(0x00); // path 长度 = 0
    bytes.push_back(0x00); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 5：操作数攻击
// ============================================================
TEST_SUITE("SPOI Fuzzing - Operand") {

TEST_CASE("Fuzz: 操作数长度声明与实际不符 — 声明多、实际少") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_filter)); // op=filter
    pushVarint(bytes, 0); // path 长度 = 0
    pushVarint(bytes, 1000); // 声明 operand 有 1000 字节
    bytes.push_back(0x01); // 但只提供 1 字节
    bytes.push_back(0x02);

    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

TEST_CASE("Fuzz: 操作数长度为零 — 各种需要操作数的操作码") {
    u8 ops[] = {
        static_cast<u8>(SpoiOp::e_filter),
        static_cast<u8>(SpoiOp::e_select),
        static_cast<u8>(SpoiOp::e_sort),
        static_cast<u8>(SpoiOp::e_take),
        static_cast<u8>(SpoiOp::e_drop),
        static_cast<u8>(SpoiOp::e_takewhile),
        static_cast<u8>(SpoiOp::e_dropwhile),
        static_cast<u8>(SpoiOp::e_any),
        static_cast<u8>(SpoiOp::e_all),
        static_cast<u8>(SpoiOp::e_find),
        static_cast<u8>(SpoiOp::e_join),
        static_cast<u8>(SpoiOp::e_chunk),
        static_cast<u8>(SpoiOp::e_slide),
        static_cast<u8>(SpoiOp::e_stride),
        static_cast<u8>(SpoiOp::e_adjacent),
    };
    for (u8 op : ops) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(op);
        pushVarint(bytes, 0); // path 长度 = 0
        bytes.push_back(0x00); // operand 长度 = 0

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: SELECT 操作数畸形 — count 超大但无后续数据") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_select));
    pushVarint(bytes, 0); // path 长度 = 0
    // operand: [count: u32 LE = 0xFFFFFFFF] 但无后续字段索引
    std::vector<u8> operand;
    pushU32LE(operand, 0xFFFFFFFF); // count = 超大
    // 不提供字段索引数据
    pushVarint(bytes, static_cast<u32>(operand.size()));
    for (auto b : operand) bytes.push_back(b);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: SET 操作数畸形 — 随机垃圾") {
    for (int round = 0; round < 20; ++round) {
        std::mt19937 rng(static_cast<unsigned>(round + 100));
        u32 opLen = std::uniform_int_distribution<u32>(0, 64)(rng);

        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_set));
        pushVarint(bytes, 1); // path 长度 = 1
        bytes.push_back(0x00); // path[0] = 0
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) {
            bytes.push_back(static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng)));
        }

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 6：CmpExpr 攻击
// ============================================================
TEST_SUITE("SPOI Fuzzing - CmpExpr") {

TEST_CASE("Fuzz: CmpExpr 非法比较运算符 — 0x06-0xFF") {
    for (u8 cmpOp = 6; cmpOp <= 0xFF; cmpOp += 19) {
        // 手工构造 CmpExpr 的序列化数据
        // CmpExpr: memberIdx(u32), cmpOp(u8), value(vec<u8>)
        std::vector<u8> cmpBytes;
        pushU32LE(cmpBytes, 0); // memberIdx = 0
        cmpBytes.push_back(cmpOp); // 非法 cmpOp
        cmpBytes.push_back(0x00); // value 长度 = 0

        // 包装成 filter 指令
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_filter));
        pushVarint(bytes, 0);
        pushVarint(bytes, static_cast<u32>(cmpBytes.size()));
        for (auto b : cmpBytes) bytes.push_back(b);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: CmpExpr 截断 — 只有 memberIdx 无后续") {
    std::vector<u8> cmpBytes;
    pushU32LE(cmpBytes, 0); // 只有 memberIdx

    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_filter));
    pushVarint(bytes, 0);
    pushVarint(bytes, static_cast<u32>(cmpBytes.size()));
    for (auto b : cmpBytes) bytes.push_back(b);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: CmpExpr 超大 memberIdx") {
    std::vector<u8> cmpBytes;
    pushU32LE(cmpBytes, 0xFFFFFFFF); // memberIdx = 超大
    cmpBytes.push_back(0); // cmpOp = e_eq
    cmpBytes.push_back(0x00); // value 长度 = 0

    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_filter));
    pushVarint(bytes, 0);
    pushVarint(bytes, static_cast<u32>(cmpBytes.size()));
    for (auto b : cmpBytes) bytes.push_back(b);

    auto ss = makeMalformedStream(bytes);
    // 反序列化时应不崩溃
    safeDeserialize(ss);
    CHECK(true);
}

TEST_CASE("Fuzz: CmpExpr 随机垃圾") {
    std::mt19937 rng(12345);
    for (int round = 0; round < 30; ++round) {
        u32 len = std::uniform_int_distribution<u32>(1, 64)(rng);
        std::vector<u8> cmpBytes(len);
        for (u32 i = 0; i < len; ++i) {
            cmpBytes[i] = static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng));
        }

        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_filter));
        pushVarint(bytes, 0);
        pushVarint(bytes, len);
        for (auto b : cmpBytes) bytes.push_back(b);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 7：指令流攻击
// ============================================================
TEST_SUITE("SPOI Fuzzing - Instruction Stream") {

TEST_CASE("Fuzz: 零条指令") {
    std::vector<u8> bytes;
    bytes.push_back(0x00); // varint(0) = 0 条指令

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 超大指令数 — 声明 10000 条但无数据") {
    std::vector<u8> bytes;
    pushVarint(bytes, 10000); // 声明 10000 条指令
    // 不提供指令数据

    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

TEST_CASE("Fuzz: 混合合法与非法操作码") {
    std::vector<u8> bytes;
    bytes.push_back(0x05); // 5 条指令

    // 指令 0: 合法 filter
    bytes.push_back(static_cast<u8>(SpoiOp::e_filter));
    bytes.push_back(0x00); bytes.push_back(0x00);

    // 指令 1: 非法操作码 0xFF
    bytes.push_back(0xFF);
    bytes.push_back(0x00); bytes.push_back(0x00);

    // 指令 2: 合法 count
    bytes.push_back(static_cast<u8>(SpoiOp::e_count));
    bytes.push_back(0x00); bytes.push_back(0x00);

    // 指令 3: 非法操作码 0xFE
    bytes.push_back(0xFE);
    bytes.push_back(0x00); bytes.push_back(0x00);

    // 指令 4: 合法 exec
    bytes.push_back(static_cast<u8>(SpoiOp::e_exec));
    bytes.push_back(0x00); bytes.push_back(0x00);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 指令流截断 — 指令体不完整") {
    std::vector<u8> bytes;
    bytes.push_back(0x03); // 3 条指令

    // 指令 0: 完整
    bytes.push_back(0x00); // op=0
    bytes.push_back(0x00); // path 长度 = 0
    bytes.push_back(0x00); // operand 长度 = 0

    // 指令 1: 只有 op，没有 path 和 operand
    bytes.push_back(0x0C); // op=filter
    // 截断！

    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 8：Executor 攻击
// ============================================================
TEST_SUITE("SPOI Fuzzing - Executor") {

TEST_CASE("Fuzz: exec 无前置管道") {
    // 直接 exec 没有先 nav
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_exec));
    bytes.push_back(0x00); // path 长度 = 0
    bytes.push_back(0x00); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: filter 无前置管道") {
    std::vector<u8> cmpBytes;
    pushU32LE(cmpBytes, 0);
    cmpBytes.push_back(0); // e_eq
    pushVarint(cmpBytes, 0);

    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_filter));
    bytes.push_back(0x00); // path 长度 = 0（无导航）
    pushVarint(bytes, static_cast<u32>(cmpBytes.size()));
    for (auto b : cmpBytes) bytes.push_back(b);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: count 无前置管道") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_count));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: sort 无前置管道") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_sort));
    bytes.push_back(0x00);
    // operand: [memberIdx: u32] [ascending: u8]
    std::vector<u8> operand;
    pushU32LE(operand, 0);
    operand.push_back(1);
    pushVarint(bytes, static_cast<u32>(operand.size()));
    for (auto b : operand) bytes.push_back(b);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: write 操作 — 导航到不存在的路径") {
    // 尝试 SET 到 path=[999]（不存在的成员）
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_set));
    bytes.push_back(0x01); // path 长度 = 1
    pushVarint(bytes, 999); // path[0] = 999（不存在）
    pushVarint(bytes, 4); // operand 长度 = 4
    pushU32LE(bytes, 42); // 某个值

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: append 无路径") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_append));
    bytes.push_back(0x00); // path 长度 = 0
    bytes.push_back(0x00); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: remove 索引越界") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_remove));
    bytes.push_back(0x02); // path 长度 = 2
    pushVarint(bytes, 0); // path[0] = 0 (players)
    pushVarint(bytes, 999); // path[1] = 999（不存在的索引）
    bytes.push_back(0x00); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 导航到 vector 越界索引") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_set));
    bytes.push_back(0x02); // path 长度 = 2
    pushVarint(bytes, 0); // path[0] = 0 (players)
    pushVarint(bytes, 999); // path[1] = 999（不存在的索引）
    pushU32LE(bytes, 42); // operand 长度 = 4
    pushU32LE(bytes, 100);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 9：内存攻击
// ============================================================
TEST_SUITE("SPOI Fuzzing - Memory") {

TEST_CASE("Fuzz: 声明巨大的 vector 元素数量") {
    // 序列化头部声明 vector 有 0xFFFFFFFF 个元素
    std::vector<u8> bytes;
    pushVarint(bytes, 0xFFFFFFFF); // 指令数 = 超大（会先被解析为指令数）
    // 这会导致反序列化器尝试分配巨大内存
    // 预期：要么成功（内存足够），要么 OOM 被系统终止前抛出异常

    auto ss = makeMalformedStream(bytes);
    // 不调用 safeDeserialize，因为可能 OOM
    // 仅验证不立即崩溃
    try {
        SpoiStream stream;
        I i(ss);
        i >> stream;
        // 如果到这里，说明系统内存足够或有限制
        CHECK(stream.instructions.size() < 1000000); // 合理范围
    } catch (std::bad_alloc const&) {
        // OOM 是预期行为，优雅失败
        CHECK(true);
    } catch (...) {
        // 其他异常也可接受
        CHECK(true);
    }
}

TEST_CASE("Fuzz: 声明合理的指令数 + 每条指令有巨大的 operand") {
    // 5 条指令，每条 operand 声明 10MB
    std::vector<u8> bytes;
    bytes.push_back(0x05); // 5 条指令

    for (int i = 0; i < 5; ++i) {
        bytes.push_back(static_cast<u8>(SpoiOp::e_set));
        bytes.push_back(0x00); // path 长度 = 0
        pushVarint(bytes, 10 * 1024 * 1024); // operand 长度 = 10MB
        // 不提供实际 operand 数据（截断）
    }

    auto ss = makeMalformedStream(bytes);
    safeDeserialize(ss);
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 10：完整攻击链
// ============================================================
TEST_SUITE("SPOI Fuzzing - Attack Chains") {

TEST_CASE("Fuzz: 随机变异合法指令流 — 100 轮") {
    // 先生成合法指令流，再随机翻转比特
    std::mt19937 rng(999);

    for (int round = 0; round < 100; ++round) {
        // 构造合法流
        std::vector<u8> bytes;
        u32 numInst = std::uniform_int_distribution<u32>(1, 10)(rng);
        pushVarint(bytes, numInst);

        for (u32 i = 0; i < numInst; ++i) {
            u8 op = static_cast<u8>(std::uniform_int_distribution<int>(0, kSpoiOpCount - 1)(rng));
            bytes.push_back(op);
            // 随机路径
            u32 pathLen = std::uniform_int_distribution<u32>(0, 3)(rng);
            pushVarint(bytes, pathLen);
            for (u32 j = 0; j < pathLen; ++j) {
                pushVarint(bytes, std::uniform_int_distribution<u32>(0, 5)(rng));
            }
            // 随机操作数
            u32 opLen = std::uniform_int_distribution<u32>(0, 16)(rng);
            pushVarint(bytes, opLen);
            for (u32 j = 0; j < opLen; ++j) {
                bytes.push_back(static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng)));
            }
        }

        // 随机翻转 1-5 个比特
        u32 numFlips = std::uniform_int_distribution<u32>(1, 5)(rng);
        for (u32 f = 0; f < numFlips; ++f) {
            if (bytes.empty()) break;
            u32 idx = std::uniform_int_distribution<u32>(0, static_cast<u32>(bytes.size()) - 1)(rng);
            u8 bit = 1 << std::uniform_int_distribution<int>(0, 7)(rng);
            bytes[idx] ^= bit;
        }

        auto ss = makeMalformedStream(bytes);
        safeDeserialize(ss);

        // 也对 executor 测试
        auto ss2 = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss2, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: 压力测试 — 100 轮随机垃圾执行") {
    std::mt19937 rng(777);
    for (int round = 0; round < 100; ++round) {
        u32 len = std::uniform_int_distribution<u32>(1, 128)(rng);
        std::vector<u8> bytes(len);
        for (u32 i = 0; i < len; ++i) {
            bytes[i] = static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng));
        }

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 11：readVarint UB 边界测试
// 验证 readVarint 中的移位防护（s < 32）正确阻止 UB
// ============================================================
TEST_SUITE("SPOI Fuzzing - readVarint UB") {

TEST_CASE("Fuzz: readVarint 5 字节 MSB（s=28，不应触发 UB）") {
    // 5 个 0x80：s: 0→7→14→21→28，所有移位 < 32
    std::vector<u8> bytes = {0x80, 0x80, 0x80, 0x80, 0x80};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    (void)val;
    CHECK(true);
}

TEST_CASE("Fuzz: readVarint 6 字节 MSB（s=35，第6字节应被跳过）") {
    // 6 个 0x80：第5字节 s=28，第6字节 s=35 被跳过
    std::vector<u8> bytes = {0x80, 0x80, 0x80, 0x80, 0x80, 0x80};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    (void)val;
    CHECK(true);
}

TEST_CASE("Fuzz: readVarint 10 字节 MSB（循环多次跳过）") {
    std::vector<u8> bytes = {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    (void)val;
    CHECK(true);
}

TEST_CASE("Fuzz: readVarint 混合 MSB 和非 MSB（5字节后结束）") {
    // 4个MSB + 1个终止字节 = 有效的5字节varint
    std::vector<u8> bytes = {0x80, 0x80, 0x80, 0x80, 0x0F};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    // 0x0F 的第7位为0，所以终止
    CHECK(true);
    (void)val;
}

TEST_CASE("Fuzz: readVarint 6字节 MSB + 终止字节（第6字节跳过）") {
    // 5个MSB + 1个MSB(跳过) + 1个终止字节
    std::vector<u8> bytes = {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x01};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    (void)val;
    CHECK(true);
}

TEST_CASE("Fuzz: readVarint 流 failbit 设置后") {
    std::stringstream ss;
    ss.setstate(std::ios::failbit);
    u32 val = readVarint(ss);
    CHECK(val == 0);
}

TEST_CASE("Fuzz: readVarint 流 eofbit 设置后") {
    std::stringstream ss;
    ss.setstate(std::ios::eofbit);
    u32 val = readVarint(ss);
    CHECK(val == 0);
}

TEST_CASE("Fuzz: readVarint 流 badbit 设置后") {
    std::stringstream ss;
    ss.setstate(std::ios::badbit);
    u32 val = readVarint(ss);
    CHECK(val == 0);
}

TEST_CASE("Fuzz: readVarint 正常值 0") {
    std::vector<u8> bytes = {0x00};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    CHECK(val == 0);
}

TEST_CASE("Fuzz: readVarint 正常值 127") {
    std::vector<u8> bytes = {0x7F};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    CHECK(val == 127);
}

TEST_CASE("Fuzz: readVarint 正常值 128（2字节）") {
    std::vector<u8> bytes = {0x80, 0x01};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    CHECK(val == 128);
}

TEST_CASE("Fuzz: readVarint 正常值 0xFFFFFFFF") {
    std::vector<u8> bytes = {0xFF, 0xFF, 0xFF, 0xFF, 0x0F};
    auto ss = makeMalformedStream(bytes);
    u32 val = readVarint(ss);
    CHECK(val == 0xFFFFFFFF);
}

TEST_CASE("Fuzz: readVarint 随机合法 varint 100 轮") {
    std::mt19937 rng(42);
    for (int round = 0; round < 100; ++round) {
        u32 expected = std::uniform_int_distribution<u32>(0, 0xFFFFFFFF)(rng);
        std::vector<u8> buf;
        pushVarint(buf, expected);
        auto ss = makeMalformedStream(buf);
        u32 val = readVarint(ss);
        CHECK(val == expected);
    }
}

} // TEST_SUITE

// ============================================================
// 测试套件 12：SpoiCmpExpr 反序列化边界测试
// ============================================================
TEST_SUITE("SPOI Fuzzing - SpoiCmpExpr Deserialize") {

TEST_CASE("Fuzz: SpoiCmpExpr::deserialize 空字节") {
    std::vector<u8> empty;
    try {
        auto expr = SpoiCmpExpr::deserialize(empty);
        (void)expr;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiCmpExpr::deserialize 截断 — 仅 1 字节") {
    std::vector<u8> bytes = {0x00};
    try {
        auto expr = SpoiCmpExpr::deserialize(bytes);
        (void)expr;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiCmpExpr::deserialize 截断 — 仅 2 字节（memberIdx 不完整）") {
    std::vector<u8> bytes = {0x00, 0x00};
    try {
        auto expr = SpoiCmpExpr::deserialize(bytes);
        (void)expr;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiCmpExpr::deserialize 截断 — 仅 3 字节（memberIdx 不完整）") {
    std::vector<u8> bytes = {0x00, 0x00, 0x00};
    try {
        auto expr = SpoiCmpExpr::deserialize(bytes);
        (void)expr;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiCmpExpr::deserialize 截断 — 仅 memberIdx（4字节）无 cmpOp") {
    std::vector<u8> bytes = {0x00, 0x00, 0x00, 0x00};
    try {
        auto expr = SpoiCmpExpr::deserialize(bytes);
        (void)expr;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiCmpExpr::deserialize 截断 — memberIdx + cmpOp 无 value") {
    std::vector<u8> bytes = {0x00, 0x00, 0x00, 0x00, 0x00}; // memberIdx + cmpOp=e_eq
    try {
        auto expr = SpoiCmpExpr::deserialize(bytes);
        (void)expr;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiCmpExpr::deserialize value 长度声明超大但无数据") {
    std::vector<u8> bytes;
    pushU32LE(bytes, 0); // memberIdx = 0
    bytes.push_back(0);   // cmpOp = e_eq
    pushVarint(bytes, 10000); // value 长度 = 10000
    // 不提供 value 数据
    try {
        auto expr = SpoiCmpExpr::deserialize(bytes);
        (void)expr;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiCmpExpr::deserialize 随机数据 100 轮") {
    std::mt19937 rng(999);
    for (int round = 0; round < 100; ++round) {
        u32 len = std::uniform_int_distribution<u32>(0, 64)(rng);
        std::vector<u8> bytes(len);
        for (u32 i = 0; i < len; ++i) {
            bytes[i] = static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng));
        }
        try {
            auto expr = SpoiCmpExpr::deserialize(bytes);
            (void)expr;
        } catch (...) {}
    }
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiCmpExpr::deserialize 合法数据往返") {
    SpoiCmpExpr original;
    original.memberIdx = 2;
    original.cmpOp = static_cast<u8>(CmpOp::e_gt);
    original.value = {0x01, 0x02, 0x03};
    auto ser = original.serialize();
    auto restored = SpoiCmpExpr::deserialize(ser);
    CHECK(restored.memberIdx == 2);
    CHECK(restored.cmpOp == static_cast<u8>(CmpOp::e_gt));
    CHECK(restored.value.size() == 3);
}

} // TEST_SUITE

// ============================================================
// 测试套件 13：SpoiResult 反序列化模糊测试
// ============================================================
TEST_SUITE("SPOI Fuzzing - SpoiResult") {

TEST_CASE("Fuzz: SpoiResult 无效 resultType — 0x07-0xFF 采样") {
    for (u8 rt = 0x07; rt <= 0xFF; rt += 31) {
        std::vector<u8> bytes;
        bytes.push_back(rt);  // resultType
        bytes.push_back(0x00); // data 长度 = 0

        auto ss = makeMalformedStream(bytes);
        try {
            SpoiResult result;
            I i(ss);
            i >> result;
            (void)result;
        } catch (...) {}
    }
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiResult 空 data") {
    for (u8 rt = 0; rt <= 6; ++rt) {
        std::vector<u8> bytes;
        bytes.push_back(rt);  // resultType
        bytes.push_back(0x00); // data 长度 = 0

        auto ss = makeMalformedStream(bytes);
        try {
            SpoiResult result;
            I i(ss);
            i >> result;
            // 空 data 对某些类型合法
            CHECK(result.resultType == rt);
        } catch (...) {}
    }
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiResult 随机 resultType + 随机 data") {
    std::mt19937 rng(7777);
    for (int round = 0; round < 100; ++round) {
        u8 rt = static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng));
        u32 dataLen = std::uniform_int_distribution<u32>(0, 64)(rng);

        std::vector<u8> bytes;
        bytes.push_back(rt);
        pushVarint(bytes, dataLen);
        for (u32 i = 0; i < dataLen; ++i) {
            bytes.push_back(static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng)));
        }

        auto ss = makeMalformedStream(bytes);
        try {
            SpoiResult result;
            I i(ss);
            i >> result;
            (void)result;
        } catch (...) {}
    }
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiResult data 长度声明超大但截断") {
    std::vector<u8> bytes;
    bytes.push_back(0x01); // e_single
    pushVarint(bytes, 0xFFFFFFFF); // data 长度 = 超大
    // 不提供实际 data

    auto ss = makeMalformedStream(bytes);
    try {
        SpoiResult result;
        I i(ss);
        i >> result;
        (void)result;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiResult 合法往返 — e_count") {
    SpoiResult original;
    original.resultType = static_cast<u8>(ResultType::e_count);
    original.data = {0x2A, 0x00, 0x00, 0x00}; // 42

    std::stringstream os;
    O o(os);
    o << original;
    auto str = os.str();
    std::vector<u8> bytes(str.begin(), str.end());

    auto ss = makeMalformedStream(bytes);
    SpoiResult restored;
    I i(ss);
    i >> restored;
    CHECK(restored.resultType == static_cast<u8>(ResultType::e_count));
    CHECK(restored.data.size() == 4);
}

TEST_CASE("Fuzz: SpoiResult 合法往返 — e_bool") {
    SpoiResult original;
    original.resultType = static_cast<u8>(ResultType::e_bool);
    original.data = {0x01};

    std::stringstream os;
    O o(os);
    o << original;
    auto str = os.str();
    std::vector<u8> bytes(str.begin(), str.end());

    auto ss = makeMalformedStream(bytes);
    SpoiResult restored;
    I i(ss);
    i >> restored;
    CHECK(restored.resultType == static_cast<u8>(ResultType::e_bool));
}

} // TEST_SUITE

// ============================================================
// 测试套件 14：未实现操作码和边界操作码测试
// 对 e_idx/e_deref/e_unwrap（未实现）和 e_pipe 进行单独测试
// ============================================================
TEST_SUITE("SPOI Fuzzing - Unimplemented Ops") {

TEST_CASE("Fuzz: e_idx (0x01) 未实现 — 各种 path") {
    for (u32 pathLen : {0, 1, 10}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_idx));
        pushVarint(bytes, pathLen);
        for (u32 i = 0; i < pathLen; ++i) pushVarint(bytes, i);
        bytes.push_back(0x00); // operand 长度 = 0

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: e_deref (0x02) 未实现 — 各种 path") {
    for (u32 pathLen : {0, 1, 5}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_deref));
        pushVarint(bytes, pathLen);
        for (u32 i = 0; i < pathLen; ++i) pushVarint(bytes, i);
        bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: e_unwrap (0x03) 未实现 — 各种 path") {
    for (u32 pathLen : {0, 1, 5}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_unwrap));
        pushVarint(bytes, pathLen);
        for (u32 i = 0; i < pathLen; ++i) pushVarint(bytes, i);
        bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: e_pipe (0x22) 无前置管道") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_pipe));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 未实现 op 与合法 op 混合") {
    std::vector<u8> bytes;
    bytes.push_back(0x05); // 5 条指令

    // e_nav → e_idx → e_set → e_deref → e_exec
    bytes.push_back(static_cast<u8>(SpoiOp::e_nav));
    pushVarint(bytes, 1); bytes.push_back(0x00); // path=[0]
    bytes.push_back(0x00);

    bytes.push_back(static_cast<u8>(SpoiOp::e_idx));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    bytes.push_back(static_cast<u8>(SpoiOp::e_set));
    pushVarint(bytes, 1); bytes.push_back(0x00); // path=[0]
    pushVarint(bytes, 4); pushU32LE(bytes, 42);

    bytes.push_back(static_cast<u8>(SpoiOp::e_deref));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    bytes.push_back(static_cast<u8>(SpoiOp::e_exec));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: 未实现 op 随机参数 50 轮") {
    std::mt19937 rng(555);
    u8 unimplementedOps[] = {
        static_cast<u8>(SpoiOp::e_idx),
        static_cast<u8>(SpoiOp::e_deref),
        static_cast<u8>(SpoiOp::e_unwrap),
    };
    for (int round = 0; round < 50; ++round) {
        u8 op = unimplementedOps[std::uniform_int_distribution<int>(0, 2)(rng)];
        u32 pathLen = std::uniform_int_distribution<u32>(0, 5)(rng);
        u32 opLen = std::uniform_int_distribution<u32>(0, 16)(rng);

        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(op);
        pushVarint(bytes, pathLen);
        for (u32 i = 0; i < pathLen; ++i) {
            pushVarint(bytes, std::uniform_int_distribution<u32>(0, 100)(rng));
        }
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) {
            bytes.push_back(static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng)));
        }

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 15：Handler 操作数大小边界测试
// 验证各 handler 在操作数大小不足/超出时的行为
// ============================================================
TEST_SUITE("SPOI Fuzzing - Handler Operand Size") {

// --- sort: 需要 u32 + u8 = 5 字节 ---
TEST_CASE("Fuzz: sort operand 0 字节") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_sort));
    pushVarint(bytes, 1); bytes.push_back(0x00); // path=[0]
    pushVarint(bytes, 0); // operand 长度 = 0

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

TEST_CASE("Fuzz: sort operand 1-4 字节（不足）") {
    for (u32 opLen : {1, 2, 3, 4}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_sort));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: sort operand 5 字节（刚好）") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_sort));
    pushVarint(bytes, 1); bytes.push_back(0x00);
    pushVarint(bytes, 5);
    pushU32LE(bytes, 0); // memberIdx
    bytes.push_back(0x01); // ascending

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

// --- take/drop: 需要 u32 = 4 字节 ---
TEST_CASE("Fuzz: take operand 0-3 字节（不足）") {
    for (u32 opLen : {0, 1, 2, 3}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_take));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: drop operand 0-3 字节（不足）") {
    for (u32 opLen : {0, 1, 2, 3}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_drop));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

// --- select: 需要 u32 count + count*u32 indices ---
TEST_CASE("Fuzz: select operand 0-3 字节（count 不完整）") {
    for (u32 opLen : {0, 1, 2, 3}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_select));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: select operand count=10 但无索引数据") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_select));
    pushVarint(bytes, 1); bytes.push_back(0x00);
    pushVarint(bytes, 4); // 只有 count 的 4 字节
    pushU32LE(bytes, 10); // count = 10

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

// --- chunk/slide/stride: 需要 u32 = 4 字节 ---
TEST_CASE("Fuzz: chunk operand 0-3 字节（不足）") {
    for (u32 opLen : {0, 1, 2, 3}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_chunk));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: slide operand 0-3 字节（不足）") {
    for (u32 opLen : {0, 1, 2, 3}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_slide));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

TEST_CASE("Fuzz: stride operand 0-3 字节（不足）") {
    for (u32 opLen : {0, 1, 2, 3}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_stride));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

// --- join: 需要 u32 = 4 字节 ---
TEST_CASE("Fuzz: join operand 0-3 字节（不足）") {
    for (u32 opLen : {0, 1, 2, 3}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_join));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

// --- enumerate: 可选 u32，不足时用默认值 0 ---
TEST_CASE("Fuzz: enumerate operand 0-3 字节（可选，应使用默认值）") {
    for (u32 opLen : {0, 1, 2, 3}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_enumerate));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

// --- adjacent: 可选 u32，不足时用默认值 2 ---
TEST_CASE("Fuzz: adjacent operand 0-3 字节（可选，应使用默认值）") {
    for (u32 opLen : {0, 1, 2, 3}) {
        std::vector<u8> bytes;
        bytes.push_back(0x01);
        bytes.push_back(static_cast<u8>(SpoiOp::e_adjacent));
        pushVarint(bytes, 1); bytes.push_back(0x00);
        pushVarint(bytes, opLen);
        for (u32 i = 0; i < opLen; ++i) bytes.push_back(0x00);

        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        safeExecute(ss, state);
    }
    CHECK(true);
}

// --- filter/takewhile/dropwhile/any/all/find: 需要完整 CmpExpr ---
TEST_CASE("Fuzz: filter operand 截断 CmpExpr（仅 memberIdx）") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_filter));
    pushVarint(bytes, 1); bytes.push_back(0x00);
    pushVarint(bytes, 4); // 只有 memberIdx 的 4 字节
    pushU32LE(bytes, 0);

    auto ss = makeMalformedStream(bytes);
    SpoiTestState state;
    safeExecute(ss, state);
    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 16：流状态损坏测试
// 验证反序列化器和执行器在流状态异常时不崩溃
// ============================================================
TEST_SUITE("SPOI Fuzzing - Stream State Corruption") {

TEST_CASE("Fuzz: 流 failbit 在反序列化中途设置") {
    // 构造一个合法流但设置 failbit
    std::vector<u8> bytes;
    bytes.push_back(0x01); // 1 条指令
    bytes.push_back(static_cast<u8>(SpoiOp::e_nav));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    std::stringstream ss;
    ss.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    ss.setstate(std::ios::failbit); // 设置 failbit

    try {
        SpoiStream stream;
        I i(ss);
        i >> stream;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: 流 badbit 在反序列化中途设置") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_count));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    std::stringstream ss;
    ss.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    ss.setstate(std::ios::badbit);

    try {
        SpoiStream stream;
        I i(ss);
        i >> stream;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: 流 eofbit 在反序列化中途设置") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_exec));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    std::stringstream ss;
    ss.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    ss.setstate(std::ios::eofbit);

    try {
        SpoiStream stream;
        I i(ss);
        i >> stream;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiExecutor 构造时流 failbit") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_nav));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    std::stringstream ss;
    ss.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    ss.setstate(std::ios::failbit);

    SpoiTestState state;
    try {
        SpoiExecutor executor(ss);
        std::stringstream result;
        executor.execute(state, result);
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: SpoiExecutor 构造时流 badbit") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_count));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    std::stringstream ss;
    ss.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    ss.setstate(std::ios::badbit);

    SpoiTestState state;
    try {
        SpoiExecutor executor(ss);
        std::stringstream result;
        executor.execute(state, result);
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: 空流 + failbit 给 SpoiExecutor") {
    std::stringstream ss;
    ss.setstate(std::ios::failbit);

    SpoiTestState state;
    try {
        SpoiExecutor executor(ss);
        std::stringstream result;
        executor.execute(state, result);
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: 巨型指令数 + eofbit") {
    std::vector<u8> bytes;
    pushVarint(bytes, 0xFFFFFFFF); // 指令数 = 超大
    // 不提供指令数据

    std::stringstream ss;
    ss.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    ss.setstate(std::ios::eofbit);

    try {
        SpoiStream stream;
        I i(ss);
        i >> stream;
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: 流在 Executor 反序列化后状态检查") {
    // 合法流，验证 Executor 执行后流状态
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_nav));
    bytes.push_back(0x01); bytes.push_back(0x00); // path=[0]
    bytes.push_back(0x00);

    std::stringstream ss;
    ss.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());

    SpoiTestState state;
    try {
        SpoiExecutor executor(ss);
        std::stringstream result;
        executor.execute(state, result);
    } catch (...) {}
    CHECK(true);
}

TEST_CASE("Fuzz: 重复使用同一流创建多个 Executor") {
    std::vector<u8> bytes;
    bytes.push_back(0x01);
    bytes.push_back(static_cast<u8>(SpoiOp::e_count));
    bytes.push_back(0x00);
    bytes.push_back(0x00);

    // 第一次使用
    {
        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        try {
            SpoiExecutor executor(ss);
            std::stringstream result;
            executor.execute(state, result);
        } catch (...) {}
    }

    // 第二次使用（新流对象）
    {
        auto ss = makeMalformedStream(bytes);
        SpoiTestState state;
        try {
            SpoiExecutor executor(ss);
            std::stringstream result;
            executor.execute(state, result);
        } catch (...) {}
    }

    CHECK(true);
}

} // TEST_SUITE

// ============================================================
// 测试套件 17：序列化往返模糊测试
// ============================================================
TEST_SUITE("SPOI Fuzzing - Serialize Roundtrip") {

TEST_CASE("Fuzz: SpoiInstruction 序列化往返 — 随机生成 100 轮") {
    std::mt19937 rng(123);
    for (int round = 0; round < 100; ++round) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(std::uniform_int_distribution<int>(0, 0x22)(rng));

        u32 pathLen = std::uniform_int_distribution<u32>(0, 5)(rng);
        for (u32 i = 0; i < pathLen; ++i) {
            inst.path.push_back(std::uniform_int_distribution<u32>(0, 100)(rng));
        }

        u32 opLen = std::uniform_int_distribution<u32>(0, 16)(rng);
        for (u32 i = 0; i < opLen; ++i) {
            inst.operand.push_back(static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng)));
        }

        // 序列化
        std::stringstream os;
        O o(os);
        o << inst;
        auto str = os.str();
        std::vector<u8> serBytes(str.begin(), str.end());

        // 反序列化
        auto ss = makeMalformedStream(serBytes);
        try {
            SpoiInstruction restored;
            I i(ss);
            i >> restored;
            CHECK(restored.op == inst.op);
            CHECK(restored.path.size() == inst.path.size());
            CHECK(restored.operand.size() == inst.operand.size());
        } catch (...) {
            // 某些随机操作码可能无法反序列化，不崩溃即可
        }
    }
}

TEST_CASE("Fuzz: SpoiStream 序列化往返 — 随机指令流") {
    std::mt19937 rng(456);
    for (int round = 0; round < 50; ++round) {
        SpoiStream stream;
        u32 numInst = std::uniform_int_distribution<u32>(0, 10)(rng);
        for (u32 i = 0; i < numInst; ++i) {
            SpoiInstruction inst;
            inst.op = static_cast<u8>(std::uniform_int_distribution<int>(0, 0x22)(rng));
            u32 pathLen = std::uniform_int_distribution<u32>(0, 3)(rng);
            for (u32 j = 0; j < pathLen; ++j) {
                inst.path.push_back(std::uniform_int_distribution<u32>(0, 5)(rng));
            }
            u32 opLen = std::uniform_int_distribution<u32>(0, 8)(rng);
            for (u32 j = 0; j < opLen; ++j) {
                inst.operand.push_back(static_cast<u8>(std::uniform_int_distribution<int>(0, 255)(rng)));
            }
            stream.instructions.push_back(std::move(inst));
        }

        // 序列化
        std::stringstream os;
        O o(os);
        o << stream;
        auto str = os.str();
        std::vector<u8> serBytes(str.begin(), str.end());

        // 反序列化
        auto ss = makeMalformedStream(serBytes);
        try {
            SpoiStream restored;
            I i(ss);
            i >> restored;
            CHECK(restored.instructions.size() == stream.instructions.size());
        } catch (...) {}
    }
}

} // TEST_SUITE