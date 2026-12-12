/*
    spoi_python_generator.cpp — Python SPOI 代码生成器

    方法清单、操作码、比较符统一来自 spoi_builder_table.hpp，
    本文件只保留 Python 的语法模板。
*/

#include "spoi_generator.hpp"
#include "spoi_builder_table.hpp"
#include <sstream>
#include <iostream>

using namespace spoi_gen;

namespace {

std::string pyMemberConst(const std::string& className, const std::string& fieldName) {
    return className + "_" + fieldName;
}

std::string pyOpRef(const char* op) {
    return std::string("Op.") + op;
}

void emitUpdateMethods(std::ostream& ss) {
    ss << "class SpoiUpdate:\n";
    ss << "    def __init__(self):\n";
    ss << "        self._stream = SpoiStream()\n\n";

    for (auto& m : kSpoiUpdateRows) {
        if (!(m.langs & L_PY)) continue;
        const std::string name = m.id;
        const std::string op = pyOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::RawBytes:
                ss << "    def " << name << "(self, path: List[int], value_bytes: bytes) -> 'SpoiUpdate':\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", path, value_bytes))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::SetI32:
                ss << "    def " << name << "(self, path: List[int], value: int) -> 'SpoiUpdate':\n";
                ss << "        return self.set(path, struct.pack('<i', value))\n\n";
                break;
            case SpoiKind::SetU32:
                ss << "    def " << name << "(self, path: List[int], value: int) -> 'SpoiUpdate':\n";
                ss << "        return self.set(path, struct.pack('<I', value))\n\n";
                break;
            case SpoiKind::SetF64:
                ss << "    def " << name << "(self, path: List[int], value: float) -> 'SpoiUpdate':\n";
                ss << "        return self.set(path, struct.pack('<d', value))\n\n";
                break;
            case SpoiKind::SetStr:
                ss << "    def " << name << "(self, path: List[int], value: str) -> 'SpoiUpdate':\n";
                ss << "        data = value.encode('utf-8')\n";
                ss << "        buf = bytearray()\n";
                ss << "        _write_varint(buf, len(data))\n";
                ss << "        buf.extend(data)\n";
                ss << "        return self.set(path, bytes(buf))\n\n";
                break;
            case SpoiKind::SetBool:
                ss << "    def " << name << "(self, path: List[int], value: bool) -> 'SpoiUpdate':\n";
                ss << "        return self.set(path, b'\\x01' if value else b'\\x00')\n\n";
                break;
            case SpoiKind::AddI32:
                ss << "    def " << name << "(self, path: List[int], delta: int) -> 'SpoiUpdate':\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", path, struct.pack('<i', delta)))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::AddF64:
                ss << "    def " << name << "(self, path: List[int], delta: float) -> 'SpoiUpdate':\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", path, struct.pack('<d', delta)))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::PathOnly:
                ss << "    def " << name << "(self, path: List[int]) -> 'SpoiUpdate':\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", path))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::Build:
                ss << "    def " << name << "(self) -> SpoiStream:\n";
                ss << "        return self._stream\n\n";
                break;
            case SpoiKind::BuildHex:
                ss << "    def " << name << "(self) -> str:\n";
                ss << "        return self._stream.build_hex()\n\n";
                break;
            default:
                break;
        }
    }
}

