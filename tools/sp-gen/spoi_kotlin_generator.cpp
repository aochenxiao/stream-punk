/*
    spoi_kotlin_generator.cpp — Kotlin SPOI 代码生成器

    方法清单、操作码、比较符统一来自 spoi_builder_table.hpp，
    本文件只保留 Kotlin 的语法模板。
*/

#include "spoi_generator.hpp"
#include "spoi_builder_table.hpp"
#include <sstream>
#include <iostream>

using namespace spoi_gen;

namespace {

std::string ktOpRef(const char* op) {
    return std::string("Op.") + op;
}

void emitUpdateMethods(std::ostream& ss) {
    ss << "class SpoiUpdate {\n";
    ss << "    private val stream = SpoiStream()\n\n";

    for (auto& m : kSpoiUpdateRows) {
        if (!(m.langs & L_KOTLIN)) continue;
        const std::string name = spoiToCamel(m.id);
        const std::string op = ktOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::RawBytes:
                ss << "    fun " << name << "(path: IntArray, value: ByteArray): SpoiUpdate {\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", path, value))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SetI32:
            case SpoiKind::SetU32:
                ss << "    fun " << name << "(path: IntArray, value: Int): SpoiUpdate {\n";
                ss << "        return set(path, ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(value).array())\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SetF64:
                ss << "    fun " << name << "(path: IntArray, value: Double): SpoiUpdate {\n";
                ss << "        return set(path, ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putDouble(value).array())\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SetStr:
                ss << "    fun " << name << "(path: IntArray, value: String): SpoiUpdate {\n";
                ss << "        val data = value.toByteArray(StandardCharsets.UTF_8)\n";
                ss << "        val buf = ArrayList<Byte>()\n";
                ss << "        writeVarint(buf, data.size)\n";
                ss << "        for (b in data) buf.add(b)\n";
                ss << "        return set(path, ByteArray(buf.size) { buf[it] })\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SetBool:
                ss << "    fun " << name << "(path: IntArray, value: Boolean): SpoiUpdate {\n";
                ss << "        return set(path, byteArrayOf(if (value) 1 else 0))\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::AddI32:
                ss << "    fun " << name << "(path: IntArray, delta: Int): SpoiUpdate {\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", path,\n";
                ss << "            ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(delta).array()))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::PathOnly:
                ss << "    fun " << name << "(path: IntArray): SpoiUpdate {\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", path, ByteArray(0)))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::Build:
                ss << "    fun " << name << "(): ByteArray = stream.build()\n";
                break;
            case SpoiKind::BuildHex:
                ss << "    fun " << name << "(): String = stream.buildHex()\n";
                break;
            default:
                break;
        }
    }
    ss << "}\n\n";
}

void emitQueryMethods(std::ostream& ss) {
    ss << "class SpoiQuery {\n";
    ss << "    private val stream = SpoiStream()\n\n";

    for (auto& m : kSpoiQueryRows) {
        if (!(m.langs & L_KOTLIN)) continue;
        const std::string name = spoiToCamel(m.id);
        const std::string op = ktOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::Nav:
                ss << "    fun " << name << "(field: Int): SpoiQuery {\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", intArrayOf(field), ByteArray(0)))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::FieldCmpRaw:
                ss << "    fun " << name << "(field: Int, cmpOp: Int, value: ByteArray): SpoiQuery {\n";
                ss << "        val buf = ArrayList<Byte>()\n";
                ss << "        writeU32(buf, field)\n";
                ss << "        buf.add(cmpOp.toByte())\n";
                ss << "        writeVarint(buf, value.size)\n";
                ss << "        for (b in value) buf.add(b)\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", IntArray(0),\n";
                ss << "            ByteArray(buf.size) { buf[it] }))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::FilterI32:
                ss << "    fun " << name << "(field: Int, cmpOp: Int, value: Int): SpoiQuery {\n";
                ss << "        return filter(field, cmpOp,\n";
                ss << "            ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(value).array())\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::FilterStr:
                ss << "    fun " << name << "(field: Int, cmpOp: Int, value: String): SpoiQuery {\n";
                ss << "        val data = value.toByteArray(StandardCharsets.UTF_8)\n";
                ss << "        val buf = ArrayList<Byte>()\n";
                ss << "        writeVarint(buf, data.size)\n";
                ss << "        for (b in data) buf.add(b)\n";
                ss << "        return filter(field, cmpOp, ByteArray(buf.size) { buf[it] })\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SelectFields:
                ss << "    fun " << name << "(vararg fields: Int): SpoiQuery {\n";
                ss << "        val buf = ArrayList<Byte>()\n";
                ss << "        writeU32(buf, fields.size)\n";
                ss << "        for (f in fields) writeU32(buf, f)\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", IntArray(0),\n";
                ss << "            ByteArray(buf.size) { buf[it] }))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SortFieldBool:
                ss << "    fun " << name << "(field: Int, ascending: Boolean = true): SpoiQuery {\n";
                ss << "        val buf = ArrayList<Byte>()\n";
                ss << "        writeU32(buf, field)\n";
                ss << "        buf.add((if (ascending) 1 else 0).toByte())\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", IntArray(0),\n";
                ss << "            ByteArray(buf.size) { buf[it] }))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::OpOnly:
                ss << "    fun " << name << "(): SpoiQuery {\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", IntArray(0), ByteArray(0)))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::U32Arg:
            case SpoiKind::U32Field:
                ss << "    fun " << name << "(" << m.arg << ": Int): SpoiQuery {\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", IntArray(0),\n";
                ss << "            ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(" << m.arg << ").array()))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::U32ArgDefault0:
                ss << "    fun " << name << "(" << m.arg << ": Int = 0): SpoiQuery {\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", IntArray(0),\n";
                ss << "            ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(" << m.arg << ").array()))\n";
                ss << "        return this\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::Build:
                ss << "    fun " << name << "(): ByteArray {\n";
                ss << "        stream.instructions.add(SpoiInstruction(" << op << ", IntArray(0), ByteArray(0)))\n";
                ss << "        return stream.build()\n";
                ss << "    }\n";
                break;
            default:
                break;
        }
    }
    ss << "}\n";
}

} // namespace

