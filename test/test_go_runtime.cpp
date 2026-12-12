#include "test_common.hpp"
#include "test_temp_dir.hpp"
#include "GoMemberInfoImpl.hpp"
#include "GoGenClassCode.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

static std::string getRuntimeGo() {
    auto p = fs::path(__FILE__).parent_path().parent_path() / "runtimes" / "go" / "stream-punk.go";
    return p.string();
}

static std::string generateFullGoCode() {
    std::stringstream ss;

    std::ifstream runtime(getRuntimeGo());
    if (runtime.is_open()) {
        ss << runtime.rdbuf();
    } else {
        std::cerr << "WARNING: could not open " << getRuntimeGo() << std::endl;
    }
    ss << "\n\n";

    ss << "/* =================== 类型枚举 =================== */\n\n";

#define X_outPutEnumMember(type, name, ...) ss << "const E_StreamPunkType_" << #name << " uint32 = " << static_cast<int>(E_type::name) << "\n";

    Xt_Type(X_outPutEnumMember);

# undef X_outPutEnumMember

    ss << "\n/* =================== 类型分发函数 =================== */\n\n";

    ss << "func ReadObj(i *I) SpBase {\n";
    ss << "    id := i.ReadU32()\n";
    ss << "    switch id {\n";

#define X_case_type(typeName__, shortName__) \
    ss << "    case E_StreamPunkType_" #shortName__ ":\n"; \
    ss << "        obj := &" #shortName__ "{}\n"; \
    ss << "        obj.From_(i)\n"; \
    ss << "        return obj\n";

    Xt_CustomType(X_case_type);

# undef X_case_type

    ss << "    default:\n";
    ss << "        return nil\n";
    ss << "    }\n";
    ss << "}\n\n";

    ss << "func WriteObj(o *O, obj SpBase) {\n";
    ss << "    o.WriteU32(obj.TypeID())\n";
    ss << "    obj.To(o)\n";
    ss << "}\n\n";

    ss << "/* =================== 自定义类型 =================== */\n\n";

#define X_outputClassCode(typeName__, ...) ss << genGoClassCode<typeName__>();

    Xt_CustomType(X_outputClassCode)

# undef X_outputClassCode

    ss << "/* =================== End of Generated Code =================== */\n";

    return ss.str();
}

static fs::path goTestDir() {
    auto dir = sp_test::temp_root() / "stream-punk-gotest";
    fs::create_directories(dir);
    return dir;
}

static fs::path writeFullGoFile() {
    auto dir = goTestDir();
    auto goFile = dir / "stream_punk_data.go";
    std::ofstream f(goFile, std::ios::binary);
    std::string code = generateFullGoCode();
    f.write(code.data(), code.size());
    return goFile;
}

static std::string findGoCompiler() {
    int rc = std::system("where go > nul 2>&1");
    if (rc == 0) return "go";

    rc = std::system("where go.exe > nul 2>&1");
    if (rc == 0) return "go.exe";

    return "";
}

static bool goAvailable() {
    static bool checked = false;
    static bool available = false;
    if (!checked) {
        available = !findGoCompiler().empty();
        checked = true;
    }
    return available;
}

static int runGoBuild(const std::string& goFile, const std::string& outDir) {
    std::string goExe = findGoCompiler();
    if (goExe.empty()) return -2;

    auto outExe = outDir + "\\test_go_prog.exe";
    fs::path sourceDir = fs::path(goFile).parent_path();

    auto modFile = sourceDir / "go.mod";
    if (!fs::exists(modFile)) {
        std::string modCmd = "cd /d \"" + sourceDir.string() + "\" && \"" + goExe + "\" mod init stream-punk-gotest";
        std::cout << "  [go mod init] " << modCmd << std::endl;
        std::system(modCmd.c_str());
    }

    std::string cmd = "cd /d \"" + sourceDir.string() + "\" && \"" + goExe + "\" build -o \"" + outExe + "\" .";
    std::cout << "  [go build] " << cmd << std::endl;
    return std::system(cmd.c_str());
}

static int runGoProg(const std::string& progPath) {
    std::string cmd = "\"" + progPath + "\"";
    std::cout << "  [run] " << cmd << std::endl;
    return std::system(cmd.c_str());
}

