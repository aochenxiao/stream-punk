/*
    spoi_java_generator.cpp — Java SPOI 代码生成器

    方法清单、操作码、比较符统一来自 spoi_builder_table.hpp，
    本文件只保留 Java 的语法模板。
*/

#include "spoi_generator.hpp"
#include "spoi_builder_table.hpp"
#include <sstream>
#include <iostream>

using namespace spoi_gen;

namespace {

std::string javaOpRef(const char* op) {
    return std::string("Op.") + op;
}

// ArrayList<Byte> -> byte[]，保持既有输出格式不变
std::string javaListToBytes(const std::string& varName) {
    return "byte[] result = new byte[" + varName + ".size()];\n"
           "        for (int i = 0; i < " + varName + ".size(); i++) result[i] = " + varName + ".get(i);\n";
}

void emitUpdateMethods(std::ostream& ss) {
    ss << "    public static class SpoiUpdate {\n";
    ss << "        private SpoiStream stream = new SpoiStream();\n\n";

    for (auto& m : kSpoiUpdateRows) {
        if (!(m.langs & L_JAVA)) continue;
        const std::string name = spoiToCamel(m.id);
        const std::string op = javaOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::RawBytes:
                ss << "        public SpoiUpdate " << name << "(int[] path, byte[] value) {\n";
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", path, value));\n";
                ss << "            return this;\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::SetI32:
            case SpoiKind::SetU32:
                ss << "        public SpoiUpdate " << name << "(int[] path, int value) {\n";
                ss << "            return set(path, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(value).array());\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::SetF64:
                ss << "        public SpoiUpdate " << name << "(int[] path, double value) {\n";
                ss << "            return set(path, ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putDouble(value).array());\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::SetStr:
                ss << "        public SpoiUpdate " << name << "(int[] path, String value) {\n";
                ss << "            byte[] data = value.getBytes(StandardCharsets.UTF_8);\n";
                ss << "            ArrayList<Byte> buf = new ArrayList<>();\n";
                ss << "            writeVarint(buf, data.length);\n";
                ss << "            for (byte b : data) buf.add(b);\n";
                ss << "            " << javaListToBytes("buf") << "            return set(path, result);\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::SetBool:
                ss << "        public SpoiUpdate " << name << "(int[] path, boolean value) {\n";
                ss << "            return set(path, new byte[]{(byte)(value ? 1 : 0)});\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::AddI32:
                ss << "        public SpoiUpdate " << name << "(int[] path, int delta) {\n";
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", path,\n";
                ss << "                ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(delta).array()));\n";
                ss << "            return this;\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::PathOnly:
                ss << "        public SpoiUpdate " << name << "(int[] path) {\n";
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", path, new byte[0]));\n";
                ss << "            return this;\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::Build:
                ss << "        public byte[] " << name << "() { return stream.build(); }\n";
                break;
            case SpoiKind::BuildHex:
                ss << "        public String " << name << "() { return stream.buildHex(); }\n";
                break;
            default:
                break;
        }
    }
    ss << "    }\n\n";
}

