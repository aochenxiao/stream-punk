/*
    spoi_ts_generator.cpp — TypeScript SPOI 代码生成器

    方法清单、操作码、比较符统一来自 spoi_builder_table.hpp，
    本文件只保留 TypeScript 的语法模板。
*/

#include "spoi_generator.hpp"
#include "spoi_builder_table.hpp"
#include <sstream>
#include <iostream>

using namespace spoi_gen;

namespace {

std::string tsOpRef(const char* op) {
    return std::string("Op.") + op;
}

void emitUpdateMethods(std::ostream& ss) {
    ss << "export class SpoiUpdate {\n";
    ss << "  private _stream = new SpoiStream();\n\n";

    for (auto& m : kSpoiUpdateRows) {
        if (!(m.langs & L_TS)) continue;
        const std::string name = spoiToCamel(m.id);
        const std::string op = tsOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::RawBytes:
                ss << "  " << name << "(path: number[], value: Uint8Array): this {\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", path, value));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::SetI32:
                ss << "  " << name << "(path: number[], value: number): this {\n";
                ss << "    const buf = new Uint8Array(4);\n";
                ss << "    new DataView(buf.buffer).setInt32(0, value, true);\n";
                ss << "    return this.set(path, buf);\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::SetU32:
                ss << "  " << name << "(path: number[], value: number): this {\n";
                ss << "    const buf = new Uint8Array(4);\n";
                ss << "    new DataView(buf.buffer).setUint32(0, value, true);\n";
                ss << "    return this.set(path, buf);\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::SetF64:
                ss << "  " << name << "(path: number[], value: number): this {\n";
                ss << "    const buf = new Uint8Array(8);\n";
                ss << "    new DataView(buf.buffer).setFloat64(0, value, true);\n";
                ss << "    return this.set(path, buf);\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::SetStr:
                ss << "  " << name << "(path: number[], value: string): this {\n";
                ss << "    const enc = new TextEncoder().encode(value);\n";
                ss << "    const buf: number[] = [];\n";
                ss << "    writeVarint(buf, enc.length);\n";
                ss << "    for (const b of enc) buf.push(b);\n";
                ss << "    return this.set(path, new Uint8Array(buf));\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::SetBool:
                ss << "  " << name << "(path: number[], value: boolean): this {\n";
                ss << "    return this.set(path, new Uint8Array([value ? 1 : 0]));\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::AddI32:
                ss << "  " << name << "(path: number[], delta: number): this {\n";
                ss << "    const buf = new Uint8Array(4);\n";
                ss << "    new DataView(buf.buffer).setInt32(0, delta, true);\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", path, buf));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::PathOnly:
                ss << "  " << name << "(path: number[]): this {\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", path));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::Build:
                ss << "  " << name << "(): Uint8Array { return this._stream.build(); }\n";
                break;
            case SpoiKind::BuildHex:
                ss << "  " << name << "(): string { return this._stream.buildHex(); }\n";
                break;
            default:
                break;
        }
    }
    ss << "}\n\n";
}

void emitQueryMethods(std::ostream& ss) {
    ss << "export class SpoiQuery {\n";
    ss << "  private _stream = new SpoiStream();\n\n";

    for (auto& m : kSpoiQueryRows) {
        if (!(m.langs & L_TS)) continue;
        const std::string name = spoiToCamel(m.id);
        const std::string op = tsOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::Nav:
                ss << "  " << name << "(field: number): this {\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", [field]));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::FieldCmpRaw:
                ss << "  " << name << "(field: number, cmpOp: number, value: Uint8Array): this {\n";
                ss << "    const buf: number[] = [];\n";
                ss << "    writeU32(buf, field);\n";
                ss << "    buf.push(cmpOp);\n";
                ss << "    writeVarint(buf, value.length);\n";
                ss << "    for (const b of value) buf.push(b);\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", [], new Uint8Array(buf)));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::FilterI32:
                ss << "  " << name << "(field: number, cmpOp: number, value: number): this {\n";
                ss << "    const buf = new Uint8Array(4);\n";
                ss << "    new DataView(buf.buffer).setInt32(0, value, true);\n";
                ss << "    return this.filter(field, cmpOp, buf);\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::FilterStr:
                ss << "  " << name << "(field: number, cmpOp: number, value: string): this {\n";
                ss << "    const enc = new TextEncoder().encode(value);\n";
                ss << "    const buf: number[] = [];\n";
                ss << "    writeVarint(buf, enc.length);\n";
                ss << "    for (const b of enc) buf.push(b);\n";
                ss << "    return this.filter(field, cmpOp, new Uint8Array(buf));\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::SelectFields:
                ss << "  " << name << "(...fields: number[]): this {\n";
                ss << "    const buf: number[] = [];\n";
                ss << "    writeU32(buf, fields.length);\n";
                ss << "    for (const f of fields) writeU32(buf, f);\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", [], new Uint8Array(buf)));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::SortFieldBool:
                ss << "  " << name << "(field: number, ascending: boolean = true): this {\n";
                ss << "    const buf: number[] = [];\n";
                ss << "    writeU32(buf, field);\n";
                ss << "    buf.push(ascending ? 1 : 0);\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", [], new Uint8Array(buf)));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::OpOnly:
                ss << "  " << name << "(): this {\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", []));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::U32Arg:
                ss << "  " << name << "(" << m.arg << ": number): this {\n";
                ss << "    const buf = new Uint8Array(4);\n";
                ss << "    new DataView(buf.buffer).setUint32(0, " << m.arg << ", true);\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", [], buf));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::U32ArgDefault0:
                ss << "  " << name << "(" << m.arg << ": number = 0): this {\n";
                ss << "    const buf = new Uint8Array(4);\n";
                ss << "    new DataView(buf.buffer).setUint32(0, " << m.arg << ", true);\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", [], buf));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::U32Field:
                ss << "  " << name << "(" << m.arg << ": number): this {\n";
                ss << "    const buf = new Uint8Array(4);\n";
                ss << "    new DataView(buf.buffer).setUint32(0, " << m.arg << ", true);\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", [], buf));\n";
                ss << "    return this;\n";
                ss << "  }\n\n";
                break;
            case SpoiKind::Build:
                ss << "  " << name << "(): Uint8Array {\n";
                ss << "    this._stream.instructions.push(new SpoiInstruction(" << op << ", []));\n";
                ss << "    return this._stream.build();\n";
                ss << "  }\n";
                break;
            default:
                break;
        }
    }
    ss << "}\n\n";
}

} // namespace