std::string generateKotlinSpoi(const std::vector<SpoiTypeInfo>& types) {
    std::stringstream ss;

    ss << "// ============================================================\n";
    ss << "// SPOI — StreamPunk Operation Instruction\n";
    ss << "// Kotlin 查询/更新 Builder（自动生成）\n";
    ss << "// ============================================================\n\n";

    ss << "import java.nio.ByteBuffer\n";
    ss << "import java.nio.ByteOrder\n";
    ss << "import java.nio.charset.StandardCharsets\n\n";

    // ── 操作码常量 ──
    ss << "// 操作码\n";
    ss << "object Op {\n";
    spoiEmitOpLines(ss, SpoiDialect::Kotlin);
    ss << "}\n\n";

    // ── 比较运算符 ──
    ss << "// 比较运算符\n";
    ss << "object Cmp {\n";
    spoiEmitCmpLines(ss, SpoiDialect::Kotlin);
    ss << "}\n\n";

    ss << "const val PATH_DEREF = 0xFFFF\n\n";

    // ── 类型成员常量 ──
    ss << "// 类型成员索引常量\n";
    for (auto& t : types) {
        ss << "// " << t.className << "\n";
        for (auto& f : t.fields) {
            ss << "const val " << t.className << "_" << f.name << " = " << f.index << "\n";
        }
        ss << "\n";
    }

    // ── Varint 编码 ──
    ss << "// Varint 编码\n";
    ss << "fun writeVarint(buf: ArrayList<Byte>, v: Int) {\n";
    ss << "    var value = v\n";
    ss << "    while (value >= 0x80) {\n";
    ss << "        buf.add(((value and 0x7F) or 0x80).toByte())\n";
    ss << "        value = value ushr 7\n";
    ss << "    }\n";
    ss << "    buf.add((value and 0x7F).toByte())\n";
    ss << "}\n\n";
    ss << "fun writeU32(buf: ArrayList<Byte>, v: Int) {\n";
    ss << "    buf.add((v and 0xFF).toByte())\n";
    ss << "    buf.add(((v ushr 8) and 0xFF).toByte())\n";
    ss << "    buf.add(((v ushr 16) and 0xFF).toByte())\n";
    ss << "    buf.add(((v ushr 24) and 0xFF).toByte())\n";
    ss << "}\n\n";

    // ── SpoiInstruction ──
    ss << "// SpoiInstruction\n";
    ss << "class SpoiInstruction(\n";
    ss << "    val op: Int,\n";
    ss << "    val path: IntArray,\n";
    ss << "    val operand: ByteArray = ByteArray(0)\n";
    ss << ") {\n";
    ss << "    fun serialize(): ByteArray {\n";
    ss << "        val buf = ArrayList<Byte>()\n";
    ss << "        buf.add(op.toByte())\n";
    ss << "        writeVarint(buf, path.size)\n";
    ss << "        for (seg in path) writeU32(buf, seg)\n";
    ss << "        writeVarint(buf, operand.size)\n";
    ss << "        for (b in operand) buf.add(b)\n";
    ss << "        return ByteArray(buf.size) { buf[it] }\n";
    ss << "    }\n";
    ss << "}\n\n";

    // ── SpoiStream ──
    ss << "// SpoiStream\n";
    ss << "class SpoiStream {\n";
    ss << "    val instructions = ArrayList<SpoiInstruction>()\n\n";
    ss << "    fun build(): ByteArray {\n";
    ss << "        val buf = ArrayList<Byte>()\n";
    ss << "        writeVarint(buf, instructions.size)\n";
    ss << "        for (inst in instructions) {\n";
    ss << "            for (b in inst.serialize()) buf.add(b)\n";
    ss << "        }\n";
    ss << "        return ByteArray(buf.size) { buf[it] }\n";
    ss << "    }\n\n";
    ss << "    fun buildHex(): String {\n";
    ss << "        return build().joinToString(\"\") { \"%02x\".format(it) }\n";
    ss << "    }\n";
    ss << "}\n\n";

    // ── SpoiUpdate ──
    ss << "// SpoiUpdate — 写操作 Builder\n";
    emitUpdateMethods(ss);

    // ── SpoiQuery ──
    ss << "// SpoiQuery — 查询 Builder\n";
    emitQueryMethods(ss);

    return ss.str();
}

int generate_spoi_kotlin(const std::string& output_path, const std::string& meta_path) {
    try {
        auto meta = sp_meta::readMetaFile(meta_path);
        auto types = extractSpoiTypes(meta);
        auto code = generateKotlinSpoi(types);

        std::ofstream out(output_path);
        if (!out.is_open()) throw std::runtime_error("Cannot open: " + output_path);
        out << code;
        return 0;
    } catch (std::exception const& e) {
        std::cerr << "SPOI Kotlin generator error: " << e.what() << "\n";
        return 1;
    }
}
