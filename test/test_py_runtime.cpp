#include "test_common.hpp"
#include "test_temp_dir.hpp"
#include "PyMemberInfoImpl.hpp"
#include "PyGenClassCode.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

static std::string getRuntimePy() {
    auto p = fs::path(__FILE__).parent_path().parent_path() / "runtimes" / "py" / "stream-punk.py";
    return p.string();
}

static std::string generateFullPythonCode() {
    std::stringstream ss;

    std::ifstream runtime(getRuntimePy());
    if (runtime.is_open()) {
        ss << runtime.rdbuf();
    } else {
        std::cerr << "WARNING: could not open " << getRuntimePy() << std::endl;
    }
    ss << "\n\n";

    ss << "class E_StreamPunkType:\n";

#define X_outPutEnumMember(type, name, ...) ss << "    " << #name << " = " << static_cast<int>(E_type::name) << "\n";

    Xt_Type(X_outPutEnumMember);

# undef X_outPutEnumMember

    ss << "\n\n";
    ss << R"(
class Base:
    typeID = E_StreamPunkType.Base

    def __init__(self):
        pass

    def from_(self, i: I):
        return self

    def to(self, o: O):
        return self


def read_obj(i: I):
    id_ = i.read_u32()
)";
    bool first = true;

#define X_case_type(typeName__, shortName__) \
    if (!first) ss << "    elif "; else { ss << "    if "; first = false; } \
    ss << "id_ == E_StreamPunkType." #shortName__ ":\n"; \
    ss << "        obj = " #shortName__ "()\n"; \
    ss << "        obj.from_(i)\n"; \
    ss << "        return obj\n";

    Xt_CustomType(X_case_type);

# undef X_case_type

    ss << R"(
    return None


def write_obj(o: O, obj: Base):
    o.write_u32(type(obj).typeID)
    obj.to(o)


)";

#define X_outputClassCode(typeName__, ...) ss << genPyClassCode<typeName__>();

    Xt_CustomType(X_outputClassCode)

# undef X_outputClassCode

    return ss.str();
}

static fs::path pyTestDir() {
    auto dir = sp_test::temp_root() / "stream-punk-pytest";
    fs::create_directories(dir);
    return dir;
}

static fs::path writeFullPyFile() {
    auto dir = pyTestDir();
    auto pyFile = dir / "stream_punk_data.py";
    std::ofstream f(pyFile);
    f << generateFullPythonCode();
    return pyFile;
}

static int runPythonCheck(const std::string& pythonCode, const std::string& testDir) {
    auto dir = pyTestDir();
    auto scriptFile = dir / "_test_script.py";
    {
        std::ofstream f(scriptFile);
        f << "import sys\n";
        f << "sys.path.insert(0, r'" << dir.string() << "')\n";
        f << pythonCode;
    }
    std::string cmd = "python \"" + scriptFile.string() + "\" 2>&1";
    return std::system(cmd.c_str());
}