void emitQueryMethods(std::ostream& ss) {
    ss << "    public static class SpoiQuery {\n";
    ss << "        private SpoiStream stream = new SpoiStream();\n\n";

    for (auto& m : kSpoiQueryRows) {
        if (!(m.langs & L_JAVA)) continue;
        const std::string name = spoiToCamel(m.id);
        const std::string op = javaOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::Nav:
                ss << "        public SpoiQuery " << name << "(int field) {\n";
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", new int[]{field}, new byte[0]));\n";
                ss << "            return this;\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::FieldCmpRaw:
                ss << "        public SpoiQuery " << name << "(int field, int cmpOp, byte[] value) {\n";
                ss << "            ArrayList<Byte> buf = new ArrayList<>();\n";
                ss << "            writeU32(buf, field);\n";
                ss << "            buf.add((byte)cmpOp);\n";
                ss << "            writeVarint(buf, value.length);\n";
                ss << "            for (byte b : value) buf.add(b);\n";
                ss << "            " << javaListToBytes("buf");
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", new int[0], result));\n";
                ss << "            return this;\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::FilterI32:
                ss << "        public SpoiQuery " << name << "(int field, int cmpOp, int value) {\n";
                ss << "            return filter(field, cmpOp, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(value).array());\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::FilterStr:
                ss << "        public SpoiQuery " << name << "(int field, int cmpOp, String value) {\n";
                ss << "            byte[] data = value.getBytes(StandardCharsets.UTF_8);\n";
                ss << "            ArrayList<Byte> buf = new ArrayList<>();\n";
                ss << "            writeVarint(buf, data.length);\n";
                ss << "            for (byte b : data) buf.add(b);\n";
                ss << "            " << javaListToBytes("buf");
                ss << "            return filter(field, cmpOp, result);\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::SelectFields:
                ss << "        public SpoiQuery " << name << "(int... fields) {\n";
                ss << "            ArrayList<Byte> buf = new ArrayList<>();\n";
                ss << "            writeU32(buf, fields.length);\n";
                ss << "            for (int f : fields) writeU32(buf, f);\n";
                ss << "            " << javaListToBytes("buf");
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", new int[0], result));\n";
                ss << "            return this;\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::SortFieldBool:
                ss << "        public SpoiQuery " << name << "(int field, boolean ascending) {\n";
                ss << "            ArrayList<Byte> buf = new ArrayList<>();\n";
                ss << "            writeU32(buf, field);\n";
                ss << "            buf.add((byte)(ascending ? 1 : 0));\n";
                ss << "            " << javaListToBytes("buf");
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", new int[0], result));\n";
                ss << "            return this;\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::OpOnly:
                ss << "        public SpoiQuery " << name << "() {\n";
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", new int[0], new byte[0]));\n";
                ss << "            return this;\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::U32Arg:
            case SpoiKind::U32ArgDefault0:
            case SpoiKind::U32Field:
                ss << "        public SpoiQuery " << name << "(int " << m.arg << ") {\n";
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", new int[0],\n";
                ss << "                ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(" << m.arg << ").array()));\n";
                ss << "            return this;\n";
                ss << "        }\n\n";
                break;
            case SpoiKind::Build:
                ss << "        public byte[] " << name << "() {\n";
                ss << "            stream.instructions.add(new SpoiInstruction(" << op << ", new int[0], new byte[0]));\n";
                ss << "            return stream.build();\n";
                ss << "        }\n";
                break;
            default:
                break;
        }
    }
    ss << "    }\n";
}

} // namespace