void emitQueryMethods(std::ostream& ss) {
    ss << "class SpoiQuery:\n";
    ss << "    def __init__(self, root_type: str):\n";
    ss << "        self._stream = SpoiStream()\n";
    ss << "        self._root_type = root_type\n\n";

    for (auto& m : kSpoiQueryRows) {
        if (!(m.langs & L_PY)) continue;
        const std::string name = m.id;
        const std::string op = pyOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::Nav:
                ss << "    def " << name << "(self, field: int) -> 'SpoiQuery':\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", [field]))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::FieldCmpRaw:
                ss << "    def " << name << "(self, field: int, cmp_op: int, value_bytes: bytes) -> 'SpoiQuery':\n";
                ss << "        buf = bytearray()\n";
                ss << "        _write_u32(buf, field)\n";
                ss << "        buf.append(cmp_op)\n";
                ss << "        _write_varint(buf, len(value_bytes))\n";
                ss << "        buf.extend(value_bytes)\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", [], bytes(buf)))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::FilterI32:
                ss << "    def " << name << "(self, field: int, cmp_op: int, value: int) -> 'SpoiQuery':\n";
                ss << "        return self.filter(field, cmp_op, struct.pack('<i', value))\n\n";
                break;
            case SpoiKind::FilterF64:
                ss << "    def " << name << "(self, field: int, cmp_op: int, value: float) -> 'SpoiQuery':\n";
                ss << "        return self.filter(field, cmp_op, struct.pack('<d', value))\n\n";
                break;
            case SpoiKind::FilterStr:
                ss << "    def " << name << "(self, field: int, cmp_op: int, value: str) -> 'SpoiQuery':\n";
                ss << "        data = value.encode('utf-8')\n";
                ss << "        buf = bytearray()\n";
                ss << "        _write_varint(buf, len(data))\n";
                ss << "        buf.extend(data)\n";
                ss << "        return self.filter(field, cmp_op, bytes(buf))\n\n";
                break;
            case SpoiKind::FilterBool:
                ss << "    def " << name << "(self, field: int, cmp_op: int, value: bool) -> 'SpoiQuery':\n";
                ss << "        return self.filter(field, cmp_op, b'\\x01' if value else b'\\x00')\n\n";
                break;
            case SpoiKind::SelectFields:
                ss << "    def " << name << "(self, *fields: int) -> 'SpoiQuery':\n";
                ss << "        buf = bytearray()\n";
                ss << "        _write_u32(buf, len(fields))\n";
                ss << "        for f in fields:\n";
                ss << "            _write_u32(buf, f)\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", [], bytes(buf)))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::SortFieldBool:
                ss << "    def " << name << "(self, field: int, ascending: bool = True) -> 'SpoiQuery':\n";
                ss << "        buf = bytearray()\n";
                ss << "        _write_u32(buf, field)\n";
                ss << "        buf.append(1 if ascending else 0)\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", [], bytes(buf)))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::OpOnly:
                ss << "    def " << name << "(self) -> 'SpoiQuery':\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", []))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::U32Arg:
                ss << "    def " << name << "(self, " << m.arg << ": int) -> 'SpoiQuery':\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", [], struct.pack('<I', " << m.arg << ")))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::U32ArgDefault0:
                ss << "    def " << name << "(self, " << m.arg << ": int = 0) -> 'SpoiQuery':\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", [], struct.pack('<I', " << m.arg << ")))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::U32Field:
                ss << "    def " << name << "(self, " << m.arg << ": int) -> 'SpoiQuery':\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", [], struct.pack('<I', " << m.arg << ")))\n";
                ss << "        return self\n\n";
                break;
            case SpoiKind::Build:
                ss << "    def " << name << "(self) -> SpoiStream:\n";
                ss << "        self._stream.instructions.append(SpoiInstruction(" << op << ", []))\n";
                ss << "        return self._stream\n\n";
                break;
            case SpoiKind::BuildHex:
                ss << "    def " << name << "(self) -> str:\n";
                ss << "        self.build()\n";
                ss << "        return self._stream.build_hex()\n\n";
                break;
            default:
                break;
        }
    }
}

} // namespace

