/*
    spoi_go_generator.cpp — Go SPOI 代码生成器

    方法清单、操作码、比较符统一来自 spoi_builder_table.hpp，
    本文件只保留 Go 的语法模板。

    注意：Go 的 typed setter/filter 目前在 operand 前写入 type_id，
    这是历史实现（与其他语言不一致），本次重构保持原行为不变。
*/

#include "spoi_generator.hpp"
#include "spoi_builder_table.hpp"
#include <sstream>
#include <iostream>

using namespace spoi_gen;

namespace {

std::string goOpRef(const char* op) {
    return "Op" + spoiGoOpSuffix(op);
}

void emitUpdateMethods(std::ostream& ss) {
    ss << "func NewSpoiUpdate() *SpoiUpdate { return &SpoiUpdate{} }\n\n";

    for (auto& m : kSpoiUpdateRows) {
        if (!(m.langs & L_GO)) continue;
        const std::string name = spoiToPascal(m.id);
        const std::string op = goOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::RawBytes:
                ss << "func (su *SpoiUpdate) " << name << "(path []uint32, value []byte) *SpoiUpdate {\n";
                ss << "\tsu.stream.Instructions = append(su.stream.Instructions, SpoiInstruction{Op: " << op << ", Path: path, Operand: value})\n";
                ss << "\treturn su\n";
                ss << "}\n\n";
                break;
            case SpoiKind::SetI32:
                ss << "func (su *SpoiUpdate) " << name << "(path []uint32, value int32) *SpoiUpdate {\n";
                ss << "\tvar buf [4]byte\n";
                ss << "\tbinary.LittleEndian.PutUint32(buf[:], uint32(value))\n";
                ss << "\treturn su.Set(path, buf[:])\n";
                ss << "}\n\n";
                break;
            case SpoiKind::SetU32:
                ss << "func (su *SpoiUpdate) " << name << "(path []uint32, value uint32) *SpoiUpdate {\n";
                ss << "\tvar buf [4]byte\n";
                ss << "\tbinary.LittleEndian.PutUint32(buf[:], value)\n";
                ss << "\treturn su.Set(path, buf[:])\n";
                ss << "}\n\n";
                break;
            case SpoiKind::SetF64:
                ss << "func (su *SpoiUpdate) " << name << "(path []uint32, value float64) *SpoiUpdate {\n";
                ss << "\tvar buf [8]byte\n";
                ss << "\tbinary.LittleEndian.PutUint64(buf[:], math.Float64bits(value))\n";
                ss << "\treturn su.Set(path, buf[:])\n";
                ss << "}\n\n";
                break;
            case SpoiKind::SetStr:
                ss << "func (su *SpoiUpdate) " << name << "(path []uint32, value string) *SpoiUpdate {\n";
                ss << "\tvar buf []byte\n";
                ss << "\twriteU32(&buf, uint32(len(value)))\n";
                ss << "\tbuf = append(buf, []byte(value)...)\n";
                ss << "\treturn su.Set(path, buf)\n";
                ss << "}\n\n";
                break;
            case SpoiKind::SetBool:
                ss << "func (su *SpoiUpdate) " << name << "(path []uint32, value bool) *SpoiUpdate {\n";
                ss << "\tvar buf [1]byte\n";
                ss << "\tif value { buf[0] = 1 } else { buf[0] = 0 }\n";
                ss << "\treturn su.Set(path, buf[:])\n";
                ss << "}\n\n";
                break;
            case SpoiKind::AddI32:
                ss << "func (su *SpoiUpdate) " << name << "(path []uint32, delta int32) *SpoiUpdate {\n";
                ss << "\tvar buf [4]byte\n";
                ss << "\tbinary.LittleEndian.PutUint32(buf[:], uint32(delta))\n";
                ss << "\tsu.stream.Instructions = append(su.stream.Instructions, SpoiInstruction{Op: " << op << ", Path: path, Operand: buf[:]})\n";
                ss << "\treturn su\n";
                ss << "}\n\n";
                break;
            case SpoiKind::PathOnly:
                ss << "func (su *SpoiUpdate) " << name << "(path []uint32) *SpoiUpdate {\n";
                ss << "\tsu.stream.Instructions = append(su.stream.Instructions, SpoiInstruction{Op: " << op << ", Path: path})\n";
                ss << "\treturn su\n";
                ss << "}\n\n";
                break;
            case SpoiKind::Build:
                ss << "func (su *SpoiUpdate) " << name << "() []byte  { return su.stream.Build() }\n";
                break;
            case SpoiKind::BuildHex:
                ss << "func (su *SpoiUpdate) " << name << "() string { return su.stream.BuildHex() }\n\n";
                break;
            default:
                break;
        }
    }
}

