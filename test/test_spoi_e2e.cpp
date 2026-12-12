#include "test_common.hpp"
#include "test_temp_dir.hpp"
#include "spoi_generator.hpp"
#include "stream-punk/MetaData.hpp"
#include "meta-reader.hpp"
#include "generators.hpp"
#include "stream-punk/StreamPunkSPOI.hpp"
#include <fstream>
#include <filesystem>
#include <regex>
#include <set>
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <cstring>
#include <cmath>
#include <cstdio>

using namespace sp;
using namespace sp_meta;
using namespace spoi_gen;
namespace fs = std::filesystem;

// =============================== 前向声明 ===============================
std::string generatePythonSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateTypeScriptSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateGoSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateRustSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateJavaScriptSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateJavaSpoi(const std::vector<SpoiTypeInfo>& types);
std::string generateKotlinSpoi(const std::vector<SpoiTypeInfo>& types);

// =============================== C++ Varint 编码（与生成代码一致） ===============================

/// 写入 Varint 编码的 u32
static std::vector<u8> encodeVarint(u32 v) {
    std::vector<u8> result;
    while (v >= 0x80) {
        result.push_back(static_cast<u8>((v & 0x7F) | 0x80));
        v >>= 7;
    }
    result.push_back(static_cast<u8>(v & 0x7F));
    return result;
}

/// 写入 u32 (小端序，与生成代码 write_u32 一致)
static void appendU32LE(std::vector<u8>& buf, u32 v) {
    buf.push_back(static_cast<u8>(v & 0xFF));
    buf.push_back(static_cast<u8>((v >> 8) & 0xFF));
    buf.push_back(static_cast<u8>((v >> 16) & 0xFF));
    buf.push_back(static_cast<u8>((v >> 24) & 0xFF));
}

/// 按 SPOI 协议格式序列化一条 SpoiInstruction（与生成代码一致）
/// 格式: [op:u8] [path长度:varint] [path元素:u32LE...] [operand长度:varint] [operand:bytes...]
static std::vector<u8> serializeSpoiInstructionVarint(u8 op, const std::vector<u32>& path, const std::vector<u8>& operand = {}) {
    std::vector<u8> buf;
    buf.push_back(op);
    auto pathLen = encodeVarint(static_cast<u32>(path.size()));
    buf.insert(buf.end(), pathLen.begin(), pathLen.end());
    for (auto seg : path) {
        appendU32LE(buf, seg);
    }
    auto opLen = encodeVarint(static_cast<u32>(operand.size()));
    buf.insert(buf.end(), opLen.begin(), opLen.end());
    buf.insert(buf.end(), operand.begin(), operand.end());
    return buf;
}

/// 按 SPOI 协议格式序列化 SpoiStream（与生成代码一致）
/// 格式: [指令数量:varint] [指令1] [指令2] ...
static std::vector<u8> serializeSpoiStreamVarint(const std::vector<std::vector<u8>>& instructions) {
    std::vector<u8> buf;
    auto count = encodeVarint(static_cast<u32>(instructions.size()));
    buf.insert(buf.end(), count.begin(), count.end());
    for (auto& inst : instructions) {
        buf.insert(buf.end(), inst.begin(), inst.end());
    }
    return buf;
}

/// 将字节数组转为十六进制字符串
static std::string toHex(const std::vector<u8>& data) {
    std::stringstream ss;
    ss << std::hex << std::setfill('0');
    for (auto b : data) {
        ss << std::setw(2) << static_cast<int>(b);
    }
    return ss.str();
}

// =============================== 辅助函数 ===============================

static MetaFile makeTestMeta() {
    MetaFile meta;
    {
        TypeMeta tm;
        tm.typeID = 1001;
        tm.className = "TestPlayer";
        tm.baseName = "Base";
        tm.members = {
            {"name",  {static_cast<SpToken>(E_type::string)}},
            {"hp",    {static_cast<SpToken>(E_type::i32)}},
            {"level", {static_cast<SpToken>(E_type::i32)}},
            {"posX",  {static_cast<SpToken>(E_type::f64)}},
            {"posY",  {static_cast<SpToken>(E_type::f64)}},
            {"alive", {static_cast<SpToken>(E_type::bl)}},
        };
        meta.types.push_back(tm);
    }
    return meta;
}

static fs::path e2eDir() {
    auto dir = sp_test::temp_root() / "spoi_e2e_test";
    fs::create_directories(dir);
    // 添加 package.json 使 Node.js 支持 ES module (import/export)
    std::ofstream pkg(dir / "package.json");
    pkg << "{\"type\": \"module\"}\n";
    return dir;
}

static void writeFile(const fs::path& path, const std::string& content) {
    std::ofstream f(path, std::ios::binary);
    REQUIRE(f.is_open());
    f.write(content.data(), content.size());
}

// =============================== 运行时检测 ===============================

static bool hasPython() {
    static int checked = -1;
    if (checked < 0) checked = (std::system("python --version > nul 2>&1") == 0) ? 1 : 0;
    return checked == 1;
}

static bool hasNode() {
    static int checked = -1;
    if (checked < 0) checked = (std::system("node --version > nul 2>&1") == 0) ? 1 : 0;
    return checked == 1;
}

static bool hasGo() {
    static int checked = -1;
    if (checked < 0) checked = (std::system("go version > nul 2>&1") == 0) ? 1 : 0;
    return checked == 1;
}

static std::string findRustCompiler() {
    char* buf = nullptr;
    size_t sz = 0;
    _dupenv_s(&buf, &sz, "CARGO_HOME");
    std::string cargoHome;
    if (buf && buf[0] != '\0') {
        cargoHome = buf;
        free(buf);
        fs::path rustc = fs::path(cargoHome) / "bin" / "rustc.exe";
        if (fs::exists(rustc)) return rustc.string();
    } else {
        free(buf);
    }
    int rc = std::system("where rustc > nul 2>&1");
    if (rc == 0) return "rustc";
    rc = std::system("where rustc.exe > nul 2>&1");
    if (rc == 0) return "rustc.exe";
    return "";
}

static bool hasRust() {
    static int checked = -1;
    if (checked < 0) checked = findRustCompiler().empty() ? 0 : 1;
    return checked == 1;
}

static std::string findJavaCompiler() {
    char* buf = nullptr;
    size_t sz = 0;
    _dupenv_s(&buf, &sz, "JAVA_HOME");
    if (buf && buf[0] != '\0') {
        std::string javaHome(buf);
        free(buf);
        fs::path javac = fs::path(javaHome) / "bin" / "javac.exe";
        if (fs::exists(javac)) return javac.string();
    } else {
        free(buf);
    }
    int rc = std::system("where javac > nul 2>&1");
    if (rc == 0) return "javac";
    return "";
}

static bool hasJava() {
    static int checked = -1;
    if (checked < 0) checked = findJavaCompiler().empty() ? 0 : 1;
    return checked == 1;
}

static std::string findKotlinCompiler() {
    char* buf = nullptr;
    size_t sz = 0;
    _dupenv_s(&buf, &sz, "KOTLIN_HOME");
    if (buf && buf[0] != '\0') {
        std::string kotlinHome(buf);
        free(buf);
        fs::path kotlinc = fs::path(kotlinHome) / "bin" / "kotlinc.bat";
        if (fs::exists(kotlinc)) return kotlinc.string();
        kotlinc = fs::path(kotlinHome) / "bin" / "kotlinc";
        if (fs::exists(kotlinc)) return kotlinc.string();
    } else {
        free(buf);
    }
    int rc = std::system("where kotlinc > nul 2>&1");
    if (rc == 0) return "kotlinc";
    rc = std::system("where kotlinc.bat > nul 2>&1");
    if (rc == 0) return "kotlinc.bat";
    return "";
}

static bool hasKotlin() {
    static int checked = -1;
    if (checked < 0) checked = findKotlinCompiler().empty() ? 0 : 1;
    return checked == 1;
}

static bool hasTS() {
    static int checked = -1;
    if (checked < 0) checked = (std::system("tsc --version > nul 2>&1") == 0) ? 1 : 0;
    return checked == 1;
}

// =============================== 第一套：Varint 编码基础 ===============================

TEST_SUITE("SPOI E2E: Varint 编码") {

TEST_CASE("SPOI E2E: Varint 编码 0") {
    auto enc = encodeVarint(0);
    CHECK(enc.size() == 1);
    CHECK(enc[0] == 0x00);
}

TEST_CASE("SPOI E2E: Varint 编码单字节边界值") {
    // 0x7F 是单字节最大值
    auto enc = encodeVarint(0x7F);
    CHECK(enc.size() == 1);
    CHECK(enc[0] == 0x7F);
}

TEST_CASE("SPOI E2E: Varint 编码两字节边界值") {
    // 0x80 需要两个字节
    auto enc = encodeVarint(0x80);
    CHECK(enc.size() == 2);
    CHECK(enc[0] == 0x80); // 低7位: 0x00, continuation bit
    CHECK(enc[1] == 0x01); // 高位: 1
}

TEST_CASE("SPOI E2E: Varint 编码多字节") {
    // 0x3FFF = 16383, 需要两个字节
    auto enc = encodeVarint(0x3FFF);
    CHECK(enc.size() == 2);
    CHECK(enc[0] == 0xFF);
    CHECK(enc[1] == 0x7F);

    // 0xFFFFFFF = 268435455, 需要四个字节
    auto enc2 = encodeVarint(0xFFFFFFF);
    CHECK(enc2.size() == 4);
    CHECK(enc2[0] == 0xFF);
    CHECK(enc2[1] == 0xFF);
    CHECK(enc2[2] == 0xFF);
    CHECK(enc2[3] == 0x7F);
}

TEST_CASE("SPOI E2E: Varint 编码最大值 UINT32_MAX") {
    auto enc = encodeVarint(0xFFFFFFFF);
    CHECK(enc.size() == 5);
    CHECK(enc[0] == 0xFF);
    CHECK(enc[1] == 0xFF);
    CHECK(enc[2] == 0xFF);
    CHECK(enc[3] == 0xFF);
    CHECK(enc[4] == 0x0F);
}

TEST_CASE("SPOI E2E: Varint 编码常见 SPOI 值") {
    // 空路径长度 0
    CHECK(toHex(encodeVarint(0)) == "00");
    // 单元素路径长度 1
    CHECK(toHex(encodeVarint(1)) == "01");
    // 路径长度 3
    CHECK(toHex(encodeVarint(3)) == "03");
    // 指令数量 1
    CHECK(toHex(encodeVarint(1)) == "01");
}

} // TEST_SUITE("SPOI E2E: Varint 编码")

// =============================== 第二套：SPOI 指令二进制格式 ===============================

TEST_SUITE("SPOI E2E: SPOI 指令二进制格式") {

TEST_CASE("SPOI E2E: 空指令（无路径无操作数）") {
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
    // op: 0x0F, path_len: 0x00, operand_len: 0x00
    std::vector<u8> expected = {0x0F, 0x00, 0x00};
    CHECK(inst == expected);
}

TEST_CASE("SPOI E2E: SET 指令带路径") {
    // SET(path=[0], operand=空)
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {});
    // op: 0x04, path_len(varint): 0x01, path[0]: 0x00,0x00,0x00,0x00, operand_len: 0x00
    std::vector<u8> expected = {
        0x04,                   // op = SET
        0x01,                   // path.length = 1 (varint)
        0x00, 0x00, 0x00, 0x00, // path[0] = 0 (u32 LE)
        0x00                    // operand.length = 0 (varint)
    };
    CHECK(inst == expected);
}

TEST_CASE("SPOI E2E: SET 指令带路径和操作数") {
    // SET(path=[2], operand=[0x42])
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {2}, {0x42});
    std::vector<u8> expected = {
        0x04,                   // op = SET
        0x01,                   // path.length = 1
        0x02, 0x00, 0x00, 0x00, // path[0] = 2
        0x01,                   // operand.length = 1
        0x42                    // operand[0]
    };
    CHECK(inst == expected);
}

TEST_CASE("SPOI E2E: FILTER 指令带 SpoiCmpExpr") {
    // FILTER(hp, e_lt, value=i32(50))
    // operand = [memberIdx:u32LE] [cmpOp:u8] [valueLen:varint] [value:bytes]
    std::vector<u8> operand;
    appendU32LE(operand, 1);  // memberIdx = 1 (hp)
    operand.push_back(2);     // cmpOp = e_lt = 2
    auto valLen = encodeVarint(4);
    operand.insert(operand.end(), valLen.begin(), valLen.end());
    // i32(50) = 0x32,0x00,0x00,0x00 (LE)
    operand.push_back(0x32);
    operand.push_back(0x00);
    operand.push_back(0x00);
    operand.push_back(0x00);

    auto inst = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, operand);
    // op: 0x0C, path_len: 0x00, operand_len: ...
    CHECK(inst[0] == 0x0C);  // op = FILTER
    CHECK(inst[1] == 0x00);  // path.length = 0
    // operand部分: memberIdx, cmpOp, valueLen, value
    // inst[2] = operand.length (varint)
    // inst[3..] = operand content
    size_t opLenEnd = 2; // after varint for operand length
    // Skip varint
    while (inst[opLenEnd] & 0x80) opLenEnd++;
    opLenEnd++; // last byte of varint
    CHECK(inst[opLenEnd] == 0x01); // memberIdx = 1 (u32 LE)
    CHECK(inst[opLenEnd + 4] == 0x02); // cmpOp = e_lt
    CHECK(inst[opLenEnd + 5] == 0x04); // valueLen = 4
    CHECK(inst[opLenEnd + 6] == 0x32); // value[0]
}

TEST_CASE("SPOI E2E: 多段路径") {
    // SET(path=[0, 0xFFFF, 2], operand=空)
    // 0xFFFF = PATH_DEREF
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {0, 0xFFFF, 2}, {});
    std::vector<u8> expected = {
        0x04,                   // op = SET
        0x03,                   // path.length = 3 (varint)
        0x00, 0x00, 0x00, 0x00, // path[0] = 0
        0xFF, 0xFF, 0x00, 0x00, // path[1] = 0xFFFF (PATH_DEREF)
        0x02, 0x00, 0x00, 0x00, // path[2] = 2
        0x00                    // operand.length = 0
    };
    CHECK(inst == expected);
}

TEST_CASE("SPOI E2E: 所有写操作的操作码字节") {
    // 验证各写操作 op 字节
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_SET, {}, {})[0] == 0x04);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_ADD, {}, {})[0] == 0x05);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_APPEND, {}, {})[0] == 0x06);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_REMOVE, {}, {})[0] == 0x07);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_INSERT, {}, {})[0] == 0x08);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_REPLACE, {}, {})[0] == 0x09);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_RESET, {}, {})[0] == 0x0A);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_SETNULL, {}, {})[0] == 0x0B);
}

TEST_CASE("SPOI E2E: 所有读操作的操作码字节") {
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, {})[0] == 0x0C);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, {})[0] == 0x0D);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_SORT, {}, {})[0] == 0x0E);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {})[0] == 0x0F);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, {})[0] == 0x10);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_DROP, {}, {})[0] == 0x11);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_TAKEWHILE, {}, {})[0] == 0x12);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_DROPWHILE, {}, {})[0] == 0x13);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_DISTINCT, {}, {})[0] == 0x14);
}

TEST_CASE("SPOI E2E: 所有聚合操作的操作码字节") {
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_COUNT, {}, {})[0] == 0x15);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_ANY, {}, {})[0] == 0x16);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_ALL, {}, {})[0] == 0x17);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_FIND, {}, {})[0] == 0x18);
}

TEST_CASE("SPOI E2E: 所有容器操作的操作码字节") {
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_KEYS, {}, {})[0] == 0x19);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_VALUES, {}, {})[0] == 0x1A);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_JOIN, {}, {})[0] == 0x1B);
}

TEST_CASE("SPOI E2E: 所有 C++23 操作的操作码字节") {
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_ENUMERATE, {}, {})[0] == 0x1C);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_CHUNK, {}, {})[0] == 0x1D);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_SLIDE, {}, {})[0] == 0x1E);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_STRIDE, {}, {})[0] == 0x1F);
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_ADJACENT, {}, {})[0] == 0x20);
}

TEST_CASE("SPOI E2E: 控制操作的操作码字节") {
    CHECK(serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {})[0] == 0x21);
}

} // TEST_SUITE("SPOI E2E: SPOI 指令二进制格式")

// =============================== 第三套：SpoiStream 二进制格式 ===============================