TEST_SUITE("Python Runtime") {

TEST_CASE("Python 语法检查") {
    auto pyFile = writeFullPyFile();
    std::string code;
    code += "import ast\n";
    code += "src = open(r'" + pyFile.string() + "', encoding='utf-8').read()\n";
    code += "ast.parse(src)\n";
    code += "print('syntax OK')\n";
    int ret = runPythonCheck(code, pyFile.parent_path().string());
    CHECK(ret == 0);
}

TEST_CASE("Python 导入测试") {
    auto pyFile = writeFullPyFile();
    std::string code;
    code += "from stream_punk_data import I, O, Base, SpRef, SpArray, SpVariant\n";
    code += "from stream_punk_data import MQTT, Test, AllBasicTypes, TemplateContainer\n";
    code += "from stream_punk_data import PointerContainer, ComplexTemplateNesting, ComprehensiveContainer\n";
    code += "from stream_punk_data import Child, SelfReferential, TemplateAndPointer\n";
    code += "from stream_punk_data import InheritanceAndSelfReference, MegaComplexClass, SuperComplexContainer\n";
    code += "from stream_punk_data import PointerDemo, ContainerDemo\n";
    code += "from stream_punk_data import NetworkSystem, Device, NetworkDevice, Sensor, TemperatureSensor\n";
    code += "from stream_punk_data import SmartHomeSystem, MultiLevelContainer, SptrTest, MousePosition\n";
    code += "from stream_punk_data import read_obj, write_obj, E_StreamPunkType\n";
    code += "print('import OK')\n";
    int ret = runPythonCheck(code, pyFile.parent_path().string());
    CHECK(ret == 0);
}

TEST_CASE("Python 往返: MQTT") {
    auto pyFile = writeFullPyFile();
    auto binDir = pyFile.parent_path();

    MQTT mqtt;
    mqtt.host = "test.example.com";
    mqtt.user = "admin";
    mqtt.pwd  = "secret123";
    auto binFile = binDir / "mqtt_rt.bin";
    {
        std::ofstream of(binFile, std::ios::binary);
        O o(of);
        o << mqtt;
    }

    std::string code;
    code += "from stream_punk_data import I, MQTT\n";
    code += "data = open(r'" + binFile.string() + "', 'rb').read()\n";
    code += "m = MQTT().from_(I(data))\n";
    code += "assert m.host == 'test.example.com', f'host mismatch: {m.host}'\n";
    code += "assert m.user == 'admin', f'user mismatch: {m.user}'\n";
    code += "assert m.pwd == 'secret123', f'pwd mismatch: {m.pwd}'\n";
    code += "print('MQTT round-trip OK')\n";
    int ret = runPythonCheck(code, binDir.string());
    CHECK(ret == 0);
}

TEST_CASE("Python 往返: AllBasicTypes") {
    auto pyFile = writeFullPyFile();
    auto binDir = pyFile.parent_path();

    AllBasicTypes abt;
    abt.b = true;
    abt.i8_v = -128;
    abt.u8_v = 255;
    abt.i16_v = -32768;
    abt.u16_v = 65535;
    abt.i32_v = -2147483648;
    abt.u32_v = 4294967295u;
    abt.i64_v = -9000000000LL;
    abt.u64_v = 18000000000ULL;
    abt.f = 3.14f;
    abt.d = 2.718281828;
    abt.c = 'A';
    abt.c8 = u8'B';
    abt.c16 = u'中';
    abt.c32 = U'世';
    auto binFile = binDir / "abt_rt.bin";
    {
        std::ofstream of(binFile, std::ios::binary);
        O o(of);
        o << abt;
    }

    std::string code;
    code += "from stream_punk_data import I, AllBasicTypes\n";
    code += "data = open(r'" + binFile.string() + "', 'rb').read()\n";
    code += "a = AllBasicTypes().from_(I(data))\n";
    code += "assert a.b == True\n";
    code += "assert a.i8_v == -128\n";
    code += "assert a.u8_v == 255\n";
    code += "assert a.i16_v == -32768\n";
    code += "assert a.u16_v == 65535\n";
    code += "assert a.i32_v == -2147483648\n";
    code += "assert a.u32_v == 4294967295\n";
    code += "assert a.i64_v == -9000000000\n";
    code += "assert a.u64_v == 18000000000\n";
    code += "assert abs(a.f - 3.14) < 0.01\n";
    code += "assert abs(a.d - 2.718281828) < 0.000001\n";
    code += "assert a.c == 'A'\n";
    code += "assert a.c8 == 'B'\n";
    code += "assert a.c16 == '中'\n";
    code += "assert a.c32 == '世'\n";
    code += "print('AllBasicTypes round-trip OK')\n";
    int ret = runPythonCheck(code, binDir.string());
    CHECK(ret == 0);
}

TEST_CASE("Python 往返: TemplateContainer") {
    auto pyFile = writeFullPyFile();
    auto binDir = pyFile.parent_path();

    TemplateContainer tc;
    tc.s = "Hello Template";
    tc.u8s = u8"UTF-8 \u4F60\u597D";
    tc.vec = { -5, 0, 42, 100 };
    tc.deq = { 1.1, 2.2, 3.3 };
    tc.lst = { "alpha", "beta", "gamma" };
    tc.shortForwardList = { 10, 20, 30 };
    tc.uintSet = { 100, 200, 300 };
    tc.stringHashSet = { "red", "green", "blue" };
    tc.intStringMap = { {1, "one"}, {2, "two"}, {3, "three"} };
    tc.stringFloatHashMap = { {"pi", 3.14f}, {"e", 2.72f} };
    auto binFile = binDir / "tc_rt.bin";
    {
        std::ofstream of(binFile, std::ios::binary);
        O o(of);
        o << tc;
    }

    std::string code;
    code += "from stream_punk_data import I, TemplateContainer\n";
    code += "data = open(r'" + binFile.string() + "', 'rb').read()\n";
    code += "t = TemplateContainer().from_(I(data))\n";
    code += "assert t.s == 'Hello Template'\n";
    code += "assert t.vec == [-5, 0, 42, 100]\n";
    code += "assert len(t.deq) == 3\n";
    code += "assert abs(t.deq[0] - 1.1) < 0.001\n";
    code += "assert abs(t.deq[1] - 2.2) < 0.001\n";
    code += "assert abs(t.deq[2] - 3.3) < 0.001\n";
    code += "assert t.lst == ['alpha', 'beta', 'gamma']\n";
    code += "assert t.shortForwardList == [10, 20, 30]\n";
    code += "assert t.uintSet == {100, 200, 300}\n";
    code += "assert t.stringHashSet == {'red', 'green', 'blue'}\n";
    code += "assert t.intStringMap == {1: 'one', 2: 'two', 3: 'three'}\n";
    code += "assert len(t.stringFloatHashMap) == 2\n";
    code += "print('TemplateContainer round-trip OK')\n";
    int ret = runPythonCheck(code, binDir.string());
    CHECK(ret == 0);
}

TEST_CASE("Python 往返: ComplexTemplateNesting") {
    auto pyFile = writeFullPyFile();
    auto binDir = pyFile.parent_path();

    ComplexTemplateNesting ctn;
    ctn.nestedVectors = { { {1, 2}, {3, 4} }, { {5, 6, 7} } };
    ctn.arrayVectors = { {1.5f, 2.5f}, {3.5f, 4.5f, 5.5f} };
    ctn.mapVectors = { {"evens", {2, 4, 6}}, {"odds", {1, 3, 5}} };
    ctn.setVecs = { {-10, -20}, {-30, -40, -50} };
    auto binFile = binDir / "ctn_rt.bin";
    {
        std::ofstream of(binFile, std::ios::binary);
        O o(of);
        o << ctn;
    }

    std::string code;
    code += "from stream_punk_data import I, ComplexTemplateNesting\n";
    code += "data = open(r'" + binFile.string() + "', 'rb').read()\n";
    code += "c = ComplexTemplateNesting().from_(I(data))\n";
    code += "assert c.nestedVectors == [[[1, 2], [3, 4]], [[5, 6, 7]]]\n";
    code += "assert len(c.mapVectors) == 2\n";
    code += "assert c.mapVectors['evens'] == [2, 4, 6]\n";
    code += "assert c.mapVectors['odds'] == [1, 3, 5]\n";
    code += "assert len(c.setVecs) == 2\n";
    code += "print('ComplexTemplateNesting round-trip OK')\n";
    int ret = runPythonCheck(code, binDir.string());
    CHECK(ret == 0);
}

TEST_CASE("Python 往返: Child（继承）") {
    auto pyFile = writeFullPyFile();
    auto binDir = pyFile.parent_path();

    Child child;
    child.b = true;
    child.i8_v = -100;
    child.u8_v = 200;
    child.i16_v = -30000;
    child.u16_v = 60000;
    child.i32_v = 123456789;
    child.u32_v = 987654321u;
    child.i64_v = 7777777777LL;
    child.u64_v = 66666666666ULL;
    child.f = 1.5f;
    child.d = 2.5;
    child.c = 'Z';
    child.c8 = u8'X';
    child.c16 = u'中';
    child.c32 = U'世';
    auto binFile = binDir / "child_rt.bin";
    {
        std::ofstream of(binFile, std::ios::binary);
        O o(of);
        o << child;
    }

    std::string code;
    code += "from stream_punk_data import I, Child\n";
    code += "data = open(r'" + binFile.string() + "', 'rb').read()\n";
    code += "c = Child().from_(I(data))\n";
    code += "assert c.b == True\n";
    code += "assert c.i8_v == -100\n";
    code += "assert c.u8_v == 200\n";
    code += "assert c.i16_v == -30000\n";
    code += "assert c.u16_v == 60000\n";
    code += "assert c.i32_v == 123456789\n";
    code += "assert c.u32_v == 987654321\n";
    code += "assert c.i64_v == 7777777777\n";
    code += "assert c.u64_v == 66666666666\n";
    code += "assert abs(c.f - 1.5) < 0.01\n";
    code += "assert abs(c.d - 2.5) < 0.000001\n";
    code += "assert c.c == 'Z'\n";
    code += "assert c.c8 == 'X'\n";
    code += "assert c.c16 == '中'\n";
    code += "assert c.c32 == '世'\n";
    code += "print('Child round-trip OK')\n";
    int ret = runPythonCheck(code, binDir.string());
    CHECK(ret == 0);
}

TEST_CASE("Python 往返: PointerContainer") {
    auto pyFile = writeFullPyFile();
    auto binDir = pyFile.parent_path();

    PointerContainer pc;
    pc.raw_ptr = new int(42);
    pc.shared_ptr_int = std::make_shared<int>(100);
    pc.unique_ptr_int = std::make_unique<int>(200);
    auto binFile = binDir / "pc_rt.bin";
    {
        std::ofstream of(binFile, std::ios::binary);
        O o(of);
        o << pc;
    }
    delete pc.raw_ptr;

    std::string code;
    code += "from stream_punk_data import I, PointerContainer\n";
    code += "data = open(r'" + binFile.string() + "', 'rb').read()\n";
    code += "p = PointerContainer().from_(I(data))\n";
    code += "assert p.raw_ptr.value == 42\n";
    code += "assert p.shared_ptr_int.value == 100\n";
    code += "assert p.unique_ptr_int.value == 200\n";
    code += "print('PointerContainer round-trip OK')\n";
    int ret = runPythonCheck(code, binDir.string());
    CHECK(ret == 0);
}

TEST_CASE("Python 往返: Python序列化→C++反序列化") {
    auto pyFile = writeFullPyFile();
    auto binDir = pyFile.parent_path();

    auto binFile = binDir / "py_to_cpp.bin";
    std::string code;
    code += "from stream_punk_data import I, O, Test, write_obj\n";
    code += "t = Test()\n";
    code += "t.name = 'PythonTest'\n";
    code += "t.pwd = 'pysecret'\n";
    code += "t.gateWay = '192.168.1.1'\n";
    code += "t.mask = '255.255.255.0'\n";
    code += "t.ip = '10.0.0.1'\n";
    code += "t.dns1 = '8.8.8.8'\n";
    code += "t.dns2 = '8.8.4.4'\n";
    code += "o = O()\n";
    code += "write_obj(o, t)\n";
    code += "open(r'" + binFile.string() + "', 'wb').write(o.to_bytes())\n";
    code += "print('Python serialize OK')\n";
    int ret = runPythonCheck(code, binDir.string());
    REQUIRE(ret == 0);

    Test fromPy;
    {
        std::ifstream inf(binFile, std::ios::binary);
        REQUIRE(inf.is_open());
        I i(inf);
        u32 typeID;
        i >> typeID;
        i >> fromPy;
    }
    CHECK(fromPy.name == "PythonTest");
    CHECK(fromPy.pwd == "pysecret");
    CHECK(fromPy.gateWay == "192.168.1.1");
    CHECK(fromPy.mask == "255.255.255.0");
    CHECK(fromPy.ip == "10.0.0.1");
    CHECK(fromPy.dns1 == "8.8.8.8");
    CHECK(fromPy.dns2 == "8.8.4.4");
}

TEST_CASE("Python 清理临时文件") {
    auto dir = pyTestDir();
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::cout << "  Cleaned up: " << dir << std::endl;
    CHECK(true);
}

} // TEST_SUITE("Python Runtime")