std::string generateTypeScriptSpoi(const std::vector<SpoiTypeInfo>& types) {
    std::stringstream ss;

    ss << "// ============================================================\n";
    ss << "// SPOI — StreamPunk Operation Instruction\n";
    ss << "// TypeScript 查询/更新 Builder（自动生成）\n";
    ss << "// ============================================================\n\n";

    // ── 操作码常量 ──
    ss << "// ============================================================\n";
    ss << "// 操作码\n";
    ss << "// ============================================================\n\n";
    ss << "export const Op = {\n";
    spoiEmitOpLines(ss, SpoiDialect::Ts);
    ss << "} as const;\n\n";

    ss << "export const Cmp = {\n";
    spoiEmitCmpLines(ss, SpoiDialect::Ts);
    ss << "} as const;\n\n";
    ss << "export const PATH_DEREF = 0xFFFF;\n\n";

    // ── 类型成员常量 ──
    ss << "// ============================================================\n";
    ss << "// 类型成员索引常量\n";
    ss << "// ============================================================\n\n";
    for (auto& t : types) {
        ss << "// " << t.className << "\n";
        ss << "export const " << t.className << " = {\n";
        for (auto& f : t.fields) {
            ss << "  " << f.name << ": " << f.index << ",\n";
        }
        ss << "} as const;\n\n";
    }

    // ── Varint 编码 ──
    ss << "// ============================================================\n";
    ss << "// Varint 编码\n";
    ss << "// ============================================================\n\n";
    ss << "function writeVarint(buf: number[], v: number): void {\n";
    ss << "  while (v >= 0x80) {\n";
    ss << "    buf.push((v & 0x7F) | 0x80);\n";
    ss << "    v >>>= 7;\n";
    ss << "  }\n";
    ss << "  buf.push(v & 0x7F);\n";
    ss << "}\n\n";
    ss << "function writeU32(buf: number[], v: number): void {\n";
    ss << "  buf.push(v & 0xFF, (v >>> 8) & 0xFF, (v >>> 16) & 0xFF, (v >>> 24) & 0xFF);\n";
    ss << "}\n\n";

    // ── SpoiInstruction ──
    ss << "// ============================================================\n";
    ss << "// SpoiInstruction\n";
    ss << "// ============================================================\n\n";
    ss << "export class SpoiInstruction {\n";
    ss << "  constructor(\n";
    ss << "    public op: number,\n";
    ss << "    public path: number[],\n";
    ss << "    public operand: Uint8Array = new Uint8Array(0)\n";
    ss << "  ) {}\n\n";
    ss << "  serialize(): Uint8Array {\n";
    ss << "    const buf: number[] = [];\n";
    ss << "    buf.push(this.op);\n";
    ss << "    writeVarint(buf, this.path.length);\n";
    ss << "    for (const seg of this.path) writeU32(buf, seg);\n";
    ss << "    writeVarint(buf, this.operand.length);\n";
    ss << "    for (const b of this.operand) buf.push(b);\n";
    ss << "    return new Uint8Array(buf);\n";
    ss << "  }\n";
    ss << "}\n\n";

    // ── SpoiStream ──
    ss << "// ============================================================\n";
    ss << "// SpoiStream\n";
    ss << "// ============================================================\n\n";
    ss << "export class SpoiStream {\n";
    ss << "  instructions: SpoiInstruction[] = [];\n\n";
    ss << "  build(): Uint8Array {\n";
    ss << "    const buf: number[] = [];\n";
    ss << "    writeVarint(buf, this.instructions.length);\n";
    ss << "    for (const inst of this.instructions) {\n";
    ss << "      for (const b of inst.serialize()) buf.push(b);\n";
    ss << "    }\n";
    ss << "    return new Uint8Array(buf);\n";
    ss << "  }\n\n";
    ss << "  buildHex(): string {\n";
    ss << "    return Array.from(this.build()).map(b => b.toString(16).padStart(2, '0')).join('');\n";
    ss << "  }\n";
    ss << "}\n\n";

    // ── SpoiUpdate ──
    ss << "// ============================================================\n";
    ss << "// SpoiUpdate — 写操作 Builder\n";
    ss << "// ============================================================\n\n";
    emitUpdateMethods(ss);

    // ── SpoiQuery ──
    ss << "// ============================================================\n";
    ss << "// SpoiQuery — 查询 Builder\n";
    ss << "// ============================================================\n\n";
    emitQueryMethods(ss);

    return ss.str();
}

int generate_spoi_ts(const std::string& output_path, const std::string& meta_path) {
    try {
        auto meta = sp_meta::readMetaFile(meta_path);
        auto types = extractSpoiTypes(meta);
        auto code = generateTypeScriptSpoi(types);

        std::ofstream out(output_path);
        if (!out.is_open()) throw std::runtime_error("Cannot open: " + output_path);
        out << code;
        return 0;
    } catch (std::exception const& e) {
        std::cerr << "SPOI TS generator error: " << e.what() << "\n";
        return 1;
    }
}
