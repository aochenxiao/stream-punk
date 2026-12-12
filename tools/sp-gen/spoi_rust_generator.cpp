/*
    spoi_rust_generator.cpp — Rust SPOI 代码生成器

    方法清单、操作码、比较符统一来自 spoi_builder_table.hpp，
    本文件只保留 Rust 的语法模板。
*/

#include "spoi_generator.hpp"
#include "spoi_builder_table.hpp"
#include <sstream>
#include <iostream>

using namespace spoi_gen;

namespace {

std::string rsOpRef(const char* op) {
    return std::string("op::") + op;
}

void emitUpdateMethods(std::ostream& ss) {
    ss << "impl SpoiUpdate {\n";
    ss << "    pub fn new() -> Self { Self { stream: SpoiStream::new() } }\n\n";

    for (auto& m : kSpoiUpdateRows) {
        if (!(m.langs & L_RUST)) continue;
        const std::string name = m.id;
        const std::string op = rsOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::RawBytes:
                ss << "    pub fn " << name << "(mut self, path: Vec<u32>, value: Vec<u8>) -> Self {\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", path, value));\n";
                ss << "        self\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SetI32:
                ss << "    pub fn " << name << "(self, path: Vec<u32>, value: i32) -> Self {\n";
                ss << "        self.set(path, value.to_le_bytes().to_vec())\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SetU32:
                ss << "    pub fn " << name << "(self, path: Vec<u32>, value: u32) -> Self {\n";
                ss << "        self.set(path, value.to_le_bytes().to_vec())\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SetF64:
                ss << "    pub fn " << name << "(self, path: Vec<u32>, value: f64) -> Self {\n";
                ss << "        self.set(path, value.to_le_bytes().to_vec())\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SetStr:
                ss << "    pub fn " << name << "(self, path: Vec<u32>, value: &str) -> Self {\n";
                ss << "        let mut buf = Vec::new();\n";
                ss << "        write_varint(&mut buf, value.len() as u32);\n";
                ss << "        buf.extend_from_slice(value.as_bytes());\n";
                ss << "        self.set(path, buf)\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SetBool:
                ss << "    pub fn " << name << "(self, path: Vec<u32>, value: bool) -> Self {\n";
                ss << "        self.set(path, vec![value as u8])\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::AddI32:
                ss << "    pub fn " << name << "(mut self, path: Vec<u32>, delta: i32) -> Self {\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", path, delta.to_le_bytes().to_vec()));\n";
                ss << "        self\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::PathOnly:
                ss << "    pub fn " << name << "(mut self, path: Vec<u32>) -> Self {\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", path, vec![]));\n";
                ss << "        self\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::Build:
                ss << "    pub fn " << name << "(self) -> Vec<u8> { self.stream.build() }\n";
                break;
            case SpoiKind::BuildHex:
                ss << "    pub fn " << name << "(self) -> String { self.stream.build_hex() }\n";
                break;
            default:
                break;
        }
    }
    ss << "}\n\n";
}

void emitQueryMethods(std::ostream& ss) {
    ss << "impl SpoiQuery {\n";
    ss << "    pub fn new() -> Self { Self { stream: SpoiStream::new() } }\n\n";

    for (auto& m : kSpoiQueryRows) {
        if (!(m.langs & L_RUST)) continue;
        const std::string name = m.id;
        const std::string op = rsOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::Nav:
                ss << "    pub fn " << name << "(mut self, field: u32) -> Self {\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", vec![field], vec![]));\n";
                ss << "        self\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::FieldCmpRaw:
                ss << "    pub fn " << name << "(mut self, field: u32, cmp_op: u8, value: Vec<u8>) -> Self {\n";
                ss << "        let mut buf = Vec::new();\n";
                ss << "        write_u32(&mut buf, field);\n";
                ss << "        buf.push(cmp_op);\n";
                ss << "        write_varint(&mut buf, value.len() as u32);\n";
                ss << "        buf.extend_from_slice(&value);\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", vec![], buf));\n";
                ss << "        self\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::FilterI32:
                ss << "    pub fn " << name << "(self, field: u32, cmp_op: u8, value: i32) -> Self {\n";
                ss << "        self.filter(field, cmp_op, value.to_le_bytes().to_vec())\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::FilterStr:
                ss << "    pub fn " << name << "(self, field: u32, cmp_op: u8, value: &str) -> Self {\n";
                ss << "        let mut buf = Vec::new();\n";
                ss << "        write_varint(&mut buf, value.len() as u32);\n";
                ss << "        buf.extend_from_slice(value.as_bytes());\n";
                ss << "        self.filter(field, cmp_op, buf)\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SelectFields:
                ss << "    pub fn " << name << "(mut self, fields: &[u32]) -> Self {\n";
                ss << "        let mut buf = Vec::new();\n";
                ss << "        write_u32(&mut buf, fields.len() as u32);\n";
                ss << "        for &f in fields { write_u32(&mut buf, f); }\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", vec![], buf));\n";
                ss << "        self\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::SortFieldBool:
                ss << "    pub fn " << name << "(mut self, field: u32, ascending: bool) -> Self {\n";
                ss << "        let mut buf = Vec::new();\n";
                ss << "        write_u32(&mut buf, field);\n";
                ss << "        buf.push(if ascending { 1 } else { 0 });\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", vec![], buf));\n";
                ss << "        self\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::OpOnly:
                ss << "    pub fn " << name << "(mut self) -> Self {\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", vec![], vec![]));\n";
                ss << "        self\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::U32Arg:
            case SpoiKind::U32ArgDefault0:
            case SpoiKind::U32Field:
                ss << "    pub fn " << name << "(mut self, " << m.arg << ": u32) -> Self {\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", vec![], " << m.arg << ".to_le_bytes().to_vec()));\n";
                ss << "        self\n";
                ss << "    }\n\n";
                break;
            case SpoiKind::Build:
                ss << "    pub fn " << name << "(mut self) -> Vec<u8> {\n";
                ss << "        self.stream.instructions.push(SpoiInstruction::new(" << op << ", vec![], vec![]));\n";
                ss << "        self.stream.build()\n";
                ss << "    }\n";
                break;
            default:
                break;
        }
    }
    ss << "}\n\n";
}

} // namespace