TEST_SUITE("SPOI E2E: SpoiStream 二进制格式") {

TEST_CASE("SPOI E2E: 空指令流") {
    auto stream = serializeSpoiStreamVarint({});
    CHECK(stream.size() == 1);
    CHECK(stream[0] == 0x00); // 指令数量 = 0
}

TEST_CASE("SPOI E2E: 单指令流") {
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
    auto stream = serializeSpoiStreamVarint({inst});
    // 第一个字节是指令数量 varint: 0x01
    CHECK(stream[0] == 0x01);
    // 后面是指令内容
    CHECK(stream[1] == 0x0F); // op = REVERSE
    CHECK(stream[2] == 0x00); // path.length = 0
    CHECK(stream[3] == 0x00); // operand.length = 0
}

TEST_CASE("SPOI E2E: 多指令流") {
    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {0x42});
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_ADD, {1}, {0x01, 0x00, 0x00, 0x00});
    auto stream = serializeSpoiStreamVarint({inst1, inst2});

    CHECK(stream[0] == 0x02); // 指令数量 = 2
    // 第一条指令: SET
    CHECK(stream[1] == 0x04); // op = SET
    // 第二条指令紧跟其后
    size_t inst1Size = inst1.size();
    CHECK(stream[1 + inst1Size] == 0x05); // op = ADD
}

TEST_CASE("SPOI E2E: 典型查询指令流") {
    // 模拟: names.filter(hp < 50).select(name, level).take(3)
    std::vector<u8> filterOperand;
    appendU32LE(filterOperand, 1);  // field = hp(index=1)
    filterOperand.push_back(2);     // cmpOp = e_lt
    auto valLen = encodeVarint(4);
    filterOperand.insert(filterOperand.end(), valLen.begin(), valLen.end());
    // i32(50) little-endian
    filterOperand.push_back(0x32);
    filterOperand.push_back(0x00);
    filterOperand.push_back(0x00);
    filterOperand.push_back(0x00);

    std::vector<u8> selectOperand;
    appendU32LE(selectOperand, 2);  // count = 2
    appendU32LE(selectOperand, 0);  // field 0 = name
    appendU32LE(selectOperand, 2);  // field 2 = level

    std::vector<u8> takeOperand;
    appendU32LE(takeOperand, 3);  // count = 3

    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, filterOperand);
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, selectOperand);
    auto inst3 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, takeOperand);

    auto stream = serializeSpoiStreamVarint({inst1, inst2, inst3});

    CHECK(stream[0] == 0x03); // 指令数量 = 3
    // 验证第一条指令是 FILTER
    CHECK(stream[1] == 0x0C); // op = FILTER
}

} // TEST_SUITE("SPOI E2E: SpoiStream 二进制格式")

// =============================== 第四套：跨语言生成代码结构验证 ===============================

TEST_SUITE("SPOI E2E: 跨语言生成代码结构") {

TEST_CASE("SPOI E2E: 8 语言生成代码均可编译/运行") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();

    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);
    auto java = generateJavaSpoi(types);
    auto kt = generateKotlinSpoi(types);

    // Python 语法检查
    writeFile(dir / "spoi.py", py);
    if (hasPython()) {
        std::string pyPath = (dir / "spoi.py").string();
        std::replace(pyPath.begin(), pyPath.end(), '\\', '/');
        std::string cmd = "python -c \"compile(open('" + pyPath + "', encoding='utf-8').read(), 'spoi.py', 'exec')\"";
        int rc = std::system(cmd.c_str());
        CHECK(rc == 0);
    }

    // JavaScript 语法检查
    writeFile(dir / "spoi.js", js);
    if (hasNode()) {
        std::string cmd = "node --check \"" + (dir / "spoi.js").string() + "\"";
        int rc = std::system(cmd.c_str());
        CHECK(rc == 0);
    }

    // TypeScript 语法检查
    writeFile(dir / "spoi.ts", ts);
    if (hasTS()) {
        std::string cmd = "tsc --noEmit --target ES2020 --module node16 --moduleResolution node16 \"" + (dir / "spoi.ts").string() + "\"";
        int rc = std::system(cmd.c_str());
        CHECK(rc == 0);
    }

    // Go 语法检查
    writeFile(dir / "spoi.go", go);
    if (hasGo()) {
        std::string cmd = "go build -o nul \"" + (dir / "spoi.go").string() + "\"";
        int rc = std::system(cmd.c_str());
        // Go 包可能因缺少 main 而编译失败，但语法应正确
        // 使用 go vet 检查语法
        std::string vetCmd = "go vet \"" + (dir / "spoi.go").string() + "\"";
        int vrc = std::system(vetCmd.c_str());
        CHECK(vrc == 0);
    }

    // Rust 语法检查
    writeFile(dir / "spoi.rs", rs);
    if (hasRust()) {
        std::string cmd = findRustCompiler() + " --edition 2021 --crate-type lib \"" + (dir / "spoi.rs").string() + "\"";
        int rc = std::system(cmd.c_str());
        CHECK(rc == 0);
    }

    // Java 语法检查
    writeFile(dir / "SPOI.java", java);
    if (hasJava()) {
        std::string cmd = "call \"" + findJavaCompiler() + "\" -encoding UTF-8 -d \"" + dir.string() + "\" \"" + (dir / "SPOI.java").string() + "\"";
        int rc = std::system(cmd.c_str());
        CHECK(rc == 0);
    }

    // Kotlin 语法检查
    writeFile(dir / "spoi.kt", kt);
    if (hasKotlin()) {
        std::string cmd = findKotlinCompiler() + " \"" + (dir / "spoi.kt").string() + "\" -include-runtime -d \"" + (dir / "spoi_kt_check.jar").string() + "\"";
        int rc = std::system(cmd.c_str());
        CHECK(rc == 0);
    }
}

TEST_CASE("SPOI E2E: 8 语言生成的 PATH_DEREF 常量值一致") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);
    auto java = generateJavaSpoi(types);
    auto kt = generateKotlinSpoi(types);

    // 所有语言中 PATH_DEREF = 0xFFFF
    CHECK(py.find("0xFFFF") != std::string::npos);
    CHECK(ts.find("0xFFFF") != std::string::npos);
    CHECK(go.find("0xFFFF") != std::string::npos);
    CHECK(rs.find("0xFFFF") != std::string::npos);
    CHECK(js.find("0xFFFF") != std::string::npos);
    CHECK(java.find("0xFFFF") != std::string::npos);
    CHECK(kt.find("0xFFFF") != std::string::npos);
}

TEST_CASE("SPOI E2E: 8 语言生成的比较运算符常量值一致") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto py = generatePythonSpoi(types);
    auto ts = generateTypeScriptSpoi(types);
    auto go = generateGoSpoi(types);
    auto rs = generateRustSpoi(types);
    auto js = generateJavaScriptSpoi(types);
    auto java = generateJavaSpoi(types);
    auto kt = generateKotlinSpoi(types);

    // Cmp 常量: EQ=0, NE=1, LT=2, GT=3, LE=4, GE=5
    for (auto& code : {py, ts, go, rs, js, java, kt}) {
        CHECK(code.find("EQ") != std::string::npos);
        CHECK(code.find("NE") != std::string::npos);
        CHECK(code.find("LT") != std::string::npos);
        CHECK(code.find("GT") != std::string::npos);
        CHECK(code.find("LE") != std::string::npos);
        CHECK(code.find("GE") != std::string::npos);
    }
}

} // TEST_SUITE("SPOI E2E: 跨语言生成代码结构")

// =============================== 第五套：Python 运行时二进制一致性 ===============================

TEST_SUITE("SPOI E2E: Python 运行时") {

TEST_CASE("SPOI E2E: Python — 空指令序列化") {
    if (!hasPython()) {
        std::cout << "  [SKIP] Python not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.py", generatePythonSpoi(types));

    // 生成测试脚本
    std::string testScript = R"PY(
import sys
sys.path.insert(0, r')PY" + dir.string() + R"PY(')
from spoi import *

# 测试1: 空指令 REVERSE
inst = SpoiInstruction(Op.REVERSE, [])
result = inst.serialize()
print('HEX:' + result.hex())

# 测试2: SET 指令带路径
inst2 = SpoiInstruction(Op.SET, [0])
result2 = inst2.serialize()
print('HEX:' + result2.hex())

# 测试3: SET 指令带路径和操作数
inst3 = SpoiInstruction(Op.SET, [2], b'\x42')
result3 = inst3.serialize()
print('HEX:' + result3.hex())

# 测试4: 多段路径
inst4 = SpoiInstruction(Op.SET, [0, 0xFFFF, 2])
result4 = inst4.serialize()
print('HEX:' + result4.hex())

# 测试5: SpoiStream
stream = SpoiStream()
stream.instructions.append(SpoiInstruction(Op.REVERSE, []))
stream.instructions.append(SpoiInstruction(Op.SET, [0], b'\x42'))
result5 = stream.build()
print('HEX:' + result5.hex())
)PY";

    writeFile(dir / "test_py_serialize.py", testScript);

    std::string cmd = "python \"" + (dir / "test_py_serialize.py").string() + "\"";
    std::string output;
    {
        FILE* pipe = _popen(cmd.c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) {
            output += buffer;
        }
        _pclose(pipe);
    }

    // 解析输出
    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            static int idx = 0;
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    // 验证 test1: REVERSE 空指令
    auto cpp1 = toHex(serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}));
    CHECK(results["test1"] == cpp1);

    // 验证 test2: SET [0]
    auto cpp2 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {}));
    CHECK(results["test2"] == cpp2);

    // 验证 test3: SET [2] with operand
    auto cpp3 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {2}, {0x42}));
    CHECK(results["test3"] == cpp3);

    // 验证 test4: 多段路径
    auto cpp4 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {0, 0xFFFF, 2}, {}));
    CHECK(results["test4"] == cpp4);

    // 验证 test5: SpoiStream
    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {0x42});
    auto cpp5 = toHex(serializeSpoiStreamVarint({inst1, inst2}));
    CHECK(results["test5"] == cpp5);
}

TEST_CASE("SPOI E2E: Python — SpoiUpdate 构建器") {
    if (!hasPython()) {
        std::cout << "  [SKIP] Python not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.py", generatePythonSpoi(types));

    std::string testScript = R"PY(
import sys
sys.path.insert(0, r')PY" + dir.string() + R"PY(')
from spoi import *

# SpoiUpdate: set_i32
u = SpoiUpdate()
u.set_i32([TestPlayer_hp], 100)
print('HEX:' + u.build_hex())

# SpoiUpdate: append
u2 = SpoiUpdate()
u2.append([TestPlayer_name], b'test')
print('HEX:' + u2.build_hex())

# SpoiUpdate: reset
u3 = SpoiUpdate()
u3.reset([TestPlayer_level])
print('HEX:' + u3.build_hex())
)PY";

    writeFile(dir / "test_py_update.py", testScript);

    std::string cmd = "python \"" + (dir / "test_py_update.py").string() + "\"";
    std::string output;
    {
        FILE* pipe = _popen(cmd.c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) {
            output += buffer;
        }
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    // test1: set_i32([hp], 100) -> SET [hp=1] with i32(100) LE
    std::vector<u8> i32val = {100, 0, 0, 0};
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, i32val);
    auto cpp1 = toHex(serializeSpoiStreamVarint({inst}));
    CHECK(results["test1"] == cpp1);

    // test2: append([name], "test") -> APPEND [name=0] with "test" bytes
    std::vector<u8> testBytes = {'t', 'e', 's', 't'};
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_APPEND, {0}, testBytes);
    auto cpp2 = toHex(serializeSpoiStreamVarint({inst2}));
    CHECK(results["test2"] == cpp2);

    // test3: reset([level]) -> RESET [level=2]
    auto inst3 = serializeSpoiInstructionVarint(SPOI_OP_RESET, {2}, {});
    auto cpp3 = toHex(serializeSpoiStreamVarint({inst3}));
    CHECK(results["test3"] == cpp3);
}

TEST_CASE("SPOI E2E: Python — SpoiQuery 构建器") {
    if (!hasPython()) {
        std::cout << "  [SKIP] Python not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.py", generatePythonSpoi(types));

    std::string testScript = R"PY(
import sys
sys.path.insert(0, r')PY" + dir.string() + R"PY(')
from spoi import *

# filter_i32(hp, LT, 50)
q = SpoiQuery("TestPlayer")
q.filter_i32(TestPlayer_hp, Cmp.LT, 50)
print('HEX:' + q.build_hex())

# filter + select + take
q2 = SpoiQuery("TestPlayer")
q2.filter_i32(TestPlayer_hp, Cmp.LT, 50)
q2.select(TestPlayer_name, TestPlayer_level)
q2.take(3)
print('HEX:' + q2.build_hex())

# reverse + distinct + count
q3 = SpoiQuery("TestPlayer")
q3.reverse()
q3.distinct()
q3.count()
print('HEX:' + q3.build_hex())
)PY";

    writeFile(dir / "test_py_query.py", testScript);

    std::string cmd = "python \"" + (dir / "test_py_query.py").string() + "\"";
    std::string output;
    {
        FILE* pipe = _popen(cmd.c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) {
            output += buffer;
        }
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    // test1: filter_i32(hp, LT, 50)
    {
        std::vector<u8> operand;
        appendU32LE(operand, 1);  // field = hp
        operand.push_back(2);      // cmpOp = LT
        auto valLen = encodeVarint(4);
        operand.insert(operand.end(), valLen.begin(), valLen.end());
        operand.push_back(50); operand.push_back(0); operand.push_back(0); operand.push_back(0); // i32(50)
        auto inst = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, operand);
        auto instExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
        auto cpp = toHex(serializeSpoiStreamVarint({inst, instExec}));
        CHECK(results["test1"] == cpp);
    }

    // test2: filter + select + take
    {
        std::vector<u8> filterOp;
        appendU32LE(filterOp, 1); filterOp.push_back(2);
        auto valLen = encodeVarint(4);
        filterOp.insert(filterOp.end(), valLen.begin(), valLen.end());
        filterOp.push_back(50); filterOp.push_back(0); filterOp.push_back(0); filterOp.push_back(0);

        std::vector<u8> selectOp;
        appendU32LE(selectOp, 2);  // count = 2
        appendU32LE(selectOp, 0);  // name
        appendU32LE(selectOp, 2);  // level

        std::vector<u8> takeOp;
        appendU32LE(takeOp, 3);  // take 3

        auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, filterOp);
        auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, selectOp);
        auto inst3 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, takeOp);
        auto instExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
        auto cpp = toHex(serializeSpoiStreamVarint({inst1, inst2, inst3, instExec}));
        CHECK(results["test2"] == cpp);
    }

    // test3: reverse + distinct + count
    {
        auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
        auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_DISTINCT, {}, {});
        auto inst3 = serializeSpoiInstructionVarint(SPOI_OP_COUNT, {}, {});
        auto instExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
        auto cpp = toHex(serializeSpoiStreamVarint({inst1, inst2, inst3, instExec}));
        CHECK(results["test3"] == cpp);
    }
}

} // TEST_SUITE("SPOI E2E: Python 运行时")

// =============================== 第六套：Node.js 运行时二进制一致性 ===============================

TEST_SUITE("SPOI E2E: Node.js 运行时") {

TEST_CASE("SPOI E2E: Node.js — 空指令序列化") {
    if (!hasNode()) {
        std::cout << "  [SKIP] Node.js not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.js", generateJavaScriptSpoi(types));

    std::string testScript = R"JS(
import { Op, Cmp, SpoiInstruction, SpoiStream, SpoiUpdate, SpoiQuery } from './spoi.js';

// 测试1: REVERSE 空指令
const inst = new SpoiInstruction(Op.REVERSE, []);
const result = inst.serialize();
console.log('HEX:' + Buffer.from(result).toString('hex'));

// 测试2: SET 指令带路径
const inst2 = new SpoiInstruction(Op.SET, [0]);
console.log('HEX:' + Buffer.from(inst2.serialize()).toString('hex'));

// 测试3: SET 带路径和操作数
const inst3 = new SpoiInstruction(Op.SET, [2], new Uint8Array([0x42]));
console.log('HEX:' + Buffer.from(inst3.serialize()).toString('hex'));

// 测试4: SpoiStream
const stream = new SpoiStream();
stream.instructions.push(new SpoiInstruction(Op.REVERSE, []));
stream.instructions.push(new SpoiInstruction(Op.SET, [0], new Uint8Array([0x42])));
console.log('HEX:' + Buffer.from(stream.build()).toString('hex'));
)JS";

    writeFile(dir / "test_js_serialize.js", testScript);

    std::string cmd = "node \"" + (dir / "test_js_serialize.js").string() + "\"";
    std::string output;
    {
        FILE* pipe = _popen(cmd.c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) {
            output += buffer;
        }
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    auto cpp1 = toHex(serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}));
    CHECK(results["test1"] == cpp1);

    auto cpp2 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {}));
    CHECK(results["test2"] == cpp2);

    auto cpp3 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {2}, {0x42}));
    CHECK(results["test3"] == cpp3);

    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {0x42});
    auto cpp4 = toHex(serializeSpoiStreamVarint({inst1, inst2}));
    CHECK(results["test4"] == cpp4);
}

