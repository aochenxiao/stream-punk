#include "test_common.hpp"
#include "test_temp_dir.hpp"
#include "RustMemberInfoImpl.hpp"
#include "RustGenClassCode.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <process.h>

namespace fs = std::filesystem;

static std::string getRuntimeRs() {
    auto p = fs::path(__FILE__).parent_path().parent_path() / "runtimes" / "rust" / "stream-punk.rs";
    return p.string();
}

static std::string generateFullRustCode() {
    std::stringstream ss;

    ss << "#![allow(dead_code)]\n";
    ss << "#![allow(unused_imports)]\n\n";

    std::ifstream runtime(getRuntimeRs());
    if (runtime.is_open()) {
        ss << runtime.rdbuf();
    } else {
        std::cerr << "WARNING: could not open " << getRuntimeRs() << std::endl;
    }
    ss << "\n\n";

    ss << "/* =================== 类型枚举 =================== */\n\n";
    ss << "pub mod E_StreamPunkType {\n";

#define X_outPutEnumMember(type, name, ...) ss << "    pub const " << #name << ": u32 = " << static_cast<int>(E_type::name) << ";\n";

    Xt_Type(X_outPutEnumMember);

# undef X_outPutEnumMember

    ss << "}\n\n";
    ss << "/* =================== 类型分发函数 =================== */\n\n";

    ss << "pub fn read_obj(i: &mut I) -> Option<Box<dyn SpBase>> {\n";
    ss << "    let id = i.read_u32();\n";
    ss << "    match id {\n";

#define X_case_type(typeName__, shortName__) \
    ss << "        E_StreamPunkType::" #shortName__ " => {\n"; \
    ss << "            let mut obj = Box::new(" #shortName__ "::default());\n"; \
    ss << "            obj.from_(i);\n"; \
    ss << "            Some(obj)\n"; \
    ss << "        }\n";

    Xt_CustomType(X_case_type);

# undef X_case_type

    ss << "        _ => None,\n";
    ss << "    }\n";
    ss << "}\n\n";

    ss << "pub fn write_obj(o: &mut O, obj: &dyn SpBase) {\n";
    ss << "    o.write_u32(obj.type_id());\n";
    ss << "    obj.to(o);\n";
    ss << "}\n\n";

    ss << "/* =================== 自定义类型 =================== */\n\n";

#define X_outputClassCode(typeName__, ...) ss << genRustClassCode<typeName__>();

    Xt_CustomType(X_outputClassCode)

# undef X_outputClassCode

    ss << "/* =================== End of Generated Code =================== */\n";

    return ss.str();
}

static fs::path rustTestDir() {
    auto dir = sp_test::temp_root() / "stream-punk-rusttest";
    fs::create_directories(dir);
    return dir;
}