std::string generatePythonSpoi(const std::vector<SpoiTypeInfo>& types) {
    std::stringstream ss;

    ss << "# ============================================================\n";
    ss << "# SPOI — StreamPunk Operation Instruction\n";
    ss << "# Python 查询/更新 Builder（自动生成）\n";
    ss << "# ============================================================\n\n";
    ss << "import struct\n";
    ss << "from typing import List, Optional, Any, Union\n";
    ss << "from io import BytesIO\n\n";

    // ── 操作码常量 ──
    ss << "# ============================================================\n";
    ss << "# 操作码\n";
    ss << "# ============================================================\n\n";
    ss << "class Op:\n";
    spoiEmitOpLines(ss, SpoiDialect::Py);
    ss << "\n";

    // ── 比较运算符 ──
    ss << "# ============================================================\n";
    ss << "# 比较运算符\n";
    ss << "# ============================================================\n\n";
    ss << "class Cmp:\n";
    spoiEmitCmpLines(ss, SpoiDialect::Py);
    ss << "\n";

    // ── 类型成员常量 ──
    ss << "# ============================================================\n";
    ss << "# 类型成员索引常量\n";
    ss << "# ============================================================\n\n";

    for (auto& t : types) {
        ss << "# " << t.className << "\n";
        for (auto& f : t.fields) {
            ss << pyMemberConst(t.className, f.name) << " = " << f.index << "\n";
        }
        ss << "\n";
    }

    // ── Varint 编码 ──
    ss << "# ============================================================\n";
    ss << "# Varint 编码\n";
    ss << "# ============================================================\n\n";
    ss << "def _write_varint(buf: bytearray, v: int) -> None:\n";
    ss << "    while v >= 0x80:\n";
    ss << "        buf.append((v & 0x7F) | 0x80)\n";
    ss << "        v >>= 7\n";
    ss << "    buf.append(v & 0x7F)\n\n";
    ss << "def _write_u32(buf: bytearray, v: int) -> None:\n";
    ss << "    buf.extend(struct.pack('<I', v & 0xFFFFFFFF))\n\n";

    // ── SpoiInstruction 序列化 ──
    ss << "# ============================================================\n";
    ss << "# SpoiInstruction 序列化\n";
    ss << "# ============================================================\n\n";
    ss << "class SpoiInstruction:\n";
    ss << "    def __init__(self, op: int, path: List[int], operand: bytes = b''):\n";
    ss << "        self.op = op\n";
    ss << "        self.path = path\n";
    ss << "        self.operand = operand\n\n";
    ss << "    def serialize(self) -> bytes:\n";
    ss << "        buf = bytearray()\n";
    ss << "        buf.append(self.op)\n";
    ss << "        _write_varint(buf, len(self.path))\n";
    ss << "        for seg in self.path:\n";
    ss << "            _write_u32(buf, seg)\n";
    ss << "        _write_varint(buf, len(self.operand))\n";
    ss << "        buf.extend(self.operand)\n";
    ss << "        return bytes(buf)\n\n";

    // ── SpoiStream 序列化 ──
    ss << "# ============================================================\n";
    ss << "# SpoiStream（指令流）\n";
    ss << "# ============================================================\n\n";
    ss << "class SpoiStream:\n";
    ss << "    def __init__(self):\n";
    ss << "        self.instructions: List[SpoiInstruction] = []\n\n";
    ss << "    def build(self) -> bytes:\n";
    ss << "        buf = bytearray()\n";
    ss << "        _write_varint(buf, len(self.instructions))\n";
    ss << "        for inst in self.instructions:\n";
    ss << "            buf.extend(inst.serialize())\n";
    ss << "        return bytes(buf)\n\n";
    ss << "    def build_hex(self) -> str:\n";
    ss << "        return self.build().hex()\n\n";

    // ── SpoiUpdate 写操作 Builder ──
    ss << "# ============================================================\n";
    ss << "# SpoiUpdate — 写操作 Builder\n";
    ss << "# ============================================================\n\n";
    emitUpdateMethods(ss);

    // ── SpoiQuery 查询 Builder ──
    ss << "# ============================================================\n";
    ss << "# SpoiQuery — 查询 Builder\n";
    ss << "# ============================================================\n\n";
    emitQueryMethods(ss);

    return ss.str();
}

// =============================== 入口函数 ===============================

int generate_spoi_python(const std::string& output_path, const std::string& meta_path) {
    try {
        auto meta = sp_meta::readMetaFile(meta_path);
        auto types = extractSpoiTypes(meta);

        auto code = generatePythonSpoi(types);

        std::ofstream out(output_path);
        if (!out.is_open()) {
            throw std::runtime_error("Cannot open output file: " + output_path);
        }
        out << code;
        out.close();
        return 0;
    } catch (std::exception const& e) {
        std::cerr << "SPOI Python generator error: " << e.what() << "\n";
        return 1;
    }
}