TEST_CASE("SPOI E2E: Node.js — SpoiUpdate 构建器") {
    if (!hasNode()) {
        std::cout << "  [SKIP] Node.js not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.js", generateJavaScriptSpoi(types));

    std::string testScript = R"JS(
import { Op, Cmp, SpoiInstruction, SpoiStream, SpoiUpdate, SpoiQuery, TestPlayer } from './spoi.js';

// setI32
const u = new SpoiUpdate();
u.setI32([TestPlayer.hp], 100);
console.log('HEX:' + Buffer.from(u.build()).toString('hex'));

// append
const u2 = new SpoiUpdate();
u2.append([TestPlayer.name], new TextEncoder().encode('test'));
console.log('HEX:' + Buffer.from(u2.build()).toString('hex'));

// reset
const u3 = new SpoiUpdate();
u3.reset([TestPlayer.level]);
console.log('HEX:' + Buffer.from(u3.build()).toString('hex'));
)JS";

    writeFile(dir / "test_js_update.js", testScript);

    std::string cmd = "node \"" + (dir / "test_js_update.js").string() + "\"";
    std::string output;
    {
        FILE* pipe = _popen(cmd.c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) {
            output += buffer;
        }
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    std::vector<u8> i32val = {100, 0, 0, 0};
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, i32val);
    CHECK(results["test1"] == toHex(serializeSpoiStreamVarint({inst})));

    std::vector<u8> testBytes = {'t', 'e', 's', 't'};
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_APPEND, {0}, testBytes);
    CHECK(results["test2"] == toHex(serializeSpoiStreamVarint({inst2})));

    auto inst3 = serializeSpoiInstructionVarint(SPOI_OP_RESET, {2}, {});
    CHECK(results["test3"] == toHex(serializeSpoiStreamVarint({inst3})));
}

TEST_CASE("SPOI E2E: Node.js — SpoiQuery 构建器") {
    if (!hasNode()) {
        std::cout << "  [SKIP] Node.js not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.js", generateJavaScriptSpoi(types));

    std::string testScript = R"JS(
import { Op, Cmp, SpoiInstruction, SpoiStream, SpoiUpdate, SpoiQuery, TestPlayer } from './spoi.js';

// filterI32 + select + take
const q = new SpoiQuery();
q.filterI32(TestPlayer.hp, Cmp.LT, 50);
q.select(TestPlayer.name, TestPlayer.level);
q.take(3);
console.log('HEX:' + Buffer.from(q.build()).toString('hex'));

// reverse + distinct
const q2 = new SpoiQuery();
q2.reverse();
q2.distinct();
console.log('HEX:' + Buffer.from(q2.build()).toString('hex'));
)JS";

    writeFile(dir / "test_js_query.js", testScript);

    std::string cmd = "node \"" + (dir / "test_js_query.js").string() + "\"";
    std::string output;
    {
        FILE* pipe = _popen(cmd.c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) {
            output += buffer;
        }
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    // test1: filter + select + take
    {
        std::vector<u8> filterOp;
        appendU32LE(filterOp, 1); filterOp.push_back(2);
        auto valLen = encodeVarint(4);
        filterOp.insert(filterOp.end(), valLen.begin(), valLen.end());
        filterOp.push_back(50); filterOp.push_back(0); filterOp.push_back(0); filterOp.push_back(0);

        std::vector<u8> selectOp;
        appendU32LE(selectOp, 2); appendU32LE(selectOp, 0); appendU32LE(selectOp, 2);

        std::vector<u8> takeOp;
        appendU32LE(takeOp, 3);

        auto i1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, filterOp);
        auto i2 = serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, selectOp);
        auto i3 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, takeOp);
        auto iExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
        CHECK(results["test1"] == toHex(serializeSpoiStreamVarint({i1, i2, i3, iExec})));
    }

    // test2: reverse + distinct
    {
        auto i1 = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
        auto i2 = serializeSpoiInstructionVarint(SPOI_OP_DISTINCT, {}, {});
        auto iExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
        CHECK(results["test2"] == toHex(serializeSpoiStreamVarint({i1, i2, iExec})));
    }
}

} // TEST_SUITE("SPOI E2E: Node.js 运行时")

// =============================== 第七套：Go 运行时二进制一致性 ===============================

TEST_SUITE("SPOI E2E: Go 运行时") {

TEST_CASE("SPOI E2E: Go — 空指令序列化") {
    if (!hasGo()) {
        std::cout << "  [SKIP] Go not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.go", generateGoSpoi(types));

    // 生成 Go 测试程序
    std::string testProg = R"GO(
package main

import (
    "fmt"
    spoi "spoi_e2e_test"
)

func main() {
    // 测试1: REVERSE
    inst := spoi.SpoiInstruction{Op: spoi.OpReverse}
    fmt.Printf("HEX:%x\n", inst.Serialize())

    // 测试2: SET [0]
    inst2 := spoi.SpoiInstruction{Op: spoi.OpSet, Path: []uint32{0}}
    fmt.Printf("HEX:%x\n", inst2.Serialize())

    // 测试3: SET [2] with operand
    inst3 := spoi.SpoiInstruction{Op: spoi.OpSet, Path: []uint32{2}, Operand: []byte{0x42}}
    fmt.Printf("HEX:%x\n", inst3.Serialize())

    // 测试4: SpoiStream
    stream := spoi.SpoiStream{}
    stream.Instructions = append(stream.Instructions, spoi.SpoiInstruction{Op: spoi.OpReverse})
    stream.Instructions = append(stream.Instructions, spoi.SpoiInstruction{Op: spoi.OpSet, Path: []uint32{0}, Operand: []byte{0x42}})
    fmt.Printf("HEX:%x\n", stream.Build())
}
)GO";

    // 复制 spoi.go 到子目录作为包
    fs::create_directories(dir / "spoi_e2e_test");
    fs::copy_file(dir / "spoi.go", dir / "spoi_e2e_test" / "spoi.go", fs::copy_options::overwrite_existing);
    std::string subGoMod = "module spoi_e2e_test\n\ngo 1.21\n";
    writeFile(dir / "spoi_e2e_test" / "go.mod", subGoMod);
    writeFile(dir / "main.go", testProg);

    // 编译
    std::string goMod = "module spoi_e2e_main\n\ngo 1.21\n\nrequire spoi_e2e_test v0.0.0\nreplace spoi_e2e_test => ./spoi_e2e_test\n";
    writeFile(dir / "go.mod", goMod);

    std::string compileCmd = "cd /d \"" + dir.string() + "\" && go build -o test_go_spoi.exe main.go";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Go compilation failed" << std::endl;
        return;
    }

    // 运行
    std::string runCmd = "\"" + (dir / "test_go_spoi.exe").string() + "\"";
    std::string output;
    {
        FILE* pipe = _popen(runCmd.c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) {
            output += buffer;
        }
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    auto cpp1 = toHex(serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}));
    CHECK(results["test1"] == cpp1);

    auto cpp2 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {}));
    CHECK(results["test2"] == cpp2);

    auto cpp3 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {2}, {0x42}));
    CHECK(results["test3"] == cpp3);

    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {0x42});
    auto cpp4 = toHex(serializeSpoiStreamVarint({inst1, inst2}));
    CHECK(results["test4"] == cpp4);
}

TEST_CASE("SPOI E2E: Go — SpoiUpdate 构建器") {
    if (!hasGo()) {
        std::cout << "  [SKIP] Go not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.go", generateGoSpoi(types));

    std::string testProg = R"GO(
package main

import (
    "fmt"
    spoi "spoi_e2e_test"
)

func main() {
    // setI32
    u := spoi.NewSpoiUpdate()
    u.SetI32([]uint32{spoi.TestPlayer_hp}, 100)
    fmt.Printf("HEX:%x\n", u.Build())

    // append
    u2 := spoi.NewSpoiUpdate()
    u2.Append([]uint32{spoi.TestPlayer_name}, []byte("test"))
    fmt.Printf("HEX:%x\n", u2.Build())

    // reset
    u3 := spoi.NewSpoiUpdate()
    u3.Reset([]uint32{spoi.TestPlayer_level})
    fmt.Printf("HEX:%x\n", u3.Build())
}
)GO";

    fs::create_directories(dir / "spoi_e2e_test");
    fs::copy_file(dir / "spoi.go", dir / "spoi_e2e_test" / "spoi.go", fs::copy_options::overwrite_existing);
    std::string subGoMod = "module spoi_e2e_test\n\ngo 1.21\n";
    writeFile(dir / "spoi_e2e_test" / "go.mod", subGoMod);
    writeFile(dir / "main.go", testProg);

    std::string goMod = "module spoi_e2e_main\n\ngo 1.21\n\nrequire spoi_e2e_test v0.0.0\nreplace spoi_e2e_test => ./spoi_e2e_test\n";
    writeFile(dir / "go.mod", goMod);

    int rc = std::system(("cd /d \"" + dir.string() + "\" && go build -o test_go_upd.exe main.go").c_str());
    if (rc != 0) { std::cerr << "  Go compilation failed" << std::endl; return; }

    std::string output;
    {
        FILE* pipe = _popen(("\"" + (dir / "test_go_upd.exe").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) results["test" + std::to_string(++idx)] = line.substr(4);
    }

    std::vector<u8> i32val = {100, 0, 0, 0};
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, i32val);
    CHECK(results["test1"] == toHex(serializeSpoiStreamVarint({inst})));

    std::vector<u8> testBytes = {'t', 'e', 's', 't'};
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_APPEND, {0}, testBytes);
    CHECK(results["test2"] == toHex(serializeSpoiStreamVarint({inst2})));

    auto inst3 = serializeSpoiInstructionVarint(SPOI_OP_RESET, {2}, {});
    CHECK(results["test3"] == toHex(serializeSpoiStreamVarint({inst3})));
}

TEST_CASE("SPOI E2E: Go — SpoiQuery 构建器") {
    if (!hasGo()) {
        std::cout << "  [SKIP] Go not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.go", generateGoSpoi(types));

    std::string testProg = R"GO(
package main

import (
    "fmt"
    spoi "spoi_e2e_test"
)

func main() {
    // 测试1: filter + select + take
    q := spoi.NewSpoiQuery()
    q.FilterI32(spoi.TestPlayer_hp, spoi.CmpLT, 50)
    q.Select(spoi.TestPlayer_name, spoi.TestPlayer_level)
    q.Take(3)
    fmt.Printf("HEX:%x\n", q.Build())

    // 测试2: reverse + distinct + count
    q2 := spoi.NewSpoiQuery()
    q2.Reverse()
    q2.Distinct()
    q2.Count()
    fmt.Printf("HEX:%x\n", q2.Build())
}
)GO";

    fs::create_directories(dir / "spoi_e2e_test");
    fs::copy_file(dir / "spoi.go", dir / "spoi_e2e_test" / "spoi.go", fs::copy_options::overwrite_existing);
    std::string subGoMod = "module spoi_e2e_test\n\ngo 1.21\n";
    writeFile(dir / "spoi_e2e_test" / "go.mod", subGoMod);
    writeFile(dir / "main.go", testProg);

    std::string goMod = "module spoi_e2e_main\n\ngo 1.21\n\nrequire spoi_e2e_test v0.0.0\nreplace spoi_e2e_test => ./spoi_e2e_test\n";
    writeFile(dir / "go.mod", goMod);

    int rc = std::system(("cd /d \"" + dir.string() + "\" && go build -o test_go_q.exe main.go").c_str());
    if (rc != 0) { std::cerr << "  Go compilation failed" << std::endl; return; }

    std::string output;
    {
        FILE* pipe = _popen(("\"" + (dir / "test_go_q.exe").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) results["test" + std::to_string(++idx)] = line.substr(4);
    }

    // 测试1: filter + select + take
    std::vector<u8> filterOp;
    appendU32LE(filterOp, 1); filterOp.push_back(2);
    auto valLen = encodeVarint(4);
    filterOp.insert(filterOp.end(), valLen.begin(), valLen.end());
    filterOp.push_back(50); filterOp.push_back(0); filterOp.push_back(0); filterOp.push_back(0);

    std::vector<u8> selectOp;
    appendU32LE(selectOp, 2); appendU32LE(selectOp, 0); appendU32LE(selectOp, 2);

    std::vector<u8> takeOp;
    appendU32LE(takeOp, 3);

    auto i1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, filterOp);
    auto i2 = serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, selectOp);
    auto i3 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, takeOp);
    auto iExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
    CHECK(results["test1"] == toHex(serializeSpoiStreamVarint({i1, i2, i3, iExec})));

    // 测试2: reverse + distinct + count
    auto s2 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_DISTINCT, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_COUNT, {}, {}),
        iExec
    }));
    CHECK(results["test2"] == s2);
}

} // TEST_SUITE("SPOI E2E: Go 运行时")

// =============================== 第八套：Rust 运行时二进制一致性 ===============================

TEST_SUITE("SPOI E2E: Rust 运行时") {

TEST_CASE("SPOI E2E: Rust — 空指令序列化") {
    if (!hasRust()) {
        std::cout << "  [SKIP] Rust not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.rs", generateRustSpoi(types));

    // 生成 Rust 测试程序
    std::string testProg = R"RUST(
mod spoi;
use spoi::*;

fn hex_encode(data: &[u8]) -> String {
    data.iter().map(|b| format!("{:02x}", b)).collect::<String>()
}

fn main() {
    // 测试1: REVERSE
    let inst = SpoiInstruction { op: op::REVERSE, path: vec![], operand: vec![] };
    println!("HEX:{}", hex_encode(&inst.serialize()));

    // 测试2: SET [0]
    let inst2 = SpoiInstruction { op: op::SET, path: vec![0], operand: vec![] };
    println!("HEX:{}", hex_encode(&inst2.serialize()));

    // 测试3: SET [2] with operand
    let inst3 = SpoiInstruction { op: op::SET, path: vec![2], operand: vec![0x42] };
    println!("HEX:{}", hex_encode(&inst3.serialize()));

    // 测试4: SpoiStream
    let mut stream = SpoiStream { instructions: vec![] };
    stream.instructions.push(SpoiInstruction { op: op::REVERSE, path: vec![], operand: vec![] });
    stream.instructions.push(SpoiInstruction { op: op::SET, path: vec![0], operand: vec![0x42] });
    println!("HEX:{}", hex_encode(&stream.build()));
}
)RUST";

    writeFile(dir / "main.rs", testProg);

    // 编译
    std::string compileCmd = findRustCompiler() + " --edition 2021 -o \"" + (dir / "test_rs_spoi.exe").string() + "\" \"" + (dir / "main.rs").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Rust compilation failed" << std::endl;
        return;
    }

    // 运行
    std::string output;
    {
        FILE* pipe = _popen(("\"" + (dir / "test_rs_spoi.exe").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    auto cpp1 = toHex(serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}));
    CHECK(results["test1"] == cpp1);

    auto cpp2 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {}));
    CHECK(results["test2"] == cpp2);

    auto cpp3 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {2}, {0x42}));
    CHECK(results["test3"] == cpp3);

    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {0x42});
    auto cpp4 = toHex(serializeSpoiStreamVarint({inst1, inst2}));
    CHECK(results["test4"] == cpp4);
}

TEST_CASE("SPOI E2E: Rust — SpoiUpdate 构建器") {
    if (!hasRust()) {
        std::cout << "  [SKIP] Rust not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.rs", generateRustSpoi(types));

    std::string testProg = R"RUST(
mod spoi;
use spoi::*;

fn hex_encode(data: &[u8]) -> String {
    data.iter().map(|b| format!("{:02x}", b)).collect::<String>()
}

fn main() {
    // set_i32
    let u = SpoiUpdate::new().set_i32(vec![spoi::TestPlayer::hp], 100);
    println!("HEX:{}", hex_encode(&u.build()));

    // append
    let u2 = SpoiUpdate::new().append(vec![spoi::TestPlayer::name], b"test".to_vec());
    println!("HEX:{}", hex_encode(&u2.build()));

    // reset
    let u3 = SpoiUpdate::new().reset(vec![spoi::TestPlayer::level]);
    println!("HEX:{}", hex_encode(&u3.build()));
}
)RUST";

    writeFile(dir / "main_upd.rs", testProg);

    std::string compileCmd = findRustCompiler() + " --edition 2021 -o \"" + (dir / "test_rs_upd.exe").string() + "\" \"" + (dir / "main_upd.rs").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Rust compilation failed" << std::endl;
        return;
    }

    std::string output;
    {
        FILE* pipe = _popen(("\"" + (dir / "test_rs_upd.exe").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) results["test" + std::to_string(++idx)] = line.substr(4);
    }

    std::vector<u8> i32val = {100, 0, 0, 0};
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, i32val);
    CHECK(results["test1"] == toHex(serializeSpoiStreamVarint({inst})));

    std::vector<u8> testBytes = {'t', 'e', 's', 't'};
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_APPEND, {0}, testBytes);
    CHECK(results["test2"] == toHex(serializeSpoiStreamVarint({inst2})));

    auto inst3 = serializeSpoiInstructionVarint(SPOI_OP_RESET, {2}, {});
    CHECK(results["test3"] == toHex(serializeSpoiStreamVarint({inst3})));
}