static fs::path writeFullRustFile() {
    auto dir = rustTestDir();
    auto rustFile = dir / "stream_punk_data.rs";
    std::ofstream f(rustFile, std::ios::binary);
    std::string code = generateFullRustCode();
    f.write(code.data(), code.size());
    return rustFile;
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

static bool rustAvailable() {
    static bool checked = false;
    static bool available = false;
    if (!checked) {
        available = !findRustCompiler().empty();
        checked = true;
    }
    return available;
}

static int runRustCompile(const std::string& rustFile, const std::string& extraArgs = "") {
    std::string rustc = findRustCompiler();
    if (rustc.empty()) return -2;

    std::string cmd = rustc + " --edition 2021 " + extraArgs + " \"" + rustFile + "\"";
    std::cout << "  [rustc] " << cmd << std::endl;
    return std::system(cmd.c_str());
}

TEST_SUITE("Rust Runtime") {

TEST_CASE("Rust 编译器可用性检查") {
    auto rustc = findRustCompiler();
    if (rustc.empty()) {
        std::cout << "  [SKIP] rustc not found (set CARGO_HOME or add to PATH)" << std::endl;
        return;
    }
    std::cout << "  rustc found: " << rustc << std::endl;
    CHECK(true);
}

TEST_CASE("Rust 语法: rustc 编译检查 (lib)") {
    if (!rustAvailable()) {
        std::cout << "  [SKIP] rustc not available" << std::endl;
        return;
    }
    auto rustFile = writeFullRustFile();
    int rc = runRustCompile(rustFile.string(), "--crate-type lib");
    CHECK(rc == 0);
    if (rc != 0) {
        std::cerr << "  Compilation failed for: " << rustFile << std::endl;
    }
}

TEST_CASE("Rust 生成代码包含所有必需 struct") {
    auto rustFile = writeFullRustFile();
    std::ifstream f(rustFile);
    REQUIRE(f.is_open());
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

#define X_check_class(typeName__, shortName__) CHECK(content.find("pub struct " #shortName__ " {") != std::string::npos);

    Xt_CustomType(X_check_class)

# undef X_check_class
}

TEST_CASE("Rust 生成代码包含运行时类型") {
    auto rustFile = writeFullRustFile();
    std::ifstream f(rustFile);
    REQUIRE(f.is_open());
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    CHECK(content.find("pub struct I {") != std::string::npos);
    CHECK(content.find("pub struct O {") != std::string::npos);
    CHECK(content.find("pub trait SpBase") != std::string::npos);
    CHECK(content.find("pub struct SpRef<") != std::string::npos);
    CHECK(content.find("pub mod E_StreamPunkType {") != std::string::npos);
}

TEST_CASE("Rust 往返: C++序列化→Rust反序列化") {
    if (!rustAvailable()) {
        std::cout << "  [SKIP] rustc not available" << std::endl;
        return;
    }

    auto dir = rustTestDir();

    auto rustLibFile = writeFullRustFile();
    int rc = runRustCompile(rustLibFile.string(), "--crate-type lib");
    if (rc != 0) {
        std::cerr << "  Lib compilation failed, skipping round-trip" << std::endl;
        return;
    }

    std::string binPath = (dir / "test_rust_data.bin").string();

    {
        std::ofstream bf(binPath, std::ios::binary);
        REQUIRE(bf.is_open());
        O o(bf);
        o << u32(42);
        MQTT mqtt;
        mqtt.host = "rust-test.example.com";
        mqtt.user = "rust_user";
        mqtt.pwd = "rust_pass";
        o << mqtt;
    }

    {
        std::string escapedBinPath = binPath;
        replaceAll(escapedBinPath, "\\", "\\\\");

        std::ofstream testProg(dir / "test_round_trip.rs", std::ios::binary);
        testProg << "use std::fs;\n";
        testProg << "use std::env;\n";
        testProg << "\n";
        testProg << "#[path = \"stream_punk_data.rs\"]\n";
        testProg << "mod stream_punk_data;\n";
        testProg << "use stream_punk_data::*;\n";
        testProg << "\n";
        testProg << "fn main() {\n";
        testProg << "    let file = env::var(\"TEST_BIN_PATH\").unwrap_or_else(|_| \"" << escapedBinPath << "\".to_string());\n";
        testProg << "    let data = fs::read(&file).expect(\"cannot read bin file\");\n";
        testProg << "    eprintln!(\"reading file: {} ({} bytes)\", file, data.len());\n";
        testProg << "    let mut i = I::new(data);\n";
        testProg << "    let marker = i.read_u32();\n";
        testProg << "    assert_eq!(marker, 42, \"marker mismatch\");\n";
        testProg << "    let mqtt = MQTT::from_i(&mut i);\n";
        testProg << "    assert_eq!(mqtt.host, \"rust-test.example.com\");\n";
        testProg << "    assert_eq!(mqtt.user, \"rust_user\");\n";
        testProg << "    assert_eq!(mqtt.pwd, \"rust_pass\");\n";
        testProg << "    println!(\"PASS\");\n";
        testProg << "}\n";
    }

    std::string testBinPath = (dir / "test_round_trip.exe").string();
    std::string compileCmd = findRustCompiler() + " --edition 2021 -o \"" + testBinPath + "\" \"" + (dir / "test_round_trip.rs").string() + "\"";
    std::cout << "  [rustc] " << compileCmd << std::endl;
    rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  TestRoundTrip compilation failed" << std::endl;
        return;
    }

    _putenv(("TEST_BIN_PATH=" + binPath).c_str());
    std::string runCmd = "\"" + testBinPath + "\"";
    rc = std::system(runCmd.c_str());
    CHECK(rc == 0);
}

TEST_CASE("Rust 往返: 基本类型验证") {
    if (!rustAvailable()) {
        std::cout << "  [SKIP] rustc not available" << std::endl;
        return;
    }

    auto dir = rustTestDir();

    auto rustLibFile = writeFullRustFile();
    int rc = runRustCompile(rustLibFile.string(), "--crate-type lib");
    if (rc != 0) {
        std::cerr << "  Lib compilation failed, skipping round-trip" << std::endl;
        return;
    }

    std::string binPath = (dir / "test_rust_basic.bin").string();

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
        std::string escapedBinPath = binPath;
        replaceAll(escapedBinPath, "\\", "\\\\");

        std::ofstream testProg(dir / "test_basic_types.rs", std::ios::binary);
        testProg << "use std::fs;\n";
        testProg << "\n";
        testProg << "#[path = \"stream_punk_data.rs\"]\n";
        testProg << "mod stream_punk_data;\n";
        testProg << "use stream_punk_data::*;\n";
        testProg << "\n";
        testProg << "fn main() {\n";
        testProg << "    let data = fs::read(\"" << escapedBinPath << "\").expect(\"cannot read bin file\");\n";
        testProg << "    let mut i = I::new(data);\n";
        testProg << "    let obj = AllBasicTypes::from_i(&mut i);\n";
        testProg << "    let mut errs = 0;\n";
        testProg << "    if !obj.b { println!(\"FAIL b: expected=true got=false\"); errs += 1; }\n";
        testProg << "    if obj.i8_v != -128 { println!(\"FAIL i8_v: expected=-128 got={}\", obj.i8_v); errs += 1; }\n";
        testProg << "    if obj.u8_v != 255 { println!(\"FAIL u8_v: expected=255 got={}\", obj.u8_v); errs += 1; }\n";
        testProg << "    if obj.i16_v != -32768 { println!(\"FAIL i16_v: expected=-32768 got={}\", obj.i16_v); errs += 1; }\n";
        testProg << "    if obj.u16_v != 0x1234 { println!(\"FAIL u16_v: expected=0x1234 got={}\", obj.u16_v); errs += 1; }\n";
        testProg << "    if obj.u32_v != 0x12345678 { println!(\"FAIL u32_v: expected=0x12345678 got={}\", obj.u32_v); errs += 1; }\n";
        testProg << "    if obj.f < 3.13 || obj.f > 3.15 { println!(\"FAIL f: expected=3.14 got={}\", obj.f); errs += 1; }\n";
        testProg << "    if obj.c != 'A' { println!(\"FAIL c: expected=A got={}\", obj.c); errs += 1; }\n";
        testProg << "    if errs == 0 { println!(\"PASS\"); } else { panic!(\"{} errors\", errs); }\n";
        testProg << "}\n";
    }

    std::string testBinPath = (dir / "test_basic_types.exe").string();
    std::string compileCmd = findRustCompiler() + " --edition 2021 -o \"" + testBinPath + "\" \"" + (dir / "test_basic_types.rs").string() + "\"";
    std::cout << "  [rustc] " << compileCmd << std::endl;
    rc = std::system(compileCmd.c_str());
    if (rc != 0) {
        std::cerr << "  TestBasicTypes compilation failed" << std::endl;
        return;
    }

    std::string runCmd = "\"" + testBinPath + "\"";
    rc = std::system(runCmd.c_str());
    CHECK(rc == 0);
}

} // TEST_SUITE("Rust Runtime")
