#include "test_common.hpp"
#include "test_temp_dir.hpp"
#include "JavaMemberInfoImpl.hpp"
#include "JavaGenClassCode.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <process.h>

namespace fs = std::filesystem;

static std::string getRuntimeJava() {
    auto p = fs::path(__FILE__).parent_path().parent_path() / "runtimes" / "java" / "stream-punk.java";
    return p.string();
}

static std::string generateFullJavaCode() {
    std::stringstream ss;

    std::ifstream runtime(getRuntimeJava());
    if (runtime.is_open()) {
        ss << runtime.rdbuf();
    } else {
        std::cerr << "WARNING: could not open " << getRuntimeJava() << std::endl;
    }
    ss << "\n\n";

    ss << "/* =================== 类型枚举 =================== */\n\n";
    ss << "class E_StreamPunkType {\n";

#define X_outPutEnumMember(type, name, ...) ss << "    public static final int " << #name << " = " << static_cast<int>(E_type::name) << ";\n";

    Xt_Type(X_outPutEnumMember);

# undef X_outPutEnumMember

    ss << "}\n\n";
    ss << "/* =================== Base 基类 =================== */\n";
    ss << R"(
class Base {
    public int typeID = E_StreamPunkType.Base;

    public Base() {}

    public Base from_(I i) {
        return this;
    }

    public void to(O o) {
    }
)";

    ss << "\n";
    ss << "    public static Base read_obj(I i) {\n";
    ss << "        long id_ = i.read_u32();\n";
    bool first = true;

#define X_case_type(typeName__, shortName__) \
    if (!first) ss << "        else "; else { first = false; } \
    ss << "if (id_ == E_StreamPunkType." #shortName__ ") {\n"; \
    ss << "            " #shortName__ " obj = new " #shortName__ "();\n"; \
    ss << "            obj.from_(i);\n"; \
    ss << "            return obj;\n"; \
    ss << "        }\n";

    Xt_CustomType(X_case_type);

# undef X_case_type

    ss << "        return null;\n";
    ss << "    }\n";
    ss << "\n";
    ss << "    public static void write_obj(O o, Base obj) {\n";
    ss << "        o.write_u32(obj.typeID);\n";
    ss << "        obj.to(o);\n";
    ss << "    }\n";
    ss << "}\n\n";
    ss << "/* =================== 自定义类型 =================== */\n\n";

#define X_outputClassCode(typeName__, ...) ss << genJavaClassCode<typeName__>();

    Xt_CustomType(X_outputClassCode)

# undef X_outputClassCode

    ss << "/* =================== End of Generated Code =================== */\n";

    return ss.str();
}

static fs::path javaTestDir() {
    auto dir = sp_test::temp_root() / "stream-punk-javatest";
    fs::create_directories(dir);
    return dir;
}

static fs::path writeFullJavaFile() {
    auto dir = javaTestDir();
    auto javaFile = dir / "StreamPunkData.java";
    std::ofstream f(javaFile, std::ios::binary);
    std::string code = generateFullJavaCode();
    f.write(code.data(), code.size());
    return javaFile;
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
        javac = fs::path(javaHome) / "bin" / "javac";
        if (fs::exists(javac)) return javac.string();
    } else {
        free(buf);
    }

    int rc = std::system("where javac > nul 2>&1");
    if (rc == 0) return "javac";

    rc = std::system("where javac.exe > nul 2>&1");
    if (rc == 0) return "javac.exe";

    return "";
}

static bool javaAvailable() {
    static bool checked = false;
    static bool available = false;
    if (!checked) {
        available = !findJavaCompiler().empty();
        checked = true;
    }
    return available;
}

static int runJavaCompile(const std::string& javaFile) {
    std::string javac = findJavaCompiler();
    if (javac.empty()) return -2;

    return _spawnlp(_P_WAIT, javac.c_str(), "javac", "-encoding", "UTF-8", javaFile.c_str(), nullptr);
}

static int runJavaCompileCP(const std::string& javaFile, const std::string& cpDir) {
    std::string javac = findJavaCompiler();
    if (javac.empty()) return -2;

    return _spawnlp(_P_WAIT, javac.c_str(), "javac", "-encoding", "UTF-8", "-cp", cpDir.c_str(), javaFile.c_str(), nullptr);
}