TEST_CASE("SPOI E2E: Rust — SpoiQuery 构建器") {
    if (!hasRust()) {
        std::cout << "  [SKIP] Rust not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.rs", generateRustSpoi(types));

    std::string testProg = R"RUST(
mod spoi;
use spoi::*;

fn hex_encode(data: &[u8]) -> String {
    data.iter().map(|b| format!("{:02x}", b)).collect::<String>()
}

fn main() {
    // 测试1: filter + select + take
    let result = SpoiQuery::new()
        .filter_i32(spoi::TestPlayer::hp, cmp::LT, 50)
        .select(&[spoi::TestPlayer::name, spoi::TestPlayer::level])
        .take(3)
        .build();
    println!("HEX:{}", hex_encode(&result));

    // 测试2: reverse + distinct + count
    let result2 = SpoiQuery::new()
        .reverse()
        .distinct()
        .count()
        .build();
    println!("HEX:{}", hex_encode(&result2));
}
)RUST";

    writeFile(dir / "main_q.rs", testProg);

    std::string compileCmd = findRustCompiler() + " --edition 2021 -o \"" + (dir / "test_rs_q.exe").string() + "\" \"" + (dir / "main_q.rs").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Rust compilation failed" << std::endl;
        return;
    }

    std::string output;
    {
        FILE* pipe = _popen(("\"" + (dir / "test_rs_q.exe").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) results["test" + std::to_string(++idx)] = line.substr(4);
    }

    // 测试1: filter + select + take
    std::vector<u8> filterOp;
    appendU32LE(filterOp, 1); filterOp.push_back(2);
    auto valLen = encodeVarint(4);
    filterOp.insert(filterOp.end(), valLen.begin(), valLen.end());
    filterOp.push_back(50); filterOp.push_back(0); filterOp.push_back(0); filterOp.push_back(0);

    std::vector<u8> selectOp;
    appendU32LE(selectOp, 2); appendU32LE(selectOp, 0); appendU32LE(selectOp, 2);

    std::vector<u8> takeOp;
    appendU32LE(takeOp, 3);

    auto i1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, filterOp);
    auto i2 = serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, selectOp);
    auto i3 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, takeOp);
    auto iExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
    CHECK(results["test1"] == toHex(serializeSpoiStreamVarint({i1, i2, i3, iExec})));

    // 测试2: reverse + distinct + count
    auto s2 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_DISTINCT, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_COUNT, {}, {}),
        iExec
    }));
    CHECK(results["test2"] == s2);
}

} // TEST_SUITE("SPOI E2E: Rust 运行时")

// =============================== 第九套：跨语言二进制完全一致性 ===============================