void emitQueryMethods(std::ostream& ss) {
    ss << "func NewSpoiQuery() *SpoiQuery { return &SpoiQuery{} }\n\n";

    for (auto& m : kSpoiQueryRows) {
        if (!(m.langs & L_GO)) continue;
        const std::string name = spoiToPascal(m.id);
        const std::string op = goOpRef(m.op);

        switch (m.kind) {
            case SpoiKind::Nav:
                ss << "func (sq *SpoiQuery) " << name << "(field uint32) *SpoiQuery {\n";
                ss << "\tsq.stream.Instructions = append(sq.stream.Instructions, SpoiInstruction{Op: " << op << ", Path: []uint32{field}})\n";
                ss << "\treturn sq\n";
                ss << "}\n\n";
                break;
            case SpoiKind::FieldCmpRaw:
                ss << "func (sq *SpoiQuery) " << name << "(field uint32, cmpOp uint8, value []byte) *SpoiQuery {\n";
                ss << "\tvar buf []byte\n";
                ss << "\twriteU32(&buf, field)\n";
                ss << "\tbuf = append(buf, cmpOp)\n";
                ss << "\twriteVarint(&buf, uint32(len(value)))\n";
                ss << "\tbuf = append(buf, value...)\n";
                ss << "\tsq.stream.Instructions = append(sq.stream.Instructions, SpoiInstruction{Op: " << op << ", Operand: buf})\n";
                ss << "\treturn sq\n";
                ss << "}\n\n";
                break;
            case SpoiKind::FilterI32:
                ss << "func (sq *SpoiQuery) " << name << "(field uint32, cmpOp uint8, value int32) *SpoiQuery {\n";
                ss << "\tvar buf [4]byte\n";
                ss << "\tbinary.LittleEndian.PutUint32(buf[:], uint32(value))\n";
                ss << "\treturn sq.Filter(field, cmpOp, buf[:])\n";
                ss << "}\n\n";
                break;
            case SpoiKind::SelectFields:
                ss << "func (sq *SpoiQuery) " << name << "(fields ...uint32) *SpoiQuery {\n";
                ss << "\tvar buf []byte\n";
                ss << "\twriteU32(&buf, uint32(len(fields)))\n";
                ss << "\tfor _, f := range fields {\n";
                ss << "\t\twriteU32(&buf, f)\n";
                ss << "\t}\n";
                ss << "\tsq.stream.Instructions = append(sq.stream.Instructions, SpoiInstruction{Op: " << op << ", Operand: buf})\n";
                ss << "\treturn sq\n";
                ss << "}\n\n";
                break;
            case SpoiKind::SortFieldBool:
                ss << "func (sq *SpoiQuery) " << name << "(field uint32, ascending bool) *SpoiQuery {\n";
                ss << "\tvar asc uint8 = 0\n";
                ss << "\tif ascending { asc = 1 }\n";
                ss << "\tvar buf []byte\n";
                ss << "\twriteU32(&buf, field)\n";
                ss << "\tbuf = append(buf, asc)\n";
                ss << "\tsq.stream.Instructions = append(sq.stream.Instructions, SpoiInstruction{Op: " << op << ", Operand: buf})\n";
                ss << "\treturn sq\n";
                ss << "}\n\n";
                break;
            case SpoiKind::OpOnly:
                ss << "func (sq *SpoiQuery) " << name << "() *SpoiQuery {\n";
                ss << "\tsq.stream.Instructions = append(sq.stream.Instructions, SpoiInstruction{Op: " << op << "})\n";
                ss << "\treturn sq\n";
                ss << "}\n\n";
                break;
            case SpoiKind::U32Arg:
            case SpoiKind::U32ArgDefault0:
            case SpoiKind::U32Field:
                ss << "func (sq *SpoiQuery) " << name << "(" << m.arg << " uint32) *SpoiQuery {\n";
                ss << "\tvar buf [4]byte\n";
                ss << "\tbinary.LittleEndian.PutUint32(buf[:], " << m.arg << ")\n";
                ss << "\tsq.stream.Instructions = append(sq.stream.Instructions, SpoiInstruction{Op: " << op << ", Operand: buf[:]})\n";
                ss << "\treturn sq\n";
                ss << "}\n\n";
                break;
            case SpoiKind::Build:
                ss << "func (sq *SpoiQuery) " << name << "() []byte {\n";
                ss << "\tsq.stream.Instructions = append(sq.stream.Instructions, SpoiInstruction{Op: " << op << "})\n";
                ss << "\treturn sq.stream.Build()\n";
                ss << "}\n\n";
                break;
            default:
                break;
        }
    }
}

} // namespace