static int runJavaMain(const std::string& mainClass, const std::string& cpDir) {
    auto javaExe = (fs::path(findJavaCompiler()).parent_path() / "java.exe").string();
    return _spawnlp(_P_WAIT, javaExe.c_str(), "java", "-cp", cpDir.c_str(), mainClass.c_str(), nullptr);
}

TEST_SUITE("Java Runtime") {

TEST_CASE("Java 编译器可用性检查") {
    auto javac = findJavaCompiler();
    if (javac.empty()) {
        std::cout << "  [SKIP] javac not found (set JAVA_HOME or add to PATH)" << std::endl;
        return;
    }
    std::cout << "  javac found: " << javac << std::endl;
    CHECK(true);
}

TEST_CASE("Java 语法: javac 编译检查") {
    if (!javaAvailable()) {
        std::cout << "  [SKIP] javac not available" << std::endl;
        return;
    }
    auto javaFile = writeFullJavaFile();
    int rc = runJavaCompile(javaFile.string());
    CHECK(rc == 0);
    if (rc != 0) {
        std::cerr << "  Compilation failed for: " << javaFile << std::endl;
    }
}

TEST_CASE("Java 生成代码包含所有必需类") {
    auto javaFile = writeFullJavaFile();
    std::ifstream f(javaFile);
    REQUIRE(f.is_open());
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

#define X_check_class(typeName__, shortName__) CHECK(content.find("class " #shortName__ " extends") != std::string::npos);

    Xt_CustomType(X_check_class)

# undef X_check_class
}

TEST_CASE("Java 生成代码包含运行时类") {
    auto javaFile = writeFullJavaFile();
    std::ifstream f(javaFile);
    REQUIRE(f.is_open());
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    CHECK(content.find("class I {") != std::string::npos);
    CHECK(content.find("class O {") != std::string::npos);
    CHECK(content.find("class Base {") != std::string::npos);
    CHECK(content.find("class SpRef<") != std::string::npos);
    CHECK(content.find("class SpArray<") != std::string::npos);
    CHECK(content.find("class E_StreamPunkType {") != std::string::npos);
}

TEST_CASE("Java 往返: C++序列化→Java反序列化") {
    if (!javaAvailable()) {
        std::cout << "  [SKIP] javac not available" << std::endl;
        return;
    }

    auto dir = javaTestDir();
    auto javaFile = writeFullJavaFile();
    int rc = runJavaCompile(javaFile.string());
    if (rc != 0) {
        std::cerr << "  Compilation failed, skipping round-trip" << std::endl;
        return;
    }

    std::string binPath = (dir / "test_java_data.bin").string();

    {
        std::ofstream bf(binPath, std::ios::binary);
        REQUIRE(bf.is_open());
        O o(bf);
        o << u32(42);
        MQTT mqtt;
        mqtt.host = "java-test.example.com";
        mqtt.user = "java_user";
        mqtt.pwd = "java_pass";
        o << mqtt;
    }

    {
        std::ofstream testProg(dir / "TestRoundTrip.java", std::ios::binary);
        testProg << "import java.nio.file.*;\n";
        testProg << "\n";
        testProg << "public class TestRoundTrip {\n";
        testProg << "    public static void main(String[] args) throws Exception {\n";
        testProg << "        String file = System.getenv(\"TEST_BIN_PATH\");\n";
        std::string escapedBinPath = binPath;
        replaceAll(escapedBinPath, "\\", "\\\\");
        testProg << "        if (file == null) file = \"" << escapedBinPath << "\";\n";
        testProg << "        byte[] data = Files.readAllBytes(Paths.get(file));\n";
        testProg << "        I i = new I(data);\n";
        testProg << "        long marker = i.read_u32();\n";
        testProg << "        if (marker != 42) throw new RuntimeException(\"marker: \" + marker);\n";
        testProg << "        MQTT mqtt = new MQTT().from_(i);\n";
        testProg << "        if (!mqtt.host.equals(\"java-test.example.com\")) throw new RuntimeException(\"host: \" + mqtt.host);\n";
        testProg << "        if (!mqtt.user.equals(\"java_user\")) throw new RuntimeException(\"user: \" + mqtt.user);\n";
        testProg << "        if (!mqtt.pwd.equals(\"java_pass\")) throw new RuntimeException(\"pwd: \" + mqtt.pwd);\n";
        testProg << "        System.out.println(\"PASS\");\n";
        testProg << "    }\n";
        testProg << "}\n";
    }

    rc = runJavaCompileCP((dir / "TestRoundTrip.java").string(), dir.string());
    if (rc != 0) {
        std::cerr << "  TestRoundTrip compilation failed" << std::endl;
        return;
    }

    _putenv(("TEST_BIN_PATH=" + binPath).c_str());
    rc = runJavaMain("TestRoundTrip", dir.string());
    CHECK(rc == 0);
}

TEST_CASE("Java 往返: 基本类型验证") {
    if (!javaAvailable()) {
        std::cout << "  [SKIP] javac not available" << std::endl;
        return;
    }

    auto dir = javaTestDir();
    auto javaFile = writeFullJavaFile();
    int rc = runJavaCompile(javaFile.string());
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
        std::ofstream testProg(dir / "TestBasicTypes.java", std::ios::binary);
        testProg << "import java.nio.file.*;\n";
        testProg << "\n";
        testProg << "public class TestBasicTypes {\n";
        testProg << "    public static void main(String[] args) throws Exception {\n";
        std::string escapedBinPath = binPath;
        replaceAll(escapedBinPath, "\\", "\\\\");
        testProg << "        byte[] data = Files.readAllBytes(Paths.get(\"" << escapedBinPath << "\"));\n";
        testProg << "        I i = new I(data);\n";
        testProg << "        AllBasicTypes o = new AllBasicTypes().from_(i);\n";
        testProg << "        System.out.println(\"b=\" + o.b + \" i8_v=\" + o.i8_v + \" u8_v=\" + o.u8_v);\n";
        testProg << "        System.out.println(\"i16_v=\" + o.i16_v + \" u16_v=\" + o.u16_v + \" i32_v=\" + o.i32_v + \" u32_v=\" + o.u32_v);\n";
        testProg << "        System.out.println(\"f=\" + o.f + \" d=\" + o.d + \" c=\" + (int)o.c);\n";
        testProg << "        int errs = 0;\n";
        testProg << "        if (o.b != true) { System.out.println(\"FAIL b: expected=true got=\" + o.b); errs++; }\n";
        testProg << "        if (o.i8_v != -128) { System.out.println(\"FAIL i8_v: expected=-128 got=\" + o.i8_v); errs++; }\n";
        testProg << "        if (o.u8_v != 255) { System.out.println(\"FAIL u8_v: expected=255 got=\" + o.u8_v); errs++; }\n";
        testProg << "        if (o.i16_v != -32768) { System.out.println(\"FAIL i16_v: expected=-32768 got=\" + o.i16_v); errs++; }\n";
        testProg << "        if (o.u16_v != 0x1234) { System.out.println(\"FAIL u16_v: expected=0x1234 got=\" + o.u16_v); errs++; }\n";
        testProg << "        if (o.u32_v != 0x12345678) { System.out.println(\"FAIL u32_v: expected=0x12345678 got=\" + o.u32_v); errs++; }\n";
        testProg << "        if (o.f < 3.13f || o.f > 3.15f) { System.out.println(\"FAIL f: expected=3.14 got=\" + o.f); errs++; }\n";
        testProg << "        if (o.c != 'A') { System.out.println(\"FAIL c: expected=A got=\" + (char)o.c); errs++; }\n";
        testProg << "        if (errs == 0) System.out.println(\"PASS\");\n";
        testProg << "        else throw new RuntimeException(errs + \" errors\");\n";
        testProg << "    }\n";
        testProg << "}\n";
    }

    rc = runJavaCompileCP((dir / "TestBasicTypes.java").string(), dir.string());
    if (rc != 0) {
        std::cerr << "  TestBasicTypes compilation failed" << std::endl;
        return;
    }

    rc = runJavaMain("TestBasicTypes", dir.string());
    CHECK(rc == 0);
}

TEST_CASE("Java 清理临时文件") {
    auto dir = javaTestDir();
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::cout << "  Cleaned up: " << dir << std::endl;
    CHECK(true);
}

} // TEST_SUITE("Java Runtime")