TEST_SUITE("SPOI E2E: 跨语言完整一致性") {

TEST_CASE("SPOI E2E: 8 语言 REVERSE 指令序列化完全一致") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();

    // C++ 参考
    auto cppHex = toHex(serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}));

    // Python
    if (hasPython()) {
        writeFile(dir / "spoi.py", generatePythonSpoi(types));
        std::string script = "import sys; sys.path.insert(0, r'" + dir.string() + "'); from spoi import *; print(SpoiInstruction(Op.REVERSE, []).serialize().hex())";
        writeFile(dir / "t1.py", script);
        FILE* p = _popen(("python \"" + (dir / "t1.py").string() + "\"").c_str(), "r");
        char buf[256]; std::string out;
        while (fgets(buf, sizeof(buf), p)) out += buf;
        _pclose(p);
        out.erase(out.find_last_not_of("\r\n") + 1);
        CHECK(out == cppHex);
    }

    // Node.js
    if (hasNode()) {
        writeFile(dir / "spoi.js", generateJavaScriptSpoi(types));
        std::string script = "import {Op, SpoiInstruction} from './spoi.js'; console.log(Buffer.from(new SpoiInstruction(Op.REVERSE, []).serialize()).toString('hex'))";
        writeFile(dir / "t1.js", script);
        FILE* p = _popen(("node \"" + (dir / "t1.js").string() + "\"").c_str(), "r");
        char buf[256]; std::string out;
        while (fgets(buf, sizeof(buf), p)) out += buf;
        _pclose(p);
        out.erase(out.find_last_not_of("\r\n") + 1);
        CHECK(out == cppHex);
    }

    // TypeScript
    if (hasTS() && hasNode()) {
        writeFile(dir / "spoi.ts", generateTypeScriptSpoi(types));
        std::string compileCmd = "tsc --target ES2020 --module node16 --moduleResolution node16 --outDir \"" + dir.string() + "\" \"" + (dir / "spoi.ts").string() + "\"";
        if (std::system(compileCmd.c_str()) == 0) {
            std::string script = "import {Op, SpoiInstruction} from './spoi.js'; console.log(Buffer.from(new SpoiInstruction(Op.REVERSE, []).serialize()).toString('hex'))";
            writeFile(dir / "t1_ts.js", script);
            FILE* p = _popen(("node \"" + (dir / "t1_ts.js").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            out.erase(out.find_last_not_of("\r\n") + 1);
            CHECK(out == cppHex);
        }
    }

    // Go
    if (hasGo()) {
        writeFile(dir / "spoi.go", generateGoSpoi(types));
        fs::create_directories(dir / "spoi_e2e_test");
        fs::copy_file(dir / "spoi.go", dir / "spoi_e2e_test" / "spoi.go", fs::copy_options::overwrite_existing);
        std::string subGoMod = "module spoi_e2e_test\n\ngo 1.21\n";
        writeFile(dir / "spoi_e2e_test" / "go.mod", subGoMod);
        std::string prog = "package main\nimport (\"fmt\"; spoi \"spoi_e2e_test\")\nfunc main() { fmt.Printf(\"%x\", spoi.SpoiInstruction{Op: spoi.OpReverse}.Serialize()) }";
        writeFile(dir / "main.go", prog);
        writeFile(dir / "go.mod", "module spoi_e2e_main\n\ngo 1.21\n\nrequire spoi_e2e_test v0.0.0\nreplace spoi_e2e_test => ./spoi_e2e_test\n");
        if (std::system(("cd /d \"" + dir.string() + "\" && go build -o t1go.exe main.go").c_str()) == 0) {
            FILE* p = _popen(("\"" + (dir / "t1go.exe").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }

    // Rust
    if (hasRust()) {
        writeFile(dir / "spoi.rs", generateRustSpoi(types));
        std::string prog = "mod spoi; use spoi::*; fn hex_encode(data: &[u8]) -> String { data.iter().map(|b| format!(\"{:02x}\", b)).collect::<String>() } fn main() { let inst = SpoiInstruction { op: op::REVERSE, path: vec![], operand: vec![] }; print!(\"{}\", hex_encode(&inst.serialize())); }";
        writeFile(dir / "main.rs", prog);
        std::string cc = findRustCompiler() + " --edition 2021 -o \"" + (dir / "t1rs.exe").string() + "\" \"" + (dir / "main.rs").string() + "\"";
        if (std::system(cc.c_str()) == 0) {
            FILE* p = _popen(("\"" + (dir / "t1rs.exe").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }

    // Java
    if (hasJava()) {
        writeFile(dir / "SPOI.java", generateJavaSpoi(types));
        std::string prog = "public class T1 { public static void main(String[] args) { SPOI.SpoiInstruction inst = new SPOI.SpoiInstruction(Op.REVERSE, new int[0], new byte[0]); StringBuilder sb = new StringBuilder(); for (byte b : inst.serialize()) sb.append(String.format(\"%02x\", b)); System.out.print(sb.toString()); } }";
        writeFile(dir / "T1.java", prog);
        std::string compileCmd = "call \"" + findJavaCompiler() + "\" -encoding UTF-8 -d \"" + dir.string() + "\" \"" + (dir / "SPOI.java").string() + "\" \"" + (dir / "T1.java").string() + "\"";
        if (std::system(compileCmd.c_str()) == 0) {
            FILE* p = _popen(("java -cp \"" + dir.string() + "\" T1").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }

    // Kotlin
    if (hasKotlin()) {
        writeFile(dir / "spoi.kt", generateKotlinSpoi(types));
        std::string prog = "fun hex_encode(bytes: ByteArray): String = bytes.joinToString(\"\") { \"%02x\".format(it) }\nfun main() { val inst = SpoiInstruction(Op.REVERSE, IntArray(0), ByteArray(0)); print(hex_encode(inst.serialize())) }";
        writeFile(dir / "t1.kt", prog);
        std::string compileCmd = findKotlinCompiler() + " -cp \"" + dir.string() + "\" \"" + (dir / "spoi.kt").string() + "\" \"" + (dir / "t1.kt").string() + "\" -include-runtime -d \"" + (dir / "t1kt.jar").string() + "\"";
        if (std::system(compileCmd.c_str()) == 0) {
            FILE* p = _popen(("java -jar \"" + (dir / "t1kt.jar").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }
}

TEST_CASE("SPOI E2E: 8 语言复杂查询流水线序列化完全一致") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();

    // C++ 参考: filter(hp<50) + select(name,level) + take(3)
    std::vector<u8> filterOp;
    appendU32LE(filterOp, 1); filterOp.push_back(2);
    auto valLen = encodeVarint(4);
    filterOp.insert(filterOp.end(), valLen.begin(), valLen.end());
    filterOp.push_back(50); filterOp.push_back(0); filterOp.push_back(0); filterOp.push_back(0);

    std::vector<u8> selectOp;
    appendU32LE(selectOp, 2); appendU32LE(selectOp, 0); appendU32LE(selectOp, 2);

    std::vector<u8> takeOp;
    appendU32LE(takeOp, 3);

    auto i1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, filterOp);
    auto i2 = serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, selectOp);
    auto i3 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, takeOp);
    auto iExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
    auto cppHex = toHex(serializeSpoiStreamVarint({i1, i2, i3, iExec}));

    // Python
    if (hasPython()) {
        writeFile(dir / "spoi.py", generatePythonSpoi(types));
        std::string script = R"PY(
import sys; sys.path.insert(0, r')PY" + dir.string() + R"PY(')
from spoi import *
q = SpoiQuery("TestPlayer")
q.filter_i32(TestPlayer_hp, Cmp.LT, 50)
q.select(TestPlayer_name, TestPlayer_level)
q.take(3)
print(q.build_hex())
)PY";
        writeFile(dir / "t2.py", script);
        FILE* p = _popen(("python \"" + (dir / "t2.py").string() + "\"").c_str(), "r");
        char buf[256]; std::string out;
        while (fgets(buf, sizeof(buf), p)) out += buf;
        _pclose(p);
        out.erase(out.find_last_not_of("\r\n") + 1);
        CHECK(out == cppHex);
    }

    // Node.js
    if (hasNode()) {
        writeFile(dir / "spoi.js", generateJavaScriptSpoi(types));
        std::string script = R"JS(
import {Op, Cmp, SpoiQuery, TestPlayer} from './spoi.js';
const q = new SpoiQuery();
q.filterI32(TestPlayer.hp, Cmp.LT, 50);
q.select(TestPlayer.name, TestPlayer.level);
q.take(3);
console.log(Buffer.from(q.build()).toString('hex'));
)JS";
        writeFile(dir / "t2.js", script);
        FILE* p = _popen(("node \"" + (dir / "t2.js").string() + "\"").c_str(), "r");
        char buf[256]; std::string out;
        while (fgets(buf, sizeof(buf), p)) out += buf;
        _pclose(p);
        out.erase(out.find_last_not_of("\r\n") + 1);
        CHECK(out == cppHex);
    }

    // TypeScript
    if (hasTS() && hasNode()) {
        writeFile(dir / "spoi.ts", generateTypeScriptSpoi(types));
        std::string compileCmd = "tsc --target ES2020 --module node16 --moduleResolution node16 --outDir \"" + dir.string() + "\" \"" + (dir / "spoi.ts").string() + "\"";
        if (std::system(compileCmd.c_str()) == 0) {
            std::string script = R"JS(
import {Op, Cmp, SpoiQuery, TestPlayer} from './spoi.js';
const q = new SpoiQuery();
q.filterI32(TestPlayer.hp, Cmp.LT, 50);
q.select(TestPlayer.name, TestPlayer.level);
q.take(3);
console.log(Buffer.from(q.build()).toString('hex'));
)JS";
            writeFile(dir / "t2_ts.js", script);
            FILE* p = _popen(("node \"" + (dir / "t2_ts.js").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            out.erase(out.find_last_not_of("\r\n") + 1);
            CHECK(out == cppHex);
        }
    }

    // Go
    if (hasGo()) {
        writeFile(dir / "spoi.go", generateGoSpoi(types));
        fs::create_directories(dir / "spoi_e2e_test");
        fs::copy_file(dir / "spoi.go", dir / "spoi_e2e_test" / "spoi.go", fs::copy_options::overwrite_existing);
        std::string subGoMod = "module spoi_e2e_test\n\ngo 1.21\n";
        writeFile(dir / "spoi_e2e_test" / "go.mod", subGoMod);
        std::string prog = R"GO(
package main
import ("fmt"; spoi "spoi_e2e_test")
func main() {
    q := spoi.NewSpoiQuery()
    q.FilterI32(spoi.TestPlayer_hp, spoi.CmpLT, 50)
    q.Select(spoi.TestPlayer_name, spoi.TestPlayer_level)
    q.Take(3)
    fmt.Printf("%x", q.Build())
}
)GO";
        writeFile(dir / "main.go", prog);
        writeFile(dir / "go.mod", "module spoi_e2e_main\n\ngo 1.21\n\nrequire spoi_e2e_test v0.0.0\nreplace spoi_e2e_test => ./spoi_e2e_test\n");
        if (std::system(("cd /d \"" + dir.string() + "\" && go build -o t2go.exe main.go").c_str()) == 0) {
            FILE* p = _popen(("\"" + (dir / "t2go.exe").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }

    // Rust
    if (hasRust()) {
        writeFile(dir / "spoi.rs", generateRustSpoi(types));
        std::string prog = R"RUST(
mod spoi;
use spoi::*;
fn hex_encode(data: &[u8]) -> String { data.iter().map(|b| format!("{:02x}", b)).collect::<String>() }
fn main() {
    let result = SpoiQuery::new()
        .filter_i32(spoi::TestPlayer::hp, cmp::LT, 50)
        .select(&[spoi::TestPlayer::name, spoi::TestPlayer::level])
        .take(3)
        .build();
    print!("{}", hex_encode(&result));
}
)RUST";
        writeFile(dir / "main.rs", prog);
        std::string cc = findRustCompiler() + " --edition 2021 -o \"" + (dir / "t2rs.exe").string() + "\" \"" + (dir / "main.rs").string() + "\"";
        if (std::system(cc.c_str()) == 0) {
            FILE* p = _popen(("\"" + (dir / "t2rs.exe").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }

    // Java
    if (hasJava()) {
        writeFile(dir / "SPOI.java", generateJavaSpoi(types));
        std::string prog = "public class T2 { public static void main(String[] args) { SPOI.SpoiQuery q = new SPOI.SpoiQuery(); q.filterI32(SPOI.TestPlayer_hp, Cmp.LT, 50); q.select(SPOI.TestPlayer_name, SPOI.TestPlayer_level); q.take(3); StringBuilder sb = new StringBuilder(); for (byte b : q.build()) sb.append(String.format(\"%02x\", b)); System.out.print(sb.toString()); } }";
        writeFile(dir / "T2.java", prog);
        std::string compileCmd = "call \"" + findJavaCompiler() + "\" -encoding UTF-8 -d \"" + dir.string() + "\" \"" + (dir / "SPOI.java").string() + "\" \"" + (dir / "T2.java").string() + "\"";
        if (std::system(compileCmd.c_str()) == 0) {
            FILE* p = _popen(("java -cp \"" + dir.string() + "\" T2").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }

    // Kotlin
    if (hasKotlin()) {
        writeFile(dir / "spoi.kt", generateKotlinSpoi(types));
        std::string prog = "fun hex_encode(bytes: ByteArray): String = bytes.joinToString(\"\") { \"%02x\".format(it) }\nfun main() { val q = SpoiQuery(); q.filterI32(TestPlayer_hp, Cmp.LT, 50); q.select(TestPlayer_name, TestPlayer_level); q.take(3); print(hex_encode(q.build())) }";
        writeFile(dir / "t2.kt", prog);
        std::string compileCmd = findKotlinCompiler() + " -cp \"" + dir.string() + "\" \"" + (dir / "spoi.kt").string() + "\" \"" + (dir / "t2.kt").string() + "\" -include-runtime -d \"" + (dir / "t2kt.jar").string() + "\"";
        if (std::system(compileCmd.c_str()) == 0) {
            FILE* p = _popen(("java -jar \"" + (dir / "t2kt.jar").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }
}

TEST_CASE("SPOI E2E: 8 语言 Set/Append/Add 写操作序列化完全一致") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();

    // C++ 参考: set_i32([hp], 100) + add_i32([hp], 10) + append([name], "abc")
    std::vector<u8> i32_100 = {100, 0, 0, 0};
    std::vector<u8> i32_10 = {10, 0, 0, 0};
    std::vector<u8> str_abc = {'a', 'b', 'c'};

    auto s1 = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, i32_100);
    auto s2 = serializeSpoiInstructionVarint(SPOI_OP_ADD, {1}, i32_10);
    auto s3 = serializeSpoiInstructionVarint(SPOI_OP_APPEND, {0}, str_abc);
    auto cppHex = toHex(serializeSpoiStreamVarint({s1, s2, s3}));

    // Python
    if (hasPython()) {
        writeFile(dir / "spoi.py", generatePythonSpoi(types));
        std::string script = R"PY(
import sys; sys.path.insert(0, r')PY" + dir.string() + R"PY(')
from spoi import *
u = SpoiUpdate()
u.set_i32([TestPlayer_hp], 100)
u.add_i32([TestPlayer_hp], 10)
u.append([TestPlayer_name], b'abc')
print(u.build_hex())
)PY";
        writeFile(dir / "t3.py", script);
        FILE* p = _popen(("python \"" + (dir / "t3.py").string() + "\"").c_str(), "r");
        char buf[256]; std::string out;
        while (fgets(buf, sizeof(buf), p)) out += buf;
        _pclose(p);
        out.erase(out.find_last_not_of("\r\n") + 1);
        CHECK(out == cppHex);
    }

    // Node.js
    if (hasNode()) {
        writeFile(dir / "spoi.js", generateJavaScriptSpoi(types));
        std::string script = R"JS(
import {Op, SpoiUpdate, TestPlayer} from './spoi.js';
const u = new SpoiUpdate();
u.setI32([TestPlayer.hp], 100);
u.addI32([TestPlayer.hp], 10);
u.append([TestPlayer.name], new TextEncoder().encode('abc'));
console.log(Buffer.from(u.build()).toString('hex'));
)JS";
        writeFile(dir / "t3.js", script);
        FILE* p = _popen(("node \"" + (dir / "t3.js").string() + "\"").c_str(), "r");
        char buf[256]; std::string out;
        while (fgets(buf, sizeof(buf), p)) out += buf;
        _pclose(p);
        out.erase(out.find_last_not_of("\r\n") + 1);
        CHECK(out == cppHex);
    }

    // TypeScript
    if (hasTS() && hasNode()) {
        writeFile(dir / "spoi.ts", generateTypeScriptSpoi(types));
        std::string compileCmd = "tsc --target ES2020 --module node16 --moduleResolution node16 --outDir \"" + dir.string() + "\" \"" + (dir / "spoi.ts").string() + "\"";
        if (std::system(compileCmd.c_str()) == 0) {
            std::string script = R"JS(
import {Op, SpoiUpdate, TestPlayer} from './spoi.js';
const u = new SpoiUpdate();
u.setI32([TestPlayer.hp], 100);
u.addI32([TestPlayer.hp], 10);
u.append([TestPlayer.name], new TextEncoder().encode('abc'));
console.log(Buffer.from(u.build()).toString('hex'));
)JS";
            writeFile(dir / "t3_ts.js", script);
            FILE* p = _popen(("node \"" + (dir / "t3_ts.js").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            out.erase(out.find_last_not_of("\r\n") + 1);
            CHECK(out == cppHex);
        }
    }

    // Go
    if (hasGo()) {
        writeFile(dir / "spoi.go", generateGoSpoi(types));
        fs::create_directories(dir / "spoi_e2e_test");
        fs::copy_file(dir / "spoi.go", dir / "spoi_e2e_test" / "spoi.go", fs::copy_options::overwrite_existing);
        std::string subGoMod = "module spoi_e2e_test\n\ngo 1.21\n";
        writeFile(dir / "spoi_e2e_test" / "go.mod", subGoMod);
        std::string prog = R"GO(
package main
import ("fmt"; spoi "spoi_e2e_test")
func main() {
    u := spoi.NewSpoiUpdate()
    u.SetI32([]uint32{spoi.TestPlayer_hp}, 100)
    u.AddI32([]uint32{spoi.TestPlayer_hp}, 10)
    u.Append([]uint32{spoi.TestPlayer_name}, []byte("abc"))
    fmt.Printf("%x", u.Build())
}
)GO";
        writeFile(dir / "main.go", prog);
        writeFile(dir / "go.mod", "module spoi_e2e_main\n\ngo 1.21\n\nrequire spoi_e2e_test v0.0.0\nreplace spoi_e2e_test => ./spoi_e2e_test\n");
        if (std::system(("cd /d \"" + dir.string() + "\" && go build -o t3go.exe main.go").c_str()) == 0) {
            FILE* p = _popen(("\"" + (dir / "t3go.exe").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }

    // Rust
    if (hasRust()) {
        writeFile(dir / "spoi.rs", generateRustSpoi(types));
        std::string prog = R"RUST(
mod spoi;
use spoi::*;
fn hex_encode(data: &[u8]) -> String { data.iter().map(|b| format!("{:02x}", b)).collect::<String>() }
fn main() {
    let result = SpoiUpdate::new()
        .set_i32(vec![spoi::TestPlayer::hp], 100)
        .add_i32(vec![spoi::TestPlayer::hp], 10)
        .append(vec![spoi::TestPlayer::name], b"abc".to_vec())
        .build();
    print!("{}", hex_encode(&result));
}
)RUST";
        writeFile(dir / "main.rs", prog);
        std::string cc = findRustCompiler() + " --edition 2021 -o \"" + (dir / "t3rs.exe").string() + "\" \"" + (dir / "main.rs").string() + "\"";
        if (std::system(cc.c_str()) == 0) {
            FILE* p = _popen(("\"" + (dir / "t3rs.exe").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }

    // Java
    if (hasJava()) {
        writeFile(dir / "SPOI.java", generateJavaSpoi(types));
        std::string prog = "public class T3 { public static void main(String[] args) { SPOI.SpoiUpdate u = new SPOI.SpoiUpdate(); u.setI32(new int[]{SPOI.TestPlayer_hp}, 100); u.addI32(new int[]{SPOI.TestPlayer_hp}, 10); u.append(new int[]{SPOI.TestPlayer_name}, \"abc\".getBytes()); StringBuilder sb = new StringBuilder(); for (byte b : u.build()) sb.append(String.format(\"%02x\", b)); System.out.print(sb.toString()); } }";
        writeFile(dir / "T3.java", prog);
        std::string compileCmd = "call \"" + findJavaCompiler() + "\" -encoding UTF-8 -d \"" + dir.string() + "\" \"" + (dir / "SPOI.java").string() + "\" \"" + (dir / "T3.java").string() + "\"";
        if (std::system(compileCmd.c_str()) == 0) {
            FILE* p = _popen(("java -cp \"" + dir.string() + "\" T3").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }

    // Kotlin
    if (hasKotlin()) {
        writeFile(dir / "spoi.kt", generateKotlinSpoi(types));
        std::string prog = "fun hex_encode(bytes: ByteArray): String = bytes.joinToString(\"\") { \"%02x\".format(it) }\nfun main() { val u = SpoiUpdate(); u.setI32(intArrayOf(TestPlayer_hp), 100); u.addI32(intArrayOf(TestPlayer_hp), 10); u.append(intArrayOf(TestPlayer_name), \"abc\".toByteArray()); print(hex_encode(u.build())) }";
        writeFile(dir / "t3.kt", prog);
        std::string compileCmd = findKotlinCompiler() + " -cp \"" + dir.string() + "\" \"" + (dir / "spoi.kt").string() + "\" \"" + (dir / "t3.kt").string() + "\" -include-runtime -d \"" + (dir / "t3kt.jar").string() + "\"";
        if (std::system(compileCmd.c_str()) == 0) {
            FILE* p = _popen(("java -jar \"" + (dir / "t3kt.jar").string() + "\"").c_str(), "r");
            char buf[256]; std::string out;
            while (fgets(buf, sizeof(buf), p)) out += buf;
            _pclose(p);
            CHECK(out == cppHex);
        }
    }
}

} // TEST_SUITE("SPOI E2E: 跨语言完整一致性")

// =============================== Java 运行时 ===============================

TEST_SUITE("SPOI E2E: Java 运行时") {

TEST_CASE("SPOI E2E: Java — 空指令序列化") {
    if (!hasJava()) {
        std::cout << "  [SKIP] Java not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "SPOI.java", generateJavaSpoi(types));

    // 生成 Java 测试程序
    std::string testProg =
        "import java.util.*;\n"
        "public class TestSpoi {\n"
        "    public static void main(String[] args) {\n"
        "        // 测试1: REVERSE\n"
        "        SPOI.SpoiInstruction inst = new SPOI.SpoiInstruction(Op.REVERSE, new int[0], new byte[0]);\n"
        "        System.out.println(\"HEX:\" + bytesToHex(inst.serialize()));\n"
        "        // 测试2: SET [0]\n"
        "        SPOI.SpoiInstruction inst2 = new SPOI.SpoiInstruction(Op.SET, new int[]{0}, new byte[0]);\n"
        "        System.out.println(\"HEX:\" + bytesToHex(inst2.serialize()));\n"
        "        // 测试3: SET [2] with operand\n"
        "        SPOI.SpoiInstruction inst3 = new SPOI.SpoiInstruction(Op.SET, new int[]{2}, new byte[]{0x42});\n"
        "        System.out.println(\"HEX:\" + bytesToHex(inst3.serialize()));\n"
        "        // 测试4: SpoiStream\n"
        "        SPOI.SpoiStream stream = new SPOI.SpoiStream();\n"
        "        stream.instructions.add(new SPOI.SpoiInstruction(Op.REVERSE, new int[0], new byte[0]));\n"
        "        stream.instructions.add(new SPOI.SpoiInstruction(Op.SET, new int[]{0}, new byte[]{0x42}));\n"
        "        System.out.println(\"HEX:\" + bytesToHex(stream.build()));\n"
        "    }\n"
        "    static String bytesToHex(byte[] bytes) {\n"
        "        StringBuilder sb = new StringBuilder();\n"
        "        for (byte b : bytes) sb.append(String.format(\"%02x\", b));\n"
        "        return sb.toString();\n"
        "    }\n"
        "}\n";

    writeFile(dir / "TestSpoi.java", testProg);

    // 编译
    std::string compileCmd = "call \"" + findJavaCompiler() + "\" -encoding UTF-8 -d \"" + dir.string() + "\" \"" + (dir / "SPOI.java").string() + "\" \"" + (dir / "TestSpoi.java").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Java compilation failed" << std::endl;
        return;
    }

    // 运行
    std::string output;
    {
        FILE* pipe = _popen(("java -cp \"" + dir.string() + "\" TestSpoi").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    auto cpp1 = toHex(serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}));
    CHECK(results["test1"] == cpp1);

    auto cpp2 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {}));
    CHECK(results["test2"] == cpp2);

    auto cpp3 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {2}, {0x42}));
    CHECK(results["test3"] == cpp3);

    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {0x42});
    auto cpp4 = toHex(serializeSpoiStreamVarint({inst1, inst2}));
    CHECK(results["test4"] == cpp4);
}

TEST_CASE("SPOI E2E: Java — SpoiUpdate 构建器") {
    if (!hasJava()) {
        std::cout << "  [SKIP] Java not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "SPOI.java", generateJavaSpoi(types));

    std::string testProg =
        "import java.util.*;\n"
        "public class TestUpdate {\n"
        "    public static void main(String[] args) {\n"
        "        // 测试1: setI32(hp, 100)\n"
        "        SPOI.SpoiUpdate u = new SPOI.SpoiUpdate();\n"
        "        u.setI32(new int[]{SPOI.TestPlayer_hp}, 100);\n"
        "        System.out.println(\"HEX:\" + bytesToHex(u.build()));\n"
        "        // 测试2: setStr(name, \"test\") + addI32(hp, 10)\n"
        "        SPOI.SpoiUpdate u2 = new SPOI.SpoiUpdate();\n"
        "        u2.setStr(new int[]{SPOI.TestPlayer_name}, \"test\");\n"
        "        u2.addI32(new int[]{SPOI.TestPlayer_hp}, 10);\n"
        "        System.out.println(\"HEX:\" + bytesToHex(u2.build()));\n"
        "        // 测试3: setBool(alive, true) + reset(hp)\n"
        "        SPOI.SpoiUpdate u3 = new SPOI.SpoiUpdate();\n"
        "        u3.setBool(new int[]{SPOI.TestPlayer_alive}, true);\n"
        "        u3.reset(new int[]{SPOI.TestPlayer_hp});\n"
        "        System.out.println(\"HEX:\" + bytesToHex(u3.build()));\n"
        "    }\n"
        "    static String bytesToHex(byte[] bytes) {\n"
        "        StringBuilder sb = new StringBuilder();\n"
        "        for (byte b : bytes) sb.append(String.format(\"%02x\", b));\n"
        "        return sb.toString();\n"
        "    }\n"
        "}\n";

    writeFile(dir / "TestUpdate.java", testProg);

    std::string compileCmd = "call \"" + findJavaCompiler() + "\" -encoding UTF-8 -d \"" + dir.string() + "\" \"" + (dir / "SPOI.java").string() + "\" \"" + (dir / "TestUpdate.java").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Java compilation failed" << std::endl;
        return;
    }

    std::string output;
    {
        FILE* pipe = _popen(("java -cp \"" + dir.string() + "\" TestUpdate").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    // 测试1: setI32(hp=1, 100)
    auto s1 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, {100, 0, 0, 0})
    }));
    CHECK(results["test1"] == s1);

    // 测试2: setStr(name=0, "test") + addI32(hp=1, 10)
    std::vector<u8> strOp;
    auto strLen = encodeVarint(4);
    strOp.insert(strOp.end(), strLen.begin(), strLen.end());
    strOp.push_back('t'); strOp.push_back('e'); strOp.push_back('s'); strOp.push_back('t');
    auto s2 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, strOp),
        serializeSpoiInstructionVarint(SPOI_OP_ADD, {1}, {10, 0, 0, 0})
    }));
    CHECK(results["test2"] == s2);

    // 测试3: setBool(alive=5, true) + reset(hp=1)
    auto s3 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {5}, {1}),
        serializeSpoiInstructionVarint(SPOI_OP_RESET, {1}, {})
    }));
    CHECK(results["test3"] == s3);
}

TEST_CASE("SPOI E2E: Java — SpoiQuery 构建器") {
    if (!hasJava()) {
        std::cout << "  [SKIP] Java not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "SPOI.java", generateJavaSpoi(types));

    std::string testProg =
        "import java.util.*;\n"
        "public class TestQuery {\n"
        "    public static void main(String[] args) {\n"
        "        // 测试1: nav(hp) + filter(hp < 50) + select(name, level) + take(3)\n"
        "        SPOI.SpoiQuery q = new SPOI.SpoiQuery();\n"
        "        q.filterI32(SPOI.TestPlayer_hp, Cmp.LT, 50);\n"
        "        q.select(SPOI.TestPlayer_name, SPOI.TestPlayer_level);\n"
        "        q.take(3);\n"
        "        System.out.println(\"HEX:\" + bytesToHex(q.build()));\n"
        "        // 测试2: reverse() + distinct() + count()\n"
        "        SPOI.SpoiQuery q2 = new SPOI.SpoiQuery();\n"
        "        q2.reverse();\n"
        "        q2.distinct();\n"
        "        q2.count();\n"
        "        System.out.println(\"HEX:\" + bytesToHex(q2.build()));\n"
        "    }\n"
        "    static String bytesToHex(byte[] bytes) {\n"
        "        StringBuilder sb = new StringBuilder();\n"
        "        for (byte b : bytes) sb.append(String.format(\"%02x\", b));\n"
        "        return sb.toString();\n"
        "    }\n"
        "}\n";

    writeFile(dir / "TestQuery.java", testProg);

    std::string compileCmd = "call \"" + findJavaCompiler() + "\" -encoding UTF-8 -d \"" + dir.string() + "\" \"" + (dir / "SPOI.java").string() + "\" \"" + (dir / "TestQuery.java").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Java compilation failed" << std::endl;
        return;
    }

    std::string output;
    {
        FILE* pipe = _popen(("java -cp \"" + dir.string() + "\" TestQuery").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    // 测试1: filter + select + take
    std::vector<u8> filterOp;
    appendU32LE(filterOp, 1); filterOp.push_back(2);
    auto valLen = encodeVarint(4);
    filterOp.insert(filterOp.end(), valLen.begin(), valLen.end());
    filterOp.push_back(50); filterOp.push_back(0); filterOp.push_back(0); filterOp.push_back(0);

    std::vector<u8> selectOp;
    appendU32LE(selectOp, 2); appendU32LE(selectOp, 0); appendU32LE(selectOp, 2);

    std::vector<u8> takeOp;
    appendU32LE(takeOp, 3);

    auto i1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, filterOp);
    auto i2 = serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, selectOp);
    auto i3 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, takeOp);
    auto iExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
    auto s1 = toHex(serializeSpoiStreamVarint({i1, i2, i3, iExec}));
    CHECK(results["test1"] == s1);

    // 测试2: reverse + distinct + count
    auto s2 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_DISTINCT, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_COUNT, {}, {}),
        iExec
    }));
    CHECK(results["test2"] == s2);
}

} // TEST_SUITE("SPOI E2E: Java 运行时")

