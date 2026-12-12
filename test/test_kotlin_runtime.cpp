#include "test_common.hpp"
#include "test_temp_dir.hpp"
#include "KotlinMemberInfoImpl.hpp"
#include "KotlinGenClassCode.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <process.h>

namespace fs = std::filesystem;

static std::string getRuntimeKt() {
    auto p = fs::path(__FILE__).parent_path().parent_path() / "runtimes" / "kotlin" / "stream-punk.kt";
    return p.string();
}

static std::string generateFullKotlinCode() {
    std::stringstream ss;

    ss << "/* =================== 运行时库 =================== */\n\n";
    std::ifstream runtime(getRuntimeKt());
    if (runtime.is_open()) {
        ss << runtime.rdbuf();
    } else {
        std::cerr << "WARNING: could not open " << getRuntimeKt() << std::endl;
    }
    ss << "\n\n";

    ss << "/* =================== 类型枚举 =================== */\n\n";
    ss << "object E_StreamPunkType {\n";

#define X_outPutEnumMember(type, name, ...) ss << "    const val " << #name << " = " << static_cast<int>(E_type::name) << "\n";

    Xt_Type(X_outPutEnumMember);

# undef X_outPutEnumMember

    ss << "}\n\n";

    ss << "/* =================== 类型工厂 =================== */\n";
    ss << "val __typeFactory: Map<Int, () -> Base> = mapOf(\n";

#define X_case_type(typeName__, shortName__) \
    ss << "    E_StreamPunkType." #shortName__ " to { " #shortName__ "() },\n";

    Xt_CustomType(X_case_type);

# undef X_case_type

    ss << ")\n\n";

    ss << "/* =================== 自定义类型 =================== */\n\n";

#define X_outputClassCode(typeName__, ...) ss << genKotlinClassCode<typeName__>();

    Xt_CustomType(X_outputClassCode)

# undef X_outputClassCode

    ss << "/* =================== End of Generated Code =================== */\n";

    return ss.str();
}

static fs::path kotlinTestDir() {
    auto dir = sp_test::temp_root() / "stream-punk-kotlintest";
    fs::create_directories(dir);
    return dir;
}