std::string generateRustSpoi(const std::vector<SpoiTypeInfo>& types) {
    std::stringstream ss;

    ss << "// ============================================================\n";
    ss << "// SPOI — StreamPunk Operation Instruction\n";
    ss << "// Rust 查询/更新 Builder（自动生成）\n";
    ss << "// ============================================================\n\n";

    ss << "use std::io::Write;\n\n";

    // ── 操作码常量 ──
    ss << "// 操作码\n";
    ss << "pub mod op {\n";
    spoiEmitOpLines(ss, SpoiDialect::Rust);
    ss << "}\n\n";

    ss << "// 比较运算符\n";
    ss << "pub mod cmp {\n";
    spoiEmitCmpLines(ss, SpoiDialect::Rust);
    ss << "}\n\n";

    ss << "pub const PATH_DEREF: u32 = 0xFFFF;\n\n";

    // ── 类型成员常量 ──
    ss << "// 类型成员索引常量\n";
    for (auto& t : types) {
        ss << "pub mod " << t.className << " {\n";
        for (auto& f : t.fields) {
            ss << "    pub const " << f.name << ": u32 = " << f.index << ";\n";
        }
        ss << "}\n\n";
    }

    // ── Varint 编码 ──
    ss << "// Varint 编码\n";
    ss << "fn write_varint(buf: &mut Vec<u8>, mut v: u32) {\n";
    ss << "    while v >= 0x80 {\n";
    ss << "        buf.push((v as u8 & 0x7F) | 0x80);\n";
    ss << "        v >>= 7;\n";
    ss << "    }\n";
    ss << "    buf.push(v as u8 & 0x7F);\n";
    ss << "}\n\n";
    ss << "fn write_u32(buf: &mut Vec<u8>, v: u32) {\n";
    ss << "    buf.extend_from_slice(&v.to_le_bytes());\n";
    ss << "}\n\n";

    // ── SpoiInstruction ──
    ss << "// SpoiInstruction\n";
    ss << "#[derive(Clone)]\n";
    ss << "pub struct SpoiInstruction {\n";
    ss << "    pub op: u8,\n";
    ss << "    pub path: Vec<u32>,\n";
    ss << "    pub operand: Vec<u8>,\n";
    ss << "}\n\n";
    ss << "impl SpoiInstruction {\n";
    ss << "    pub fn new(op: u8, path: Vec<u32>, operand: Vec<u8>) -> Self {\n";
    ss << "        Self { op, path, operand }\n";
    ss << "    }\n\n";
    ss << "    pub fn serialize(&self) -> Vec<u8> {\n";
    ss << "        let mut buf = Vec::new();\n";
    ss << "        buf.push(self.op);\n";
    ss << "        write_varint(&mut buf, self.path.len() as u32);\n";
    ss << "        for &seg in &self.path { write_u32(&mut buf, seg); }\n";
    ss << "        write_varint(&mut buf, self.operand.len() as u32);\n";
    ss << "        buf.extend_from_slice(&self.operand);\n";
    ss << "        buf\n";
    ss << "    }\n";
    ss << "}\n\n";

    // ── SpoiStream ──
    ss << "// SpoiStream\n";
    ss << "pub struct SpoiStream {\n";
    ss << "    pub instructions: Vec<SpoiInstruction>,\n";
    ss << "}\n\n";
    ss << "impl SpoiStream {\n";
    ss << "    pub fn new() -> Self { Self { instructions: Vec::new() } }\n\n";
    ss << "    pub fn build(&self) -> Vec<u8> {\n";
    ss << "        let mut buf = Vec::new();\n";
    ss << "        write_varint(&mut buf, self.instructions.len() as u32);\n";
    ss << "        for inst in &self.instructions {\n";
    ss << "            buf.extend_from_slice(&inst.serialize());\n";
    ss << "        }\n";
    ss << "        buf\n";
    ss << "    }\n\n";
    ss << "    pub fn build_hex(&self) -> String {\n";
    ss << "        self.build().iter().map(|b| format!(\"{:02x}\", b)).collect()\n";
    ss << "    }\n";
    ss << "}\n\n";

    // ── SpoiUpdate ──
    ss << "// SpoiUpdate — 写操作 Builder\n";
    ss << "pub struct SpoiUpdate {\n";
    ss << "    stream: SpoiStream,\n";
    ss << "}\n\n";
    emitUpdateMethods(ss);

    // ── SpoiQuery ──
    ss << "// SpoiQuery — 查询 Builder\n";
    ss << "pub struct SpoiQuery {\n";
    ss << "    stream: SpoiStream,\n";
    ss << "}\n\n";
    emitQueryMethods(ss);

    return ss.str();
}

int generate_spoi_rust(const std::string& output_path, const std::string& meta_path) {
    try {
        auto meta = sp_meta::readMetaFile(meta_path);
        auto types = extractSpoiTypes(meta);
        auto code = generateRustSpoi(types);

        std::ofstream out(output_path);
        if (!out.is_open()) throw std::runtime_error("Cannot open: " + output_path);
        out << code;
        return 0;
    } catch (std::exception const& e) {
        std::cerr << "SPOI Rust generator error: " << e.what() << "\n";
        return 1;
    }
}