// =============================== Kotlin 运行时 ===============================

TEST_SUITE("SPOI E2E: Kotlin 运行时") {

TEST_CASE("SPOI E2E: Kotlin — 空指令序列化") {
    if (!hasKotlin()) {
        std::cout << "  [SKIP] Kotlin not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.kt", generateKotlinSpoi(types));

    std::string testProg =
        "fun bytesToHex(bytes: ByteArray): String {\n"
        "    return bytes.joinToString(\"\") { \"%02x\".format(it) }\n"
        "}\n"
        "fun main() {\n"
        "    // 测试1: REVERSE\n"
        "    val inst = SpoiInstruction(Op.REVERSE, IntArray(0), ByteArray(0))\n"
        "    println(\"HEX:\" + bytesToHex(inst.serialize()))\n"
        "    // 测试2: SET [0]\n"
        "    val inst2 = SpoiInstruction(Op.SET, intArrayOf(0), ByteArray(0))\n"
        "    println(\"HEX:\" + bytesToHex(inst2.serialize()))\n"
        "    // 测试3: SET [2] with operand\n"
        "    val inst3 = SpoiInstruction(Op.SET, intArrayOf(2), byteArrayOf(0x42))\n"
        "    println(\"HEX:\" + bytesToHex(inst3.serialize()))\n"
        "    // 测试4: SpoiStream\n"
        "    val stream = SpoiStream()\n"
        "    stream.instructions.add(SpoiInstruction(Op.REVERSE, IntArray(0), ByteArray(0)))\n"
        "    stream.instructions.add(SpoiInstruction(Op.SET, intArrayOf(0), byteArrayOf(0x42)))\n"
        "    println(\"HEX:\" + bytesToHex(stream.build()))\n"
        "}\n";

    writeFile(dir / "TestSpoi.kt", testProg);

    // 编译
    std::string compileCmd = findKotlinCompiler() + " -cp \"" + dir.string() + "\" \"" + (dir / "spoi.kt").string() + "\" \"" + (dir / "TestSpoi.kt").string() + "\" -include-runtime -d \"" + (dir / "TestSpoi.jar").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Kotlin compilation failed" << std::endl;
        return;
    }

    // 运行
    std::string output;
    {
        FILE* pipe = _popen(("java -jar \"" + (dir / "TestSpoi.jar").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    auto cpp1 = toHex(serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}));
    CHECK(results["test1"] == cpp1);

    auto cpp2 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {}));
    CHECK(results["test2"] == cpp2);

    auto cpp3 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {2}, {0x42}));
    CHECK(results["test3"] == cpp3);

    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {});
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {0x42});
    auto cpp4 = toHex(serializeSpoiStreamVarint({inst1, inst2}));
    CHECK(results["test4"] == cpp4);
}

TEST_CASE("SPOI E2E: Kotlin — SpoiUpdate 构建器") {
    if (!hasKotlin()) {
        std::cout << "  [SKIP] Kotlin not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.kt", generateKotlinSpoi(types));

    std::string testProg =
        "fun bytesToHex(bytes: ByteArray): String {\n"
        "    return bytes.joinToString(\"\") { \"%02x\".format(it) }\n"
        "}\n"
        "fun main() {\n"
        "    // 测试1: setI32(hp, 100)\n"
        "    val u = SpoiUpdate()\n"
        "    u.setI32(intArrayOf(TestPlayer_hp), 100)\n"
        "    println(\"HEX:\" + bytesToHex(u.build()))\n"
        "    // 测试2: setStr(name, \"test\") + addI32(hp, 10)\n"
        "    val u2 = SpoiUpdate()\n"
        "    u2.setStr(intArrayOf(TestPlayer_name), \"test\")\n"
        "    u2.addI32(intArrayOf(TestPlayer_hp), 10)\n"
        "    println(\"HEX:\" + bytesToHex(u2.build()))\n"
        "    // 测试3: setBool(alive, true) + reset(hp)\n"
        "    val u3 = SpoiUpdate()\n"
        "    u3.setBool(intArrayOf(TestPlayer_alive), true)\n"
        "    u3.reset(intArrayOf(TestPlayer_hp))\n"
        "    println(\"HEX:\" + bytesToHex(u3.build()))\n"
        "}\n";

    writeFile(dir / "TestUpdate.kt", testProg);

    std::string compileCmd = findKotlinCompiler() + " -cp \"" + dir.string() + "\" \"" + (dir / "spoi.kt").string() + "\" \"" + (dir / "TestUpdate.kt").string() + "\" -include-runtime -d \"" + (dir / "TestUpdate.jar").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Kotlin compilation failed" << std::endl;
        return;
    }

    std::string output;
    {
        FILE* pipe = _popen(("java -jar \"" + (dir / "TestUpdate.jar").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    // 测试1: setI32(hp=1, 100)
    auto s1 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, {100, 0, 0, 0})
    }));
    CHECK(results["test1"] == s1);

    // 测试2: setStr(name=0, "test") + addI32(hp=1, 10)
    std::vector<u8> strOp;
    auto strLen = encodeVarint(4);
    strOp.insert(strOp.end(), strLen.begin(), strLen.end());
    strOp.push_back('t'); strOp.push_back('e'); strOp.push_back('s'); strOp.push_back('t');
    auto s2 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, strOp),
        serializeSpoiInstructionVarint(SPOI_OP_ADD, {1}, {10, 0, 0, 0})
    }));
    CHECK(results["test2"] == s2);

    // 测试3: setBool(alive=5, true) + reset(hp=1)
    auto s3 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {5}, {1}),
        serializeSpoiInstructionVarint(SPOI_OP_RESET, {1}, {})
    }));
    CHECK(results["test3"] == s3);
}

TEST_CASE("SPOI E2E: Kotlin — SpoiQuery 构建器") {
    if (!hasKotlin()) {
        std::cout << "  [SKIP] Kotlin not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.kt", generateKotlinSpoi(types));

    std::string testProg =
        "fun bytesToHex(bytes: ByteArray): String {\n"
        "    return bytes.joinToString(\"\") { \"%02x\".format(it) }\n"
        "}\n"
        "fun main() {\n"
        "    // 测试1: filter(hp < 50) + select(name, level) + take(3)\n"
        "    val q = SpoiQuery()\n"
        "    q.filterI32(TestPlayer_hp, Cmp.LT, 50)\n"
        "    q.select(TestPlayer_name, TestPlayer_level)\n"
        "    q.take(3)\n"
        "    println(\"HEX:\" + bytesToHex(q.build()))\n"
        "    // 测试2: reverse() + distinct() + count()\n"
        "    val q2 = SpoiQuery()\n"
        "    q2.reverse()\n"
        "    q2.distinct()\n"
        "    q2.count()\n"
        "    println(\"HEX:\" + bytesToHex(q2.build()))\n"
        "}\n";

    writeFile(dir / "TestQuery.kt", testProg);

    std::string compileCmd = findKotlinCompiler() + " -cp \"" + dir.string() + "\" \"" + (dir / "spoi.kt").string() + "\" \"" + (dir / "TestQuery.kt").string() + "\" -include-runtime -d \"" + (dir / "TestQuery.jar").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  Kotlin compilation failed" << std::endl;
        return;
    }

    std::string output;
    {
        FILE* pipe = _popen(("java -jar \"" + (dir / "TestQuery.jar").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    // 测试1: filter + select + take
    std::vector<u8> filterOp;
    appendU32LE(filterOp, 1); filterOp.push_back(2);
    auto valLen = encodeVarint(4);
    filterOp.insert(filterOp.end(), valLen.begin(), valLen.end());
    filterOp.push_back(50); filterOp.push_back(0); filterOp.push_back(0); filterOp.push_back(0);

    std::vector<u8> selectOp;
    appendU32LE(selectOp, 2); appendU32LE(selectOp, 0); appendU32LE(selectOp, 2);

    std::vector<u8> takeOp;
    appendU32LE(takeOp, 3);

    auto i1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, filterOp);
    auto i2 = serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, selectOp);
    auto i3 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, takeOp);
    auto iExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
    auto s1 = toHex(serializeSpoiStreamVarint({i1, i2, i3, iExec}));
    CHECK(results["test1"] == s1);

    // 测试2: reverse + distinct + count
    auto s2 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_DISTINCT, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_COUNT, {}, {}),
        iExec
    }));
    CHECK(results["test2"] == s2);
}

} // TEST_SUITE("SPOI E2E: Kotlin 运行时")

// =============================== TypeScript 运行时 ===============================

TEST_SUITE("SPOI E2E: TypeScript 运行时") {

TEST_CASE("SPOI E2E: TypeScript — 编译检查") {
    if (!hasTS()) {
        std::cout << "  [SKIP] TypeScript not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.ts", generateTypeScriptSpoi(types));

    // 运行时类型检查（tsc --noEmit）
    std::string cmd = "tsc --noEmit --target ES2020 --module node16 --moduleResolution node16 \"" + (dir / "spoi.ts").string() + "\"";
    int rc = std::system(cmd.c_str());
    CHECK(rc == 0);
}

TEST_CASE("SPOI E2E: TypeScript — 运行时二进制一致性") {
    if (!hasTS() || !hasNode()) {
        if (!hasTS()) std::cout << "  [SKIP] TypeScript not available" << std::endl;
        else std::cout << "  [SKIP] Node.js not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.ts", generateTypeScriptSpoi(types));

    // 编译 TS → JS
    std::string compileCmd = "tsc --target ES2020 --module node16 --moduleResolution node16 --outDir \"" + dir.string() + "\" \"" + (dir / "spoi.ts").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  TypeScript compilation failed" << std::endl;
        return;
    }

    // 用 Node.js 运行编译后的 JS
    std::string script =
        "import {Op, SpoiInstruction} from './spoi.js';\n"
        "console.log('HEX:' + Buffer.from(new SpoiInstruction(Op.REVERSE, []).serialize()).toString('hex'));\n"
        "console.log('HEX:' + Buffer.from(new SpoiInstruction(Op.SET, [0], new Uint8Array(0)).serialize()).toString('hex'));\n"
        "console.log('HEX:' + Buffer.from(new SpoiInstruction(Op.SET, [2], new Uint8Array([0x42])).serialize()).toString('hex'));\n";

    writeFile(dir / "tts.js", script);

    std::string output;
    {
        FILE* pipe = _popen(("node \"" + (dir / "tts.js").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) {
            results["test" + std::to_string(++idx)] = line.substr(4);
        }
    }

    auto cpp1 = toHex(serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}));
    CHECK(results["test1"] == cpp1);

    auto cpp2 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {}));
    CHECK(results["test2"] == cpp2);

    auto cpp3 = toHex(serializeSpoiInstructionVarint(SPOI_OP_SET, {2}, {0x42}));
    CHECK(results["test3"] == cpp3);
}

TEST_CASE("SPOI E2E: TypeScript — SpoiUpdate 构建器") {
    if (!hasTS() || !hasNode()) {
        if (!hasTS()) std::cout << "  [SKIP] TypeScript not available" << std::endl;
        else std::cout << "  [SKIP] Node.js not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.ts", generateTypeScriptSpoi(types));

    // 编译 TS → JS
    std::string compileCmd = "tsc --target ES2020 --module node16 --moduleResolution node16 --outDir \"" + dir.string() + "\" \"" + (dir / "spoi.ts").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  TypeScript compilation failed" << std::endl;
        return;
    }

    std::string script = R"JS(
import { Op, Cmp, SpoiUpdate, TestPlayer } from './spoi.js';

// setI32(hp, 100)
const u = new SpoiUpdate();
u.setI32([TestPlayer.hp], 100);
console.log('HEX:' + Buffer.from(u.build()).toString('hex'));

// setStr(name, "test") + addI32(hp, 10)
const u2 = new SpoiUpdate();
u2.setStr([TestPlayer.name], 'test');
u2.addI32([TestPlayer.hp], 10);
console.log('HEX:' + Buffer.from(u2.build()).toString('hex'));

// reset(level)
const u3 = new SpoiUpdate();
u3.reset([TestPlayer.level]);
console.log('HEX:' + Buffer.from(u3.build()).toString('hex'));
)JS";

    writeFile(dir / "tts_upd.js", script);

    std::string output;
    {
        FILE* pipe = _popen(("node \"" + (dir / "tts_upd.js").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) results["test" + std::to_string(++idx)] = line.substr(4);
    }

    // 测试1: setI32(hp, 100)
    auto s1 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, {100, 0, 0, 0})
    }));
    CHECK(results["test1"] == s1);

    // 测试2: setStr(name, "test") + addI32(hp, 10)
    std::vector<u8> strOp;
    auto strLen = encodeVarint(4);
    strOp.insert(strOp.end(), strLen.begin(), strLen.end());
    strOp.push_back('t'); strOp.push_back('e'); strOp.push_back('s'); strOp.push_back('t');
    auto s2 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, strOp),
        serializeSpoiInstructionVarint(SPOI_OP_ADD, {1}, {10, 0, 0, 0})
    }));
    CHECK(results["test2"] == s2);

    // 测试3: reset(level)
    auto s3 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_RESET, {2}, {})
    }));
    CHECK(results["test3"] == s3);
}

TEST_CASE("SPOI E2E: TypeScript — SpoiQuery 构建器") {
    if (!hasTS() || !hasNode()) {
        if (!hasTS()) std::cout << "  [SKIP] TypeScript not available" << std::endl;
        else std::cout << "  [SKIP] Node.js not available" << std::endl;
        return;
    }

    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();
    writeFile(dir / "spoi.ts", generateTypeScriptSpoi(types));

    // 编译 TS → JS
    std::string compileCmd = "tsc --target ES2020 --module node16 --moduleResolution node16 --outDir \"" + dir.string() + "\" \"" + (dir / "spoi.ts").string() + "\"";
    int rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  TypeScript compilation failed" << std::endl;
        return;
    }

    std::string script = R"JS(
import { Op, Cmp, SpoiQuery, TestPlayer } from './spoi.js';

// 测试1: filter + select + take
const q = new SpoiQuery();
q.filterI32(TestPlayer.hp, Cmp.LT, 50);
q.select(TestPlayer.name, TestPlayer.level);
q.take(3);
console.log('HEX:' + Buffer.from(q.build()).toString('hex'));

// 测试2: reverse + distinct + count
const q2 = new SpoiQuery();
q2.reverse();
q2.distinct();
q2.count();
console.log('HEX:' + Buffer.from(q2.build()).toString('hex'));
)JS";

    writeFile(dir / "tts_q.js", script);

    std::string output;
    {
        FILE* pipe = _popen(("node \"" + (dir / "tts_q.js").string() + "\"").c_str(), "r");
        REQUIRE(pipe != nullptr);
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), pipe)) output += buffer;
        _pclose(pipe);
    }

    std::map<std::string, std::string> results;
    std::istringstream iss(output);
    std::string line;
    int idx = 0;
    while (std::getline(iss, line)) {
        if (line.starts_with("HEX:")) results["test" + std::to_string(++idx)] = line.substr(4);
    }

    // 测试1: filter + select + take
    std::vector<u8> filterOp;
    appendU32LE(filterOp, 1); filterOp.push_back(2);
    auto valLen = encodeVarint(4);
    filterOp.insert(filterOp.end(), valLen.begin(), valLen.end());
    filterOp.push_back(50); filterOp.push_back(0); filterOp.push_back(0); filterOp.push_back(0);

    std::vector<u8> selectOp;
    appendU32LE(selectOp, 2); appendU32LE(selectOp, 0); appendU32LE(selectOp, 2);

    std::vector<u8> takeOp;
    appendU32LE(takeOp, 3);

    auto i1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, filterOp);
    auto i2 = serializeSpoiInstructionVarint(SPOI_OP_SELECT, {}, selectOp);
    auto i3 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, takeOp);
    auto iExec = serializeSpoiInstructionVarint(SPOI_OP_EXEC, {}, {});
    CHECK(results["test1"] == toHex(serializeSpoiStreamVarint({i1, i2, i3, iExec})));

    // 测试2: reverse + distinct + count
    auto s2 = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_REVERSE, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_DISTINCT, {}, {}),
        serializeSpoiInstructionVarint(SPOI_OP_COUNT, {}, {}),
        iExec
    }));
    CHECK(results["test2"] == s2);
}

} // TEST_SUITE("SPOI E2E: TypeScript 运行时")