std::string generateGoSpoi(const std::vector<SpoiTypeInfo>& types) {
    std::stringstream ss;

    ss << "// ============================================================\n";
    ss << "// SPOI — StreamPunk Operation Instruction\n";
    ss << "// Go 查询/更新 Builder（自动生成）\n";
    ss << "// ============================================================\n\n";
    ss << "package spoi\n\n";
    ss << "import (\n";
    ss << "\t\"encoding/binary\"\n";
    ss << "\t\"fmt\"\n";
    ss << "\t\"math\"\n";
    ss << ")\n\n";

    // ── 操作码常量 ──
    ss << "// 操作码\n";
    ss << "const (\n";
    spoiEmitOpLines(ss, SpoiDialect::Go);
    ss << ")\n\n";

    ss << "// 比较运算符\n";
    ss << "const (\n";
    spoiEmitCmpLines(ss, SpoiDialect::Go);
    ss << ")\n\n";

    // ── 类型成员常量 ──
    ss << "// 类型成员索引常量\n";
    for (auto& t : types) {
        ss << "// " << t.className << "\n";
        ss << "const (\n";
        for (auto& f : t.fields) {
            ss << "\t" << t.className << "_" << f.name << " uint32 = " << f.index << "\n";
        }
        ss << ")\n\n";
    }

    // ── PathDeref 常量 ──
    ss << "const PathDeref uint32 = 0xFFFF\n\n";

    // ── Varint 编码 ──
    ss << "// Varint 编码\n";
    ss << "func writeVarint(buf *[]byte, v uint32) {\n";
    ss << "\tfor v >= 0x80 {\n";
    ss << "\t\t*buf = append(*buf, byte((v&0x7F)|0x80))\n";
    ss << "\t\tv >>= 7\n";
    ss << "\t}\n";
    ss << "\t*buf = append(*buf, byte(v&0x7F))\n";
    ss << "}\n\n";
    ss << "func writeU32(buf *[]byte, v uint32) {\n";
    ss << "\tvar b [4]byte\n";
    ss << "\tbinary.LittleEndian.PutUint32(b[:], v)\n";
    ss << "\t*buf = append(*buf, b[:]...)\n";
    ss << "}\n\n";

    // ── SpoiInstruction ──
    ss << "// SpoiInstruction\n";
    ss << "type SpoiInstruction struct {\n";
    ss << "\tOp      uint8\n";
    ss << "\tPath    []uint32\n";
    ss << "\tOperand []byte\n";
    ss << "}\n\n";
    ss << "func (si *SpoiInstruction) Serialize() []byte {\n";
    ss << "\tvar buf []byte\n";
    ss << "\tbuf = append(buf, si.Op)\n";
    ss << "\twriteVarint(&buf, uint32(len(si.Path)))\n";
    ss << "\tfor _, seg := range si.Path {\n";
    ss << "\t\twriteU32(&buf, seg)\n";
    ss << "\t}\n";
    ss << "\twriteVarint(&buf, uint32(len(si.Operand)))\n";
    ss << "\tbuf = append(buf, si.Operand...)\n";
    ss << "\treturn buf\n";
    ss << "}\n\n";

    // ── SpoiStream ──
    ss << "// SpoiStream\n";
    ss << "type SpoiStream struct {\n";
    ss << "\tInstructions []SpoiInstruction\n";
    ss << "}\n\n";
    ss << "func (ss *SpoiStream) Build() []byte {\n";
    ss << "\tvar buf []byte\n";
    ss << "\twriteVarint(&buf, uint32(len(ss.Instructions)))\n";
    ss << "\tfor _, inst := range ss.Instructions {\n";
    ss << "\t\tbuf = append(buf, inst.Serialize()...)\n";
    ss << "\t}\n";
    ss << "\treturn buf\n";
    ss << "}\n\n";
    ss << "func (ss *SpoiStream) BuildHex() string {\n";
    ss << "\treturn fmt.Sprintf(\"%x\", ss.Build())\n";
    ss << "}\n\n";

    // ── SpoiUpdate ──
    ss << "// SpoiUpdate — 写操作 Builder\n";
    ss << "type SpoiUpdate struct {\n";
    ss << "\tstream SpoiStream\n";
    ss << "}\n\n";
    emitUpdateMethods(ss);

    // ── SpoiQuery ──
    ss << "// SpoiQuery — 查询 Builder\n";
    ss << "type SpoiQuery struct {\n";
    ss << "\tstream SpoiStream\n";
    ss << "}\n\n";
    emitQueryMethods(ss);

    return ss.str();
}

int generate_spoi_go(const std::string& output_path, const std::string& meta_path) {
    try {
        auto meta = sp_meta::readMetaFile(meta_path);
        auto types = extractSpoiTypes(meta);
        auto code = generateGoSpoi(types);

        std::ofstream out(output_path);
        if (!out.is_open()) throw std::runtime_error("Cannot open: " + output_path);
        out << code;
        return 0;
    } catch (std::exception const& e) {
        std::cerr << "SPOI Go generator error: " << e.what() << "\n";
        return 1;
    }
}