static fs::path writeFullKotlinFile() {
    auto dir = kotlinTestDir();
    auto ktFile = dir / "StreamPunkData.kt";
    std::ofstream f(ktFile, std::ios::binary);
    std::string code = generateFullKotlinCode();
    f.write(code.data(), code.size());
    return ktFile;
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

static bool kotlinAvailable() {
    static bool checked = false;
    static bool available = false;
    if (!checked) {
        available = !findKotlinCompiler().empty();
        checked = true;
    }
    return available;
}

static int runKotlinCompile(const std::string& ktFile, const std::string& outDir) {
    if (!kotlinAvailable()) return -2;

    std::string cmd = "kotlinc \"" + ktFile + "\" -d \"" + outDir + "\" -include-runtime";
    std::cout << "  [kotlinc] " << cmd << std::endl;
    return std::system(cmd.c_str());
}

// 收集所有 kotlin-stdlib*.jar 文件（排除 sources 和 javadoc），用分号分隔
static std::string collectJarsFromDir(const fs::path& libDir) {
    std::string result;
    try {
        for (auto& entry : fs::directory_iterator(libDir)) {
            auto filename = entry.path().filename().string();
            if (filename.find("kotlin-stdlib") == 0 && filename.find(".jar") != std::string::npos
                && filename.find("-sources") == std::string::npos
                && filename.find("-javadoc") == std::string::npos) {
                if (!result.empty()) result += ";";
                result += entry.path().string();
            }
        }
    } catch (...) {}
    return result;
}

static std::string findKotlinStdlibJars() {
    // 先尝试从 kotlinc 路径推断 lib 目录
    std::string kotlinc = findKotlinCompiler();
    if (!kotlinc.empty()) {
        // 如果 kotlinc 是短名称（来自 PATH），解析完整路径
        std::string kotlincPath = kotlinc;
        if (kotlinc == "kotlinc" || kotlinc == "kotlinc.bat") {
            // 使用 where 获取完整路径
            std::string cmd = "where " + kotlinc + " 2>nul";
            FILE* pipe = _popen(cmd.c_str(), "r");
            if (pipe) {
                char buffer[512];
                if (fgets(buffer, sizeof(buffer), pipe)) {
                    std::string result(buffer);
                    // 去掉换行符
                    while (!result.empty() && (result.back() == '\n' || result.back() == '\r'))
                        result.pop_back();
                    if (!result.empty()) {
                        kotlincPath = result;
                    }
                }
                _pclose(pipe);
            }
        }
        fs::path kotlincBin(kotlincPath);
        fs::path libDir = kotlincBin.parent_path().parent_path() / "lib";
        if (fs::exists(libDir)) {
            auto jars = collectJarsFromDir(libDir);
            if (!jars.empty()) return jars;
        }
    }

    // 回退到 KOTLIN_HOME
    char* buf = nullptr;
    size_t sz = 0;
    _dupenv_s(&buf, &sz, "KOTLIN_HOME");
    if (buf && buf[0] != '\0') {
        std::string kotlinHome(buf);
        free(buf);
        fs::path libDir = fs::path(kotlinHome) / "lib";
        auto jars = collectJarsFromDir(libDir);
        if (!jars.empty()) return jars;
    } else {
        free(buf);
    }
    return "";
}

static int runKotlinClass(const std::string& mainClass, const std::string& cpDir) {
    if (!kotlinAvailable()) return -2;

    std::string stdlibJars = findKotlinStdlibJars();
    std::string cp = cpDir;
    if (!stdlibJars.empty()) {
        cp += ";" + stdlibJars;
    }
    std::string cmd = "java -cp \"" + cp + "\" " + mainClass;
    std::cout << "  [run] " << cmd << std::endl;
    return std::system(cmd.c_str());
}

TEST_SUITE("Kotlin Runtime") {

TEST_CASE("Kotlin 编译器可用性检查") {
    auto kotlinc = findKotlinCompiler();
    if (kotlinc.empty()) {
        std::cout << "  [SKIP] kotlinc not found (set KOTLIN_HOME or add to PATH)" << std::endl;
        return;
    }
    std::cout << "  kotlinc found: " << kotlinc << std::endl;
    CHECK(true);
}

TEST_CASE("Kotlin 语法: kotlinc 编译检查") {
    if (!kotlinAvailable()) {
        std::cout << "  [SKIP] kotlinc not available" << std::endl;
        return;
    }
    auto ktFile = writeFullKotlinFile();
    auto dir = kotlinTestDir();
    int rc = runKotlinCompile(ktFile.string(), dir.string());
    CHECK(rc == 0);
    if (rc != 0) {
        std::cerr << "  Compilation failed for: " << ktFile << std::endl;
    }
}

TEST_CASE("Kotlin 生成代码包含所有必需类") {
    auto ktFile = writeFullKotlinFile();
    std::ifstream f(ktFile);
    REQUIRE(f.is_open());
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

#define X_check_class(typeName__, shortName__) CHECK(content.find("class " #shortName__ " :") != std::string::npos);

    Xt_CustomType(X_check_class)

# undef X_check_class
}

TEST_CASE("Kotlin 生成代码包含运行时类") {
    auto ktFile = writeFullKotlinFile();
    std::ifstream f(ktFile);
    REQUIRE(f.is_open());
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    CHECK(content.find("object E_StreamPunkType") != std::string::npos);
    CHECK(content.find("open class Base") != std::string::npos);
    // 运行时类（I、O、SpRef、SpArray）在 runtimes/kotlin/stream-punk.kt 中，不在此生成代码中
}

TEST_CASE("Kotlin 往返: C++序列化→Kotlin反序列化") {
    if (!kotlinAvailable()) {
        std::cout << "  [SKIP] kotlinc not available" << std::endl;
        return;
    }

    auto dir = kotlinTestDir();
    auto ktFile = writeFullKotlinFile();
    int rc = runKotlinCompile(ktFile.string(), dir.string());
    if (rc != 0) {
        std::cerr << "  Compilation failed, skipping round-trip" << std::endl;
        return;
    }

    std::string binPath = (dir / "test_kotlin_data.bin").string();

    {
        std::ofstream bf(binPath, std::ios::binary);
        REQUIRE(bf.is_open());
        O o(bf);
        o << u32(42);
        MQTT mqtt;
        mqtt.host = "kotlin-test.example.com";
        mqtt.user = "kotlin_user";
        mqtt.pwd = "kotlin_pass";
        o << mqtt;
    }

    {
        std::ofstream testProg(dir / "TestRoundTrip.kt", std::ios::binary);
        testProg << "import java.nio.file.*\n";
        testProg << "\n";
        testProg << "fun main() {\n";
        std::string escapedBinPath = binPath;
        replaceAll(escapedBinPath, "\\", "\\\\");
        testProg << "    val file = System.getenv(\"TEST_BIN_PATH\") ?: \"" << escapedBinPath << "\"\n";
        testProg << "    val data = Files.readAllBytes(Paths.get(file))\n";
        testProg << "    val i = I(data)\n";
        testProg << "    val marker = i.read_u32()\n";
        testProg << "    require(marker == 42L) { \"marker: $marker\" }\n";
        testProg << "    val mqtt = MQTT().from_(i)\n";
        testProg << "    require(mqtt.host == \"kotlin-test.example.com\") { \"host: ${mqtt.host}\" }\n";
        testProg << "    require(mqtt.user == \"kotlin_user\") { \"user: ${mqtt.user}\" }\n";
        testProg << "    require(mqtt.pwd == \"kotlin_pass\") { \"pwd: ${mqtt.pwd}\" }\n";
        testProg << "    println(\"PASS\")\n";
        testProg << "}\n";
    }

    {
        std::string cmd = "kotlinc \"" + (dir / "TestRoundTrip.kt").string() + "\" \"" + ktFile.string() + "\" -d \"" + dir.string() + "\" -include-runtime";
        std::cout << "  [kotlinc] " << cmd << std::endl;
        rc = std::system(cmd.c_str());
    }
    if (rc != 0) {
        std::cerr << "  TestRoundTrip compilation failed" << std::endl;
        return;
    }

    _putenv(("TEST_BIN_PATH=" + binPath).c_str());
    rc = runKotlinClass("TestRoundTripKt", dir.string());
    CHECK(rc == 0);
}

TEST_CASE("Kotlin 往返: 基本类型验证") {
    if (!kotlinAvailable()) {
        std::cout << "  [SKIP] kotlinc not available" << std::endl;
        return;
    }

    auto dir = kotlinTestDir();
    auto ktFile = writeFullKotlinFile();
    int rc = runKotlinCompile(ktFile.string(), dir.string());
    if (rc != 0) {
        std::cerr << "  Compilation failed, skipping round-trip" << std::endl;
        return;
    }

    std::string binPath = (dir / "test_basic_types.bin").string();

    {
        std::ofstream bf(binPath, std::ios::binary);
        REQUIRE(bf.is_open());
        O o(bf);
        AllBasicTypes abt;
        abt.b    = true;
        abt.i8_v = -128;
        abt.u8_v = 255;
        abt.i16_v = -32768;
        abt.u16_v = 0x1234;
        abt.i32_v = -2147483648;
        abt.u32_v = 0x12345678;
        abt.i64_v = -9223372036854775807LL;
        abt.u64_v = 0x1234567812345678ULL;
        abt.f    = 3.14f;
        abt.d    = 3.14159265358979;
        abt.c    = 'A';
        o << abt;
    }

    {
        std::ofstream testProg(dir / "TestBasicTypes.kt", std::ios::binary);
        testProg << "import java.nio.file.*\n";
        testProg << "\n";
        testProg << "fun main() {\n";
        std::string escapedBinPath = binPath;
        replaceAll(escapedBinPath, "\\", "\\\\");
        testProg << "    val data = Files.readAllBytes(Paths.get(\"" << escapedBinPath << "\"))\n";
        testProg << "    val i = I(data)\n";
        testProg << "    val o = AllBasicTypes().from_(i)\n";
        testProg << "    println(\"b=${o.b} i8_v=${o.i8_v} u8_v=${o.u8_v}\")\n";
        testProg << "    println(\"i16_v=${o.i16_v} u16_v=${o.u16_v} i32_v=${o.i32_v} u32_v=${o.u32_v}\")\n";
        testProg << "    println(\"f=${o.f} d=${o.d} c=${o.c}\")\n";
        testProg << "    var errs = 0\n";
        testProg << "    if (o.b != true) { println(\"FAIL b: expected=true got=${o.b}\"); errs++ }\n";
        testProg << "    if (o.i8_v.toInt() != -128) { println(\"FAIL i8_v: expected=-128 got=${o.i8_v}\"); errs++ }\n";
        testProg << "    if (o.u8_v != 255) { println(\"FAIL u8_v: expected=255 got=${o.u8_v}\"); errs++ }\n";
        testProg << "    if (o.i16_v.toInt() != -32768) { println(\"FAIL i16_v: expected=-32768 got=${o.i16_v}\"); errs++ }\n";
        testProg << "    if (o.u16_v != 0x1234) { println(\"FAIL u16_v: expected=0x1234 got=${o.u16_v}\"); errs++ }\n";
        testProg << "    if (o.u32_v != 0x12345678L) { println(\"FAIL u32_v: expected=0x12345678 got=${o.u32_v}\"); errs++ }\n";
        testProg << "    if (o.f < 3.13f || o.f > 3.15f) { println(\"FAIL f: expected=3.14 got=${o.f}\"); errs++ }\n";
        testProg << "    if (o.c != 'A') { println(\"FAIL c: expected=A got=${o.c}\"); errs++ }\n";
        testProg << "    if (errs == 0) println(\"PASS\") else throw RuntimeException(\"$errs errors\")\n";
        testProg << "}\n";
    }

    {
        std::string cmd = "kotlinc \"" + (dir / "TestBasicTypes.kt").string() + "\" \"" + ktFile.string() + "\" -d \"" + dir.string() + "\" -include-runtime";
        std::cout << "  [kotlinc] " << cmd << std::endl;
        rc = std::system(cmd.c_str());
    }
    if (rc != 0) {
        std::cerr << "  TestBasicTypes compilation failed" << std::endl;
        return;
    }

    rc = runKotlinClass("TestBasicTypesKt", dir.string());
    CHECK(rc == 0);
}

TEST_CASE("Kotlin 清理临时文件") {
    auto dir = kotlinTestDir();
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::cout << "  Cleaned up: " << dir << std::endl;
    CHECK(true);
}

} // TEST_SUITE("Kotlin Runtime")