std::string generateJavaSpoi(const std::vector<SpoiTypeInfo>& types) {
    std::stringstream ss;

    ss << "// ============================================================\n";
    ss << "// SPOI — StreamPunk Operation Instruction\n";
    ss << "// Java 查询/更新 Builder（自动生成）\n";
    ss << "// ============================================================\n\n";

    ss << "import java.nio.ByteBuffer;\n";
    ss << "import java.nio.ByteOrder;\n";
    ss << "import java.nio.charset.StandardCharsets;\n";
    ss << "import java.util.ArrayList;\n";
    ss << "import java.util.Formatter;\n\n";

    // ── 操作码常量 ──
    ss << "// 操作码\n";
    ss << "class Op {\n";
    spoiEmitOpLines(ss, SpoiDialect::Java);
    ss << "}\n\n";

    // ── 比较运算符 ──
    ss << "// 比较运算符\n";
    ss << "class Cmp {\n";
    spoiEmitCmpLines(ss, SpoiDialect::Java);
    ss << "}\n\n";

    ss << "public class SPOI {\n";
    ss << "    public static final int PATH_DEREF = 0xFFFF;\n\n";

    // ── 类型成员常量 ──
    ss << "    // 类型成员索引常量\n";
    for (auto& t : types) {
        ss << "    // " << t.className << "\n";
        for (auto& f : t.fields) {
            ss << "    public static final int " << t.className << "_" << f.name << " = " << f.index << ";\n";
        }
        ss << "\n";
    }

    // ── Varint 编码 ──
    ss << "    // Varint 编码\n";
    ss << "    private static void writeVarint(ArrayList<Byte> buf, int v) {\n";
    ss << "        while (v >= 0x80) {\n";
    ss << "            buf.add((byte)((v & 0x7F) | 0x80));\n";
    ss << "            v >>>= 7;\n";
    ss << "        }\n";
    ss << "        buf.add((byte)(v & 0x7F));\n";
    ss << "    }\n\n";
    ss << "    private static void writeU32(ArrayList<Byte> buf, int v) {\n";
    ss << "        buf.add((byte)(v & 0xFF));\n";
    ss << "        buf.add((byte)((v >>> 8) & 0xFF));\n";
    ss << "        buf.add((byte)((v >>> 16) & 0xFF));\n";
    ss << "        buf.add((byte)((v >>> 24) & 0xFF));\n";
    ss << "    }\n\n";

    // ── SpoiInstruction ──
    ss << "    // SpoiInstruction\n";
    ss << "    public static class SpoiInstruction {\n";
    ss << "        public int op;\n";
    ss << "        public int[] path;\n";
    ss << "        public byte[] operand;\n\n";
    ss << "        public SpoiInstruction(int op, int[] path, byte[] operand) {\n";
    ss << "            this.op = op;\n";
    ss << "            this.path = path;\n";
    ss << "            this.operand = operand != null ? operand : new byte[0];\n";
    ss << "        }\n\n";
    ss << "        public byte[] serialize() {\n";
    ss << "            ArrayList<Byte> buf = new ArrayList<>();\n";
    ss << "            buf.add((byte)op);\n";
    ss << "            writeVarint(buf, path.length);\n";
    ss << "            for (int seg : path) writeU32(buf, seg);\n";
    ss << "            writeVarint(buf, operand.length);\n";
    ss << "            for (byte b : operand) buf.add(b);\n";
    ss << "            " << javaListToBytes("buf") << "            return result;\n";
    ss << "        }\n";
    ss << "    }\n\n";

    // ── SpoiStream ──
    ss << "    // SpoiStream\n";
    ss << "    public static class SpoiStream {\n";
    ss << "        public ArrayList<SpoiInstruction> instructions = new ArrayList<>();\n\n";
    ss << "        public byte[] build() {\n";
    ss << "            ArrayList<Byte> buf = new ArrayList<>();\n";
    ss << "            writeVarint(buf, instructions.size());\n";
    ss << "            for (SpoiInstruction inst : instructions) {\n";
    ss << "                for (byte b : inst.serialize()) buf.add(b);\n";
    ss << "            }\n";
    ss << "            " << javaListToBytes("buf") << "            return result;\n";
    ss << "        }\n\n";
    ss << "        public String buildHex() {\n";
    ss << "            StringBuilder sb = new StringBuilder();\n";
    ss << "            Formatter fmt = new Formatter(sb);\n";
    ss << "            for (byte b : build()) fmt.format(\"%02x\", b);\n";
    ss << "            fmt.close();\n";
    ss << "            return sb.toString();\n";
    ss << "        }\n";
    ss << "    }\n\n";

    // ── SpoiUpdate ──
    ss << "    // SpoiUpdate — 写操作 Builder\n";
    emitUpdateMethods(ss);

    // ── SpoiQuery ──
    ss << "    // SpoiQuery — 查询 Builder\n";
    emitQueryMethods(ss);
    ss << "}\n";

    return ss.str();
}

int generate_spoi_java(const std::string& output_path, const std::string& meta_path) {
    try {
        auto meta = sp_meta::readMetaFile(meta_path);
        auto types = extractSpoiTypes(meta);
        auto code = generateJavaSpoi(types);

        std::ofstream out(output_path);
        if (!out.is_open()) throw std::runtime_error("Cannot open: " + output_path);
        out << code;
        return 0;
    } catch (std::exception const& e) {
        std::cerr << "SPOI Java generator error: " << e.what() << "\n";
        return 1;
    }
}