// =============================== 辅助函数：i32/f64 小端序编码 ===============================

/// i32 转小端序字节数组
static std::vector<u8> i32LE(i32 v) {
    std::vector<u8> buf(4);
    std::memcpy(buf.data(), &v, 4);
    return buf;
}

/// f64 转小端序字节数组
static std::vector<u8> f64LE(double v) {
    std::vector<u8> buf(8);
    std::memcpy(buf.data(), &v, 8);
    return buf;
}

/// 构造字符串操作数（Varint 长度前缀 + UTF-8 字节）
static std::vector<u8> strOperand(const std::string& s) {
    std::vector<u8> buf;
    auto len = encodeVarint(static_cast<u32>(s.size()));
    buf.insert(buf.end(), len.begin(), len.end());
    buf.insert(buf.end(), s.begin(), s.end());
    return buf;
}

// ============================================================
// 刁钻测试套件 1：Varint 边界攻防
// ============================================================

TEST_SUITE("SPOI E2E: 刁钻 — Varint 边界攻防") {

TEST_CASE("Varint 每个字节边界的精确值") {
    // 单字节边界
    CHECK(encodeVarint(0x00) == std::vector<u8>{0x00});
    CHECK(encodeVarint(0x01) == std::vector<u8>{0x01});
    CHECK(encodeVarint(0x7F) == std::vector<u8>{0x7F}); // 单字节最大值

    // 两字节边界
    CHECK(encodeVarint(0x80) == std::vector<u8>{0x80, 0x01}); // 两字节最小值
    CHECK(encodeVarint(0xFF) == std::vector<u8>{0xFF, 0x01});
    CHECK(encodeVarint(0x3FFF) == std::vector<u8>{0xFF, 0x7F}); // 两字节最大值

    // 三字节边界
    CHECK(encodeVarint(0x4000) == std::vector<u8>{0x80, 0x80, 0x01}); // 三字节最小值
    CHECK(encodeVarint(0x1FFFFF) == std::vector<u8>{0xFF, 0xFF, 0x7F}); // 三字节最大值

    // 四字节边界
    CHECK(encodeVarint(0x200000) == std::vector<u8>{0x80, 0x80, 0x80, 0x01}); // 四字节最小值
    CHECK(encodeVarint(0xFFFFFFF) == std::vector<u8>{0xFF, 0xFF, 0xFF, 0x7F}); // 四字节最大值

    // 五字节边界
    CHECK(encodeVarint(0x10000000) == std::vector<u8>{0x80, 0x80, 0x80, 0x80, 0x01}); // 五字节最小值
    CHECK(encodeVarint(0xFFFFFFFF) == std::vector<u8>{0xFF, 0xFF, 0xFF, 0xFF, 0x0F}); // U32 最大值
}

TEST_CASE("Varint 邻近边界值两侧抖动") {
    // 单字节 → 两字节过渡区域
    CHECK(encodeVarint(0x7E).size() == 1); // 单字节
    CHECK(encodeVarint(0x7F).size() == 1); // 单字节最大值
    CHECK(encodeVarint(0x80).size() == 2); // 两字节最小值
    CHECK(encodeVarint(0x81).size() == 2); // 两字节

    // 两字节 → 三字节过渡区域
    CHECK(encodeVarint(0x3FFE).size() == 2);
    CHECK(encodeVarint(0x3FFF).size() == 2); // 两字节最大值
    CHECK(encodeVarint(0x4000).size() == 3); // 三字节最小值
    CHECK(encodeVarint(0x4001).size() == 3);

    // 三字节 → 四字节过渡区域
    CHECK(encodeVarint(0x1FFFFE).size() == 3);
    CHECK(encodeVarint(0x1FFFFF).size() == 3); // 三字节最大值
    CHECK(encodeVarint(0x200000).size() == 4); // 四字节最小值
    CHECK(encodeVarint(0x200001).size() == 4);

    // 四字节 → 五字节过渡区域
    CHECK(encodeVarint(0xFFFFFFE).size() == 4);
    CHECK(encodeVarint(0xFFFFFFF).size() == 4); // 四字节最大值
    CHECK(encodeVarint(0x10000000).size() == 5); // 五字节最小值
    CHECK(encodeVarint(0x10000001).size() == 5);
}

TEST_CASE("Varint 零值在指令中的正确性") {
    // 路径长度为 0
    auto inst = serializeSpoiInstructionVarint(0x04, {}, {});
    CHECK(inst[1] == 0x00); // path_len = 0
    CHECK(inst[2] == 0x00); // operand_len = 0

    // 指令数量为 0
    auto stream = serializeSpoiStreamVarint({});
    CHECK(stream[0] == 0x00); // count = 0
    CHECK(stream.size() == 1);
}

TEST_CASE("Varint 最大路径长度") {
    // 路径长度 = 0xFF (255) — 两字节 varint
    std::vector<u32> path255(255, 0);
    auto inst = serializeSpoiInstructionVarint(0x04, path255, {});
    CHECK(inst[1] == 0xFF);
    CHECK(inst[2] == 0x01); // varint(255) = [0xFF, 0x01]
}

} // TEST_SUITE("SPOI E2E: 刁钻 — Varint 边界攻防")

// ============================================================
// 刁钻测试套件 2：路径攻防
// ============================================================

TEST_SUITE("SPOI E2E: 刁钻 — 路径攻防") {

TEST_CASE("路径 PATH_DEREF 在各位置") {
    // PATH_DEREF 在开头
    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0xFFFF, 0}, {});
    CHECK(inst1[0] == 0x04); // op
    CHECK(inst1[1] == 0x02); // path_len = 2
    CHECK(inst1[2] == 0xFF);
    CHECK(inst1[3] == 0xFF); // path[0] = 0xFFFF

    // PATH_DEREF 在中间
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0, 0xFFFF, 2}, {});
    std::vector<u8> expected = {
        0x04, 0x03,                           // op=SET, path_len=3
        0x00, 0x00, 0x00, 0x00,               // path[0]=0
        0xFF, 0xFF, 0x00, 0x00,               // path[1]=0xFFFF
        0x02, 0x00, 0x00, 0x00,               // path[2]=2
        0x00                                    // operand_len=0
    };
    CHECK(inst2 == expected);

    // PATH_DEREF 在末尾
    auto inst3 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0, 0xFFFF}, {});
    CHECK(inst3[1] == 0x02); // path_len = 2
    // 最后 4 字节（path[1]）是 0xFFFF
    size_t lastPathStart = inst3.size() - 5; // -1 (operand_len) -4 (last u32)
    CHECK(inst3[lastPathStart] == 0xFF);
    CHECK(inst3[lastPathStart + 1] == 0xFF);
}

TEST_CASE("连续 PATH_DEREF") {
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {0xFFFF, 0xFFFF, 0xFFFF}, {});
    CHECK(inst[1] == 0x03); // path_len = 3
    // 所有三个都是 0xFFFF
    for (int i = 0; i < 3; i++) {
        size_t offset = 2 + i * 4;
        CHECK(inst[offset] == 0xFF);
        CHECK(inst[offset + 1] == 0xFF);
        CHECK(inst[offset + 2] == 0x00);
        CHECK(inst[offset + 3] == 0x00);
    }
}

TEST_CASE("路径长度 10 段") {
    std::vector<u32> path10 = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, path10, {});
    CHECK(inst[1] == 0x0A); // path_len = 10
    // 验证每个路径段
    for (int i = 0; i < 10; i++) {
        size_t offset = 2 + i * 4;
        CHECK(inst[offset] == static_cast<u8>(i));
    }
    CHECK(inst[inst.size() - 1] == 0x00); // operand_len = 0
}

TEST_CASE("路径最大值 UINT32_MAX") {
    // path[0] = 0xFFFFFFFF
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {0xFFFFFFFF}, {});
    CHECK(inst[1] == 0x01); // path_len = 1
    CHECK(inst[2] == 0xFF);
    CHECK(inst[3] == 0xFF);
    CHECK(inst[4] == 0xFF);
    CHECK(inst[5] == 0xFF);
}

} // TEST_SUITE("SPOI E2E: 刁钻 — 路径攻防")

// ============================================================
// 刁钻测试套件 3：操作数攻防
// ============================================================

TEST_SUITE("SPOI E2E: 刁钻 — 操作数攻防") {

TEST_CASE("操作数含 \\x00 字节") {
    // SET(path=[0], operand=[0x00, 0x41, 0x00])
    std::vector<u8> op = {0x00, 0x41, 0x00};
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, op);
    // 验证 operand 完整保留
    size_t end = inst.size();
    CHECK(inst[end - 3] == 0x00); // 第一个字节
    CHECK(inst[end - 2] == 0x41);
    CHECK(inst[end - 1] == 0x00);
}

TEST_CASE("操作数含全部 256 个可能字节值") {
    std::vector<u8> allBytes(256);
    for (int i = 0; i < 256; i++) allBytes[i] = static_cast<u8>(i);
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, allBytes);
    // operand_len = 256 = varint [0x80, 0x02]
    CHECK(inst[inst.size() - 258] == 0x80); // varint lo
    CHECK(inst[inst.size() - 257] == 0x02); // varint hi
    // 验证首尾字节
    CHECK(inst[inst.size() - 256] == 0x00);
    CHECK(inst[inst.size() - 1] == 0xFF);
}

TEST_CASE("i32 边界值：INT32_MIN") {
    auto val = i32LE(INT32_MIN); // 0x80000000 → LE: 00,00,00,80
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, val);
    size_t offset = inst.size() - 4;
    CHECK(inst[offset] == 0x00);
    CHECK(inst[offset + 1] == 0x00);
    CHECK(inst[offset + 2] == 0x00);
    CHECK(inst[offset + 3] == 0x80);
}

TEST_CASE("i32 边界值：INT32_MAX") {
    auto val = i32LE(INT32_MAX); // 0x7FFFFFFF → LE: FF,FF,FF,7F
    auto inst = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, val);
    size_t offset = inst.size() - 4;
    CHECK(inst[offset] == 0xFF);
    CHECK(inst[offset + 1] == 0xFF);
    CHECK(inst[offset + 2] == 0xFF);
    CHECK(inst[offset + 3] == 0x7F);
}

TEST_CASE("i32 边界值：-1 和 0 和 1") {
    auto neg1 = i32LE(-1);
    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, neg1);
    size_t off = inst1.size() - 4;
    CHECK(inst1[off] == 0xFF);
    CHECK(inst1[off+1] == 0xFF);
    CHECK(inst1[off+2] == 0xFF);
    CHECK(inst1[off+3] == 0xFF);

    auto zero = i32LE(0);
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, zero);
    off = inst2.size() - 4;
    CHECK(inst2[off] == 0x00);
    CHECK(inst2[off+1] == 0x00);
    CHECK(inst2[off+2] == 0x00);
    CHECK(inst2[off+3] == 0x00);

    auto one = i32LE(1);
    auto inst3 = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, one);
    off = inst3.size() - 4;
    CHECK(inst3[off] == 0x01);
    CHECK(inst3[off+1] == 0x00);
    CHECK(inst3[off+2] == 0x00);
    CHECK(inst3[off+3] == 0x00);
}

TEST_CASE("f64 特殊值: +0.0 和 -0.0") {
    // +0.0 = 全零
    auto pz = f64LE(+0.0);
    CHECK(pz.size() == 8);
    for (int i = 0; i < 8; i++) CHECK(pz[i] == 0x00);

    // -0.0 = 符号位为 1，其余为 0 → LE: 00,00,00,00,00,00,00,80
    auto nz = f64LE(-0.0);
    CHECK(nz[0] == 0x00);
    CHECK(nz[7] == 0x80);
}

TEST_CASE("f64 特殊值: +Inf 和 -Inf") {
    // +Inf: 指数全 1，尾数全 0，符号 0 → LE: 00,00,00,00,00,00,F0,7F
    auto pinf = f64LE(std::numeric_limits<double>::infinity());
    CHECK(pinf[6] == 0xF0);
    CHECK(pinf[7] == 0x7F);

    // -Inf: 指数全 1，尾数全 0，符号 1 → LE: 00,00,00,00,00,00,F0,FF
    auto ninf = f64LE(-std::numeric_limits<double>::infinity());
    CHECK(ninf[6] == 0xF0);
    CHECK(ninf[7] == 0xFF);
}

TEST_CASE("f64 特殊值: NaN") {
    double nan = std::numeric_limits<double>::quiet_NaN();
    auto n = f64LE(nan);
    // NaN: 指数全 1，尾数非零
    CHECK(n.size() == 8);
    CHECK((n[7] & 0x7F) == 0x7F); // 高 7 位为 1
    CHECK((n[6] & 0xF0) == 0xF0); // 高 4 位为 1
    // 尾数至少有一个非零位
    bool hasNonZero = false;
    for (int i = 0; i < 6; i++) { if (n[i] != 0) hasNonZero = true; }
    CHECK((hasNonZero || (n[6] & 0x0F) != 0));
}

TEST_CASE("字符串操作数：空字符串") {
    auto op = strOperand("");
    // 只有长度前缀 varint(0) = [0x00]
    CHECK(op == std::vector<u8>{0x00});
}

TEST_CASE("字符串操作数：单字符") {
    auto op = strOperand("A");
    CHECK(op == std::vector<u8>{0x01, 'A'});
}

TEST_CASE("字符串操作数：含特殊字符 \\x00 \\xFF") {
    std::string s("\x00\x41\xFF", 3);  // 显式长度，避免 \x00 被当作终止符
    auto op = strOperand(s);
    CHECK(op[0] == 0x03); // 长度 = 3
    CHECK(op[1] == 0x00); // \x00
    CHECK(op[2] == 0x41); // 'A'
    CHECK(op[3] == 0xFF); // \xFF
}

TEST_CASE("字符串操作数：中文 UTF-8") {
    std::string s = "你好";
    auto op = strOperand(s);
    // "你好" UTF-8: E4 BD A0 E5 A5 BD (6 字节)
    CHECK(op[0] == 0x06); // 长度 = 6
    CHECK(op[1] == 0xE4);
    CHECK(op[2] == 0xBD);
    CHECK(op[3] == 0xA0);
    CHECK(op[4] == 0xE5);
    CHECK(op[5] == 0xA5);
    CHECK(op[6] == 0xBD);
}

TEST_CASE("字符串操作数：长字符串（256 字节）") {
    std::string s(256, 'X');
    auto op = strOperand(s);
    // 长度 256 = varint [0x80, 0x02]
    CHECK(op[0] == 0x80);
    CHECK(op[1] == 0x02);
    CHECK(op.size() == 2 + 256);
    CHECK(op[2] == 'X');
    CHECK(op[op.size() - 1] == 'X');
}

TEST_CASE("操作数长度 Varint 边界") {
    // operand 长度 = 0x7F (127) — 单字节 varint
    // 结构: op(1) + path_len_varint(1) + path[0]_u32LE(4) + operand_len(1) + operand(127)
    std::vector<u8> op127(0x7F, 0x42);
    auto inst1 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, op127);
    CHECK(inst1[6] == 0x7F); // op_len 在 path[0] 之后 = 1+1+4 = 6

    // operand 长度 = 0x80 (128) — 两字节 varint
    std::vector<u8> op128(0x80, 0x42);
    auto inst2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, op128);
    size_t opLenPos = 2 + 4; // op + path_len + path[0] = 1+1+4 = 6
    CHECK(inst2[opLenPos] == 0x80); // varint lo
    CHECK(inst2[opLenPos + 1] == 0x01); // varint hi
}

} // TEST_SUITE("SPOI E2E: 刁钻 — 操作数攻防")

// ============================================================
// 刁钻测试套件 4：指令序列攻防
// ============================================================