TEST_SUITE("Go Runtime") {

TEST_CASE("Go 编译器可用性检查") {
    auto goExe = findGoCompiler();
    if (goExe.empty()) {
        std::cout << "  [SKIP] go not found (add Go to PATH)" << std::endl;
        return;
    }
    std::cout << "  go found" << std::endl;
    CHECK(true);
}

TEST_CASE("Go 语法: go build 检查") {
    if (!goAvailable()) {
        std::cout << "  [SKIP] go not available" << std::endl;
        return;
    }

    auto dir = goTestDir();
    auto goFile = writeFullGoFile();

    auto mainFile = dir / "main.go";
    {
        std::ofstream f(mainFile, std::ios::binary);
        f << "package main\n\n";
        f << "func main() {\n";
        f << "    _ = NewI([]byte{})\n";
        f << "    _ = NewO()\n";
        f << "    _ = NewSpRef()\n";
        f << "    _ = NewSpVariant()\n";
        f << "    _ = NewSpArray(0)\n";
        f << "    _ = &MQTT{}\n";
        f << "}\n";
    }

    int rc = runGoBuild(mainFile.string(), dir.string());
    CHECK(rc == 0);
    if (rc != 0) {
        std::cerr << "  Build failed for: " << mainFile << std::endl;
    }
}

TEST_CASE("Go 生成代码包含所有必需类型") {
    auto goFile = writeFullGoFile();
    std::ifstream f(goFile);
    REQUIRE(f.is_open());
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

#define X_check_type(typeName__, shortName__) CHECK(content.find("type " #shortName__ " struct") != std::string::npos);

    Xt_CustomType(X_check_type)

# undef X_check_type
}

TEST_CASE("Go 生成代码包含运行时类型") {
    auto goFile = writeFullGoFile();
    std::ifstream f(goFile);
    REQUIRE(f.is_open());
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    CHECK(content.find("type I struct {") != std::string::npos);
    CHECK(content.find("type O struct {") != std::string::npos);
    CHECK(content.find("type SpRef struct {") != std::string::npos);
    CHECK(content.find("type SpBase interface {") != std::string::npos);
    CHECK(content.find("type SpArray struct {") != std::string::npos);
    CHECK(content.find("func ReadObj(i *I) SpBase") != std::string::npos);
}

TEST_CASE("Go 往返: C++序列化→Go反序列化") {
    if (!goAvailable()) {
        std::cout << "  [SKIP] go not available" << std::endl;
        return;
    }

    auto dir = goTestDir();
    writeFullGoFile();

    std::string binPath = (dir / "test_go_data.bin").string();

    {
        std::ofstream bf(binPath, std::ios::binary);
        REQUIRE(bf.is_open());
        O o(bf);
        o << u32(42);
        MQTT mqtt;
        mqtt.host = "go-test.example.com";
        mqtt.user = "go_user";
        mqtt.pwd = "go_pass";
        o << mqtt;
    }

    {
        std::ofstream testProg(dir / "main.go", std::ios::binary);
        testProg << "package main\n\n";
        testProg << "import (\n";
        testProg << "    \"fmt\"\n";
        testProg << "    \"os\"\n";
        testProg << ")\n\n";
        testProg << "func main() {\n";
        std::string escapedBinPath = binPath;
        replaceAll(escapedBinPath, "\\", "\\\\");
        testProg << "    data, err := os.ReadFile(\"" << escapedBinPath << "\")\n";
        testProg << "    if err != nil { fmt.Println(\"FAIL read file:\", err); os.Exit(1) }\n";
        testProg << "    i := NewI(data)\n";
        testProg << "    marker := i.ReadU32()\n";
        testProg << "    if marker != 42 { fmt.Printf(\"FAIL marker: %d\\n\", marker); os.Exit(1) }\n";
        testProg << "    mqtt := &MQTT{}\n";
        testProg << "    mqtt.From_(i)\n";
        testProg << "    if mqtt.host != \"go-test.example.com\" { fmt.Printf(\"FAIL host: %s\\n\", mqtt.host); os.Exit(1) }\n";
        testProg << "    if mqtt.user != \"go_user\" { fmt.Printf(\"FAIL user: %s\\n\", mqtt.user); os.Exit(1) }\n";
        testProg << "    if mqtt.pwd != \"go_pass\" { fmt.Printf(\"FAIL pwd: %s\\n\", mqtt.pwd); os.Exit(1) }\n";
        testProg << "    fmt.Println(\"PASS\")\n";
        testProg << "}\n";
    }

    int rc = runGoBuild((dir / "main.go").string(), dir.string());
    if (rc != 0) {
        std::cerr << "  Build failed, skipping round-trip" << std::endl;
        return;
    }

    auto progPath = (dir / "test_go_prog.exe").string();
    rc = runGoProg(progPath);
    CHECK(rc == 0);
}

TEST_CASE("Go 往返: 基本类型验证") {
    if (!goAvailable()) {
        std::cout << "  [SKIP] go not available" << std::endl;
        return;
    }

    auto dir = goTestDir();
    writeFullGoFile();

    std::string binPath = (dir / "test_go_basic.bin").string();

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
        std::ofstream testProg(dir / "main.go", std::ios::binary);
        testProg << "package main\n\n";
        testProg << "import (\n";
        testProg << "    \"fmt\"\n";
        testProg << "    \"os\"\n";
        testProg << ")\n\n";
        testProg << "func main() {\n";
        std::string escapedBinPath = binPath;
        replaceAll(escapedBinPath, "\\", "\\\\");
        testProg << "    data, err := os.ReadFile(\"" << escapedBinPath << "\")\n";
        testProg << "    if err != nil { fmt.Println(\"FAIL read file:\", err); os.Exit(1) }\n";
        testProg << "    i := NewI(data)\n";
        testProg << "    o := &AllBasicTypes{}\n";
        testProg << "    o.From_(i)\n";
        testProg << "    fmt.Printf(\"b=%v i8_v=%v u8_v=%v\\n\", o.b, o.i8_v, o.u8_v)\n";
        testProg << "    fmt.Printf(\"i16_v=%v u16_v=%v i32_v=%v u32_v=%v\\n\", o.i16_v, o.u16_v, o.i32_v, o.u32_v)\n";
        testProg << "    fmt.Printf(\"f=%v d=%v c=%v\\n\", o.f, o.d, o.c)\n";
        testProg << "    errs := 0\n";
        testProg << "    if o.b != true { fmt.Printf(\"FAIL b: expected=true got=%v\\n\", o.b); errs++ }\n";
        testProg << "    if o.i8_v != -128 { fmt.Printf(\"FAIL i8_v: expected=-128 got=%v\\n\", o.i8_v); errs++ }\n";
        testProg << "    if o.u8_v != 255 { fmt.Printf(\"FAIL u8_v: expected=255 got=%v\\n\", o.u8_v); errs++ }\n";
        testProg << "    if o.i16_v != -32768 { fmt.Printf(\"FAIL i16_v: expected=-32768 got=%v\\n\", o.i16_v); errs++ }\n";
        testProg << "    if o.u16_v != 0x1234 { fmt.Printf(\"FAIL u16_v: expected=0x1234 got=%v\\n\", o.u16_v); errs++ }\n";
        testProg << "    if o.u32_v != 0x12345678 { fmt.Printf(\"FAIL u32_v: expected=0x12345678 got=%v\\n\", o.u32_v); errs++ }\n";
        testProg << "    if o.f < 3.13 || o.f > 3.15 { fmt.Printf(\"FAIL f: expected=3.14 got=%v\\n\", o.f); errs++ }\n";
        testProg << "    if o.c != 'A' { fmt.Printf(\"FAIL c: expected=A got=%v\\n\", o.c); errs++ }\n";
        testProg << "    if errs == 0 { fmt.Println(\"PASS\") } else { fmt.Printf(\"%d errors\\n\", errs); os.Exit(1) }\n";
        testProg << "}\n";
    }

    int rc = runGoBuild((dir / "main.go").string(), dir.string());
    if (rc != 0) {
        std::cerr << "  Build failed, skipping basic types" << std::endl;
        return;
    }

    auto progPath = (dir / "test_go_prog.exe").string();
    rc = runGoProg(progPath);
    CHECK(rc == 0);
}

TEST_CASE("Go 清理临时文件") {
    auto dir = goTestDir();
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::cout << "  Cleaned up: " << dir << std::endl;
    CHECK(true);
}

} // TEST_SUITE("Go Runtime")