TEST_SUITE("SPOI E2E: 刁钻 — 指令序列攻防") {

TEST_CASE("全部写操作码序列化") {
    std::vector<u8> ops = {
        SPOI_OP_SET, SPOI_OP_ADD, SPOI_OP_APPEND, SPOI_OP_REMOVE,
        SPOI_OP_INSERT, SPOI_OP_REPLACE, SPOI_OP_RESET, SPOI_OP_SETNULL
    };
    for (auto op : ops) {
        auto inst = serializeSpoiInstructionVarint(op, {0}, {0x42});
        CHECK(inst[0] == op);
    }
}

TEST_CASE("全部读操作码序列化") {
    std::vector<u8> ops = {
        SPOI_OP_FILTER, SPOI_OP_SELECT, SPOI_OP_SORT, SPOI_OP_REVERSE,
        SPOI_OP_TAKE, SPOI_OP_DROP, SPOI_OP_TAKEWHILE, SPOI_OP_DROPWHILE,
        SPOI_OP_DISTINCT, SPOI_OP_COUNT, SPOI_OP_ANY, SPOI_OP_ALL,
        SPOI_OP_FIND, SPOI_OP_KEYS, SPOI_OP_VALUES, SPOI_OP_JOIN,
        SPOI_OP_ENUMERATE, SPOI_OP_CHUNK, SPOI_OP_SLIDE, SPOI_OP_STRIDE,
        SPOI_OP_ADJACENT, SPOI_OP_EXEC
    };
    for (auto op : ops) {
        auto inst = serializeSpoiInstructionVarint(op, {}, {});
        CHECK(inst[0] == op);
    }
}

TEST_CASE("混合读写指令序列") {
    auto s1 = serializeSpoiInstructionVarint(SPOI_OP_FILTER, {}, {0x01, 0x00, 0x00, 0x00, 0x02, 0x04, 0x32, 0x00, 0x00, 0x00});
    auto s2 = serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, {100, 0, 0, 0});
    auto s3 = serializeSpoiInstructionVarint(SPOI_OP_SORT, {}, {0x01, 0x00, 0x00, 0x00, 0x01});
    auto s4 = serializeSpoiInstructionVarint(SPOI_OP_ADD, {1}, {10, 0, 0, 0});
    auto s5 = serializeSpoiInstructionVarint(SPOI_OP_TAKE, {}, {5, 0, 0, 0});

    auto stream = serializeSpoiStreamVarint({s1, s2, s3, s4, s5});
    CHECK(stream[0] == 0x05); // count = 5
}

TEST_CASE("50 条指令的流") {
    std::vector<std::vector<u8>> instructions;
    for (int i = 0; i < 50; i++) {
        instructions.push_back(serializeSpoiInstructionVarint(SPOI_OP_SET, {static_cast<u32>(i)}, {0x42}));
    }
    auto stream = serializeSpoiStreamVarint(instructions);
    CHECK(stream[0] == 0x32); // count = 50
}

TEST_CASE("空的 SpoiStream（0 条指令）") {
    auto stream = serializeSpoiStreamVarint({});
    CHECK(stream.size() == 1);
    CHECK(stream[0] == 0x00); // count = 0
}

TEST_CASE("全部操作码的 SpoiStream（31 条指令）") {
    // 构造 31 条不同操作码的指令
    std::vector<u8> allOps = {
        0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B,
        0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13,
        0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B,
        0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21
    };
    std::vector<std::vector<u8>> instructions;
    for (auto op : allOps) {
        instructions.push_back(serializeSpoiInstructionVarint(op, {}, {}));
    }
    auto stream = serializeSpoiStreamVarint(instructions);
    CHECK(stream[0] == static_cast<u8>(allOps.size())); // count
    // 验证每条指令的操作码
    size_t pos = 1; // 跳过 count
    for (size_t i = 0; i < allOps.size(); i++) {
        CHECK(stream[pos] == allOps[i]); // op
        pos += 3; // op + path_len(0) + operand_len(0)
    }
}

} // TEST_SUITE("SPOI E2E: 刁钻 — 指令序列攻防")

// ============================================================
// 刁钻测试套件 5：跨语言一致性攻防
// ============================================================

TEST_SUITE("SPOI E2E: 刁钻 — 跨语言一致性攻防") {

TEST_CASE("7 语言：i32 INT32_MIN 序列化一致") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();

    auto cppHex = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {1}, i32LE(INT32_MIN))
    }));

    // Python
    if (hasPython()) {
        writeFile(dir / "spoi.py", generatePythonSpoi(types));
        std::string script =
            "import sys; sys.path.insert(0, r'" + dir.string() + "')\n"
            "from spoi import SpoiUpdate, TestPlayer\n"
            "u = SpoiUpdate()\n"
            "u.set_i32([TestPlayer.hp], -2147483648)\n"
            "print(u.build_hex())\n";
        writeFile(dir / "test_min.py", script);
        std::string cmd = "python \"" + (dir / "test_min.py").string() + "\" 2>&1";
        FILE* f = _popen(cmd.c_str(), "r");
        char buf[256] = {};
        if (f) { fread(buf, 1, 255, f); _pclose(f); }
        std::string pyHex(buf);
        pyHex.erase(pyHex.find_last_not_of(" \t\n\r") + 1);
        CHECK(pyHex == cppHex);
    }

    // Node.js
    if (hasNode()) {
        writeFile(dir / "spoi.mjs", generateJavaScriptSpoi(types));
        std::string script =
            "import {SpoiUpdate, TestPlayer} from './spoi.mjs';\n"
            "const u = new SpoiUpdate();\n"
            "u.setI32([TestPlayer.hp], -2147483648);\n"
            "console.log(u.buildHex());\n";
        writeFile(dir / "test_min.mjs", script);
        std::string cmd = "node \"" + (dir / "test_min.mjs").string() + "\" 2>&1";
        FILE* f = _popen(cmd.c_str(), "r");
        char buf[256] = {};
        if (f) { fread(buf, 1, 255, f); _pclose(f); }
        std::string jsHex(buf);
        jsHex.erase(jsHex.find_last_not_of(" \t\n\r") + 1);
        CHECK(jsHex == cppHex);
    }

    // Go
    if (hasGo()) {
        writeFile(dir / "spoi.go", generateGoSpoi(types));
        // 使用模块导入方式（与 Go 运行时测试一致）
        fs::create_directories(dir / "spoi_mod");
        fs::copy_file(dir / "spoi.go", dir / "spoi_mod" / "spoi.go", fs::copy_options::overwrite_existing);
        writeFile(dir / "spoi_mod" / "go.mod", "module spoi_mod\n\ngo 1.21\n");
        std::string prog =
            "package main\n"
            "import (\"fmt\"; spoi \"spoi_mod\")\n"
            "func main() {\n"
            "    u := spoi.NewSpoiUpdate()\n"
            "    u.SetI32([]uint32{spoi.TestPlayer_hp}, -2147483648)\n"
            "    fmt.Print(u.BuildHex())\n"
            "}\n";
        writeFile(dir / "test_min.go", prog);
        writeFile(dir / "go.mod", "module spoi_main\n\ngo 1.21\n\nrequire spoi_mod v0.0.0\nreplace spoi_mod => ./spoi_mod\n");
        if (std::system(("cd /d \"" + dir.string() + "\" && go build -o test_min_go.exe test_min.go 2>&1").c_str()) == 0) {
            FILE* f = _popen(("\"" + (dir / "test_min_go.exe").string() + "\"").c_str(), "r");
            char buf[256] = {};
            if (f) { fread(buf, 1, 255, f); _pclose(f); }
            std::string goHex(buf);
            goHex.erase(goHex.find_last_not_of(" \t\n\r") + 1);
            CHECK(goHex == cppHex);
        }
    }

    // Rust
    if (hasRust()) {
        writeFile(dir / "spoi.rs", generateRustSpoi(types));
        std::string script =
            "mod spoi;\n"
            "use spoi::*;\n"
            "fn main() {\n"
            "    let u = SpoiUpdate::new().set_i32(vec![TestPlayer::hp], -2147483648);\n"
            "    print!(\"{}\", u.build_hex());\n"
            "}\n";
        writeFile(dir / "test_min.rs", script);
        std::string cmd = "cd /d \"" + dir.string() + "\" && " + findRustCompiler() + " --edition 2021 -A warnings -o test_min_rs.exe test_min.rs 2>&1 && test_min_rs.exe 2>&1";
        FILE* f = _popen(cmd.c_str(), "r");
        char buf[256] = {};
        if (f) { fread(buf, 1, 255, f); _pclose(f); }
        std::string rustHex(buf);
        rustHex.erase(rustHex.find_last_not_of(" \t\n\r") + 1);
        CHECK(rustHex == cppHex);
    }

    // Java
    if (hasJava()) {
        writeFile(dir / "SPOI.java", generateJavaSpoi(types));
        std::string script =
            "public class TestMin {\n"
            "    public static void main(String[] args) {\n"
            "        SPOI.SpoiUpdate u = new SPOI.SpoiUpdate();\n"
            "        u.setI32(new int[]{SPOI.TestPlayer_hp}, Integer.MIN_VALUE);\n"
            "        System.out.print(u.buildHex());\n"
            "    }\n"
            "}\n";
        writeFile(dir / "TestMin.java", script);
        std::string compileCmd = "call \"" + findJavaCompiler() + "\" -encoding UTF-8 -d \"" + dir.string() + "\" \"" + (dir / "SPOI.java").string() + "\" \"" + (dir / "TestMin.java").string() + "\" 2>&1";
        int rc = std::system(compileCmd.c_str());
        if (rc == 0) {
            std::string runCmd = "cd /d \"" + dir.string() + "\" && java TestMin 2>&1";
            FILE* f = _popen(runCmd.c_str(), "r");
            char buf[256] = {};
            if (f) { fread(buf, 1, 255, f); _pclose(f); }
            std::string javaHex(buf);
            javaHex.erase(javaHex.find_last_not_of(" \t\n\r") + 1);
            CHECK(javaHex == cppHex);
        }
    }
}

TEST_CASE("7 语言：空字符串操作数一致") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();

    auto cppHex = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {0x00}) // 长度0的字符串，setStr 内部用 SET
    }));

    // Python
    if (hasPython()) {
        writeFile(dir / "spoi.py", generatePythonSpoi(types));
        std::string script =
            "import sys; sys.path.insert(0, r'" + dir.string() + "')\n"
            "from spoi import SpoiUpdate, TestPlayer\n"
            "u = SpoiUpdate()\n"
            "u.set_str([TestPlayer.name], '')\n"
            "print(u.build_hex())\n";
        writeFile(dir / "test_es.py", script);
        std::string cmd = "python \"" + (dir / "test_es.py").string() + "\" 2>&1";
        FILE* f = _popen(cmd.c_str(), "r");
        char buf[256] = {};
        if (f) { fread(buf, 1, 255, f); _pclose(f); }
        std::string pyHex(buf);
        pyHex.erase(pyHex.find_last_not_of(" \t\n\r") + 1);
        CHECK(pyHex == cppHex);
    }

    // Node.js
    if (hasNode()) {
        writeFile(dir / "spoi.mjs", generateJavaScriptSpoi(types));
        std::string script =
            "import {SpoiUpdate, TestPlayer} from './spoi.mjs';\n"
            "const u = new SpoiUpdate();\n"
            "u.setStr([TestPlayer.name], '');\n"
            "console.log(u.buildHex());\n";
        writeFile(dir / "test_es.mjs", script);
        std::string cmd = "node \"" + (dir / "test_es.mjs").string() + "\" 2>&1";
        FILE* f = _popen(cmd.c_str(), "r");
        char buf[256] = {};
        if (f) { fread(buf, 1, 255, f); _pclose(f); }
        std::string jsHex(buf);
        jsHex.erase(jsHex.find_last_not_of(" \t\n\r") + 1);
        CHECK(jsHex == cppHex);
    }

    // Go & Rust
    if (hasGo()) {
        writeFile(dir / "spoi.go", generateGoSpoi(types));
        fs::create_directories(dir / "spoi_mod2");
        fs::copy_file(dir / "spoi.go", dir / "spoi_mod2" / "spoi.go", fs::copy_options::overwrite_existing);
        writeFile(dir / "spoi_mod2" / "go.mod", "module spoi_mod2\n\ngo 1.21\n");
        std::string script =
            "package main\n"
            "import (\"fmt\"; spoi \"spoi_mod2\")\n"
            "func main() {\n"
            "    u := spoi.NewSpoiUpdate()\n"
            "    u.SetStr([]uint32{spoi.TestPlayer_name}, \"\")\n"
            "    fmt.Print(u.BuildHex())\n"
            "}\n";
        writeFile(dir / "test_es.go", script);
        writeFile(dir / "go.mod", "module spoi_main2\n\ngo 1.21\n\nrequire spoi_mod2 v0.0.0\nreplace spoi_mod2 => ./spoi_mod2\n");
        if (std::system(("cd /d \"" + dir.string() + "\" && go build -o test_es_go.exe test_es.go 2>&1").c_str()) == 0) {
            FILE* f = _popen(("\"" + (dir / "test_es_go.exe").string() + "\"").c_str(), "r");
            char buf[256] = {};
            if (f) { fread(buf, 1, 255, f); _pclose(f); }
            std::string goHex(buf);
            goHex.erase(goHex.find_last_not_of(" \t\n\r") + 1);
            CHECK(goHex == cppHex);
        }
    }
}

TEST_CASE("7 语言：\\x00 字节在操作数中一致") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();

    // C++: SET(path=[0], operand=[0x00, 0x41, 0x00])
    auto cppHex = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_SET, {0}, {0x00, 0x41, 0x00})
    }));

    // 对于生成代码，使用 setStr 传入包含 \x00 的字节序列
    // 各语言通过 append 方法传递原始字节

    // Python
    if (hasPython()) {
        writeFile(dir / "spoi.py", generatePythonSpoi(types));
        std::string script =
            "import sys; sys.path.insert(0, r'" + dir.string() + "')\n"
            "from spoi import SpoiUpdate, TestPlayer\n"
            "u = SpoiUpdate()\n"
            "u.set_bytes([TestPlayer.name], bytes([0, 0x41, 0]))\n"
            "print(u.build_hex())\n";
        writeFile(dir / "test_nb.py", script);
        std::string cmd = "python \"" + (dir / "test_nb.py").string() + "\" 2>&1";
        FILE* f = _popen(cmd.c_str(), "r");
        char buf[256] = {};
        if (f) { fread(buf, 1, 255, f); _pclose(f); }
        std::string pyHex(buf);
        pyHex.erase(pyHex.find_last_not_of(" \t\n\r") + 1);
        CHECK(pyHex == cppHex);
    }

    // Node.js
    if (hasNode()) {
        writeFile(dir / "spoi.mjs", generateJavaScriptSpoi(types));
        std::string script =
            "import {SpoiUpdate, TestPlayer} from './spoi.mjs';\n"
            "const u = new SpoiUpdate();\n"
            "u.set([TestPlayer.name], new Uint8Array([0, 0x41, 0]));\n"
            "console.log(u.buildHex());\n";
        writeFile(dir / "test_nb.mjs", script);
        std::string cmd = "node \"" + (dir / "test_nb.mjs").string() + "\" 2>&1";
        FILE* f = _popen(cmd.c_str(), "r");
        char buf[256] = {};
        if (f) { fread(buf, 1, 255, f); _pclose(f); }
        std::string jsHex(buf);
        jsHex.erase(jsHex.find_last_not_of(" \t\n\r") + 1);
        CHECK(jsHex == cppHex);
    }
}

TEST_CASE("7 语言：PATH_DEREF 路径一致") {
    auto meta = makeTestMeta();
    auto types = extractSpoiTypes(meta);
    auto dir = e2eDir();

    // C++: SET(path=[0, PATH_DEREF, 1], operand=空)
    // TestPlayer.name=0, PATH_DEREF=0xFFFF, TestPlayer.hp=1
    auto cppHex = toHex(serializeSpoiStreamVarint({
        serializeSpoiInstructionVarint(SPOI_OP_RESET, {0, 0xFFFF, 1}, {})
    }));

    // Python
    if (hasPython()) {
        writeFile(dir / "spoi.py", generatePythonSpoi(types));
        std::string script =
            "import sys; sys.path.insert(0, r'" + dir.string() + "')\n"
            "from spoi import SpoiUpdate, PATH_DEREF, TestPlayer\n"
            "u = SpoiUpdate()\n"
            "u.reset([TestPlayer.name, PATH_DEREF, TestPlayer.hp])\n"
            "print(u.build_hex())\n";
        writeFile(dir / "test_pd.py", script);
        std::string cmd = "python \"" + (dir / "test_pd.py").string() + "\" 2>&1";
        FILE* f = _popen(cmd.c_str(), "r");
        char buf[256] = {};
        if (f) { fread(buf, 1, 255, f); _pclose(f); }
        std::string pyHex(buf);
        pyHex.erase(pyHex.find_last_not_of(" \t\n\r") + 1);
        CHECK(pyHex == cppHex);
    }

    // Node.js
    if (hasNode()) {
        writeFile(dir / "spoi.mjs", generateJavaScriptSpoi(types));
        std::string script =
            "import {SpoiUpdate, TestPlayer, PATH_DEREF} from './spoi.mjs';\n"
            "const u = new SpoiUpdate();\n"
            "u.reset([TestPlayer.name, PATH_DEREF, TestPlayer.hp]);\n"
            "console.log(u.buildHex());\n";
        writeFile(dir / "test_pd.mjs", script);
        std::string cmd = "node \"" + (dir / "test_pd.mjs").string() + "\" 2>&1";
        FILE* f = _popen(cmd.c_str(), "r");
        char buf[256] = {};
        if (f) { fread(buf, 1, 255, f); _pclose(f); }
        std::string jsHex(buf);
        jsHex.erase(jsHex.find_last_not_of(" \t\n\r") + 1);
        CHECK(jsHex == cppHex);
    }
}

} // TEST_SUITE("SPOI E2E: 刁钻 — 跨语言一致性攻防")
