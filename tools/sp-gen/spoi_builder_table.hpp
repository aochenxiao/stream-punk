#pragma once
/*
    spoi_builder_table.hpp — SPOI Builder 生成器的单一事实来源

    以前每种语言各抄一份 Builder：操作码 30 行、比较符 6 行、方法 25~30 个，
    改一个操作要改 7 个文件，而且已经出现了漂移（例如 Go 的 typed setter
    额外写了 type_id 前缀，其他语言没有）。

    现在把「有哪些操作码 / 有哪些方法 / 每个方法属于哪种参数形态」集中到本文件，
    各语言生成器只负责提供自己的语法模板。新增一个方法只需要在这里加一行；
    新增一种参数形态才需要动各语言的 switch 分支。

    约定：
      - id 使用 snake_case，各语言自行转成 lowerCamel / PascalCase。
      - langs 位掩码记录该方法当前在哪些语言里存在，用于保持现有 API 不变。
      - op 为 "" 表示该方法是复合操作（如 build），由各语言自行拼接。
*/
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <iomanip>
#include <ostream>
#include <string>

namespace spoi_gen {

// =============================== 操作码 ===============================

struct SpoiOpRow { const char* name; uint8_t code; };

inline constexpr SpoiOpRow kSpoiOpRows[] = {
    {"SET",       0x04},
    {"ADD",       0x05},
    {"APPEND",    0x06},
    {"REMOVE",    0x07},
    {"INSERT",    0x08},
    {"REPLACE",   0x09},
    {"RESET",     0x0A},
    {"SETNULL",   0x0B},
    {"FILTER",    0x0C},
    {"SELECT",    0x0D},
    {"SORT",      0x0E},
    {"REVERSE",   0x0F},
    {"TAKE",      0x10},
    {"DROP",      0x11},
    {"TAKEWHILE", 0x12},
    {"DROPWHILE", 0x13},
    {"DISTINCT",  0x14},
    {"COUNT",     0x15},
    {"ANY",       0x16},
    {"ALL",       0x17},
    {"FIND",      0x18},
    {"KEYS",      0x19},
    {"VALUES",    0x1A},
    {"JOIN",      0x1B},
    {"ENUMERATE", 0x1C},
    {"CHUNK",     0x1D},
    {"SLIDE",     0x1E},
    {"STRIDE",    0x1F},
    {"ADJACENT",  0x20},
    {"EXEC",      0x21},
};
inline constexpr int kSpoiOpCount =
    static_cast<int>(sizeof(kSpoiOpRows) / sizeof(kSpoiOpRows[0]));

// =============================== 比较运算符 ===============================

struct SpoiCmpRow { const char* name; uint8_t code; };

inline constexpr SpoiCmpRow kSpoiCmpRows[] = {
    {"EQ", 0}, {"NE", 1}, {"LT", 2}, {"GT", 3}, {"LE", 4}, {"GE", 5},
};
inline constexpr int kSpoiCmpCount =
    static_cast<int>(sizeof(kSpoiCmpRows) / sizeof(kSpoiCmpRows[0]));

// =============================== 语言与参数形态 ===============================

enum class SpoiDialect { Ts, Js, Py, Go, Rust, Java, Kotlin };

enum SpoiLangBit : unsigned {
    L_TS     = 1u << 0,
    L_JS     = 1u << 1,
    L_PY     = 1u << 2,
    L_GO     = 1u << 3,
    L_RUST   = 1u << 4,
    L_JAVA   = 1u << 5,
    L_KOTLIN = 1u << 6,
};
inline constexpr unsigned L_ALL = 0x7Fu;

enum class SpoiKind {
    // 写操作
    RawBytes,       // (path, bytes) -> 直接作为 operand
    SetI32,         // (path, value: i32)
    SetU32,         // (path, value: u32)
    SetF64,         // (path, value: f64)
    SetStr,         // (path, value: str) 变长编码
    SetBool,        // (path, value: bool)
    AddI32,         // (path, delta: i32) 直接 ADD
    AddF64,         // (path, delta: f64) 直接 ADD
    PathOnly,       // (path) 无 operand
    Build,          // 终结并返回字节
    BuildHex,       // 终结并返回十六进制字符串

    // 查询
    Nav,            // (field) -> FILTER，path 即字段
    FieldCmpRaw,    // (field, cmp, bytes)
    FilterI32,      // (field, cmp, value: i32)
    FilterF64,      // (field, cmp, value: f64)
    FilterStr,      // (field, cmp, value: str)
    FilterBool,     // (field, cmp, value: bool)
    SelectFields,   // (...fields) -> 数量 + 字段
    SortFieldBool,  // (field, ascending)
    OpOnly,         // 无参数操作
    U32Arg,         // 一个 u32 参数（无默认值）
    U32ArgDefault0, // 一个 u32 参数，默认 0
    U32Field,       // 一个 u32 字段参数（无默认值）
};

struct SpoiMethodRow {
    const char* id;      // snake_case 规范名
    const char* op;      // 操作码名；"" 表示复合方法
    SpoiKind kind;
    unsigned langs;      // 该语言是否存在此方法
    const char* arg;     // 参数名（typed / U32 形态使用）
};

// 写操作 Builder 方法（顺序即生成顺序）
inline constexpr SpoiMethodRow kSpoiUpdateRows[] = {
    {"set",      "SET",     SpoiKind::RawBytes, L_ALL, "value"},
    {"set_i32",  "SET",     SpoiKind::SetI32,   L_ALL, "value"},
    {"set_u32",  "SET",     SpoiKind::SetU32,   L_ALL, "value"},
    {"set_f64",  "SET",     SpoiKind::SetF64,   L_ALL, "value"},
    {"set_str",  "SET",     SpoiKind::SetStr,   L_ALL, "value"},
    {"set_bool", "SET",     SpoiKind::SetBool,  L_ALL, "value"},
    {"add_i32",  "ADD",     SpoiKind::AddI32,   L_ALL, "delta"},
    {"add_f64",  "ADD",     SpoiKind::AddF64,   L_PY,  "delta"},
    {"add",      "ADD",     SpoiKind::RawBytes, L_ALL, "value"},
    {"append",   "APPEND",  SpoiKind::RawBytes, L_ALL, "value"},
    {"remove",   "REMOVE",  SpoiKind::RawBytes, L_ALL, "value"},
    {"insert",   "INSERT",  SpoiKind::RawBytes, L_ALL, "value"},
    {"replace",  "REPLACE", SpoiKind::RawBytes, L_ALL, "value"},
    {"reset",    "RESET",   SpoiKind::PathOnly, L_ALL, ""},
    {"setnull",  "SETNULL", SpoiKind::PathOnly, L_ALL, ""},
    {"build",    "",        SpoiKind::Build,    L_ALL, ""},
    {"build_hex","",        SpoiKind::BuildHex, L_ALL, ""},
};

// 查询 Builder 方法（顺序即生成顺序）
inline constexpr SpoiMethodRow kSpoiQueryRows[] = {
    {"nav",       "FILTER",     SpoiKind::Nav,           L_ALL, "field"},
    {"filter",    "FILTER",     SpoiKind::FieldCmpRaw,   L_ALL, "value"},
    {"filter_i32","FILTER",     SpoiKind::FilterI32,     L_ALL, "value"},
    {"filter_f64","FILTER",     SpoiKind::FilterF64,     L_PY,  "value"},
    {"filter_str","FILTER",     SpoiKind::FilterStr,     L_ALL & ~L_GO, "value"},
    {"filter_bool","FILTER",    SpoiKind::FilterBool,    L_PY,  "value"},
    {"select",    "SELECT",     SpoiKind::SelectFields,  L_ALL, ""},
    {"sort",      "SORT",       SpoiKind::SortFieldBool, L_ALL, ""},
    {"reverse",   "REVERSE",    SpoiKind::OpOnly,        L_ALL, ""},
    {"take",      "TAKE",       SpoiKind::U32Arg,        L_ALL, "count"},
    {"drop",      "DROP",       SpoiKind::U32Arg,        L_ALL, "count"},
    {"distinct",  "DISTINCT",   SpoiKind::OpOnly,        L_ALL, ""},
    {"count",     "COUNT",      SpoiKind::OpOnly,        L_ALL, ""},
    {"takewhile", "TAKEWHILE",  SpoiKind::FieldCmpRaw,   L_ALL, "value"},
    {"dropwhile", "DROPWHILE",  SpoiKind::FieldCmpRaw,   L_ALL, "value"},
    {"any",       "ANY",        SpoiKind::FieldCmpRaw,   L_ALL, "value"},
    {"all",       "ALL",        SpoiKind::FieldCmpRaw,   L_ALL, "value"},
    {"find",      "FIND",       SpoiKind::FieldCmpRaw,   L_ALL, "value"},
    {"keys",      "KEYS",       SpoiKind::OpOnly,        L_ALL, ""},
    {"values",    "VALUES",     SpoiKind::OpOnly,        L_ALL, ""},
    {"join",      "JOIN",       SpoiKind::U32Field,      L_ALL, "field"},
    {"enumerate", "ENUMERATE",  SpoiKind::U32ArgDefault0,L_ALL, "start"},
    {"chunk",     "CHUNK",      SpoiKind::U32Arg,        L_ALL, "size"},
    {"slide",     "SLIDE",      SpoiKind::U32Arg,        L_ALL, "size"},
    {"stride",    "STRIDE",     SpoiKind::U32Arg,        L_ALL, "step"},
    {"adjacent",  "ADJACENT",   SpoiKind::U32Arg,        L_ALL, "n"},
    {"build",     "EXEC",       SpoiKind::Build,         L_ALL, ""},
    {"build_hex", "EXEC",       SpoiKind::BuildHex,      L_PY,  ""},
};

// =============================== 命名转换 ===============================

// snake_case -> lowerCamelCase
inline std::string spoiToCamel(const std::string& s) {
    std::string r;
    bool upperNext = false;
    for (char c : s) {
        if (c == '_') { upperNext = true; continue; }
        r.push_back(upperNext ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c);
        upperNext = false;
    }
    return r;
}

// snake_case -> PascalCase
inline std::string spoiToPascal(const std::string& s) {
    std::string r = spoiToCamel(s);
    if (!r.empty()) r[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(r[0])));
    return r;
}

// 操作码名 -> Go 导出常量后缀（OpSet / OpSetNull / OpTakeWhile）
inline std::string spoiGoOpSuffix(const char* upper) {
    std::string s(upper);
    if (s == "SETNULL")   return "SetNull";
    if (s == "TAKEWHILE") return "TakeWhile";
    if (s == "DROPWHILE") return "DropWhile";
    if (!s.empty()) {
        s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
        for (size_t i = 1; i < s.size(); ++i)
            s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
    }
    return s;
}

// =============================== 常量块输出（7 种方言） ===============================

inline void spoiEmitOpLines(std::ostream& os, SpoiDialect d) {
    char hex[8];
    for (auto& op : kSpoiOpRows) {
        std::snprintf(hex, sizeof(hex), "0x%02X", static_cast<unsigned>(op.code));
        switch (d) {
            case SpoiDialect::Ts:
            case SpoiDialect::Js:
                os << "  " << std::left << std::setw(10) << (std::string(op.name) + ":")
                   << " " << hex << ",\n";
                break;
            case SpoiDialect::Py:
                os << "    " << std::left << std::setw(10) << op.name << "= " << hex << "\n";
                break;
            case SpoiDialect::Go:
                os << "\t" << std::left << std::setw(12) << ("Op" + spoiGoOpSuffix(op.name))
                   << "uint8 = " << hex << "\n";
                break;
            case SpoiDialect::Rust:
                os << "    pub const " << std::left << std::setw(11) << (std::string(op.name) + ":")
                   << "u8 = " << hex << ";\n";
                break;
            case SpoiDialect::Java:
                os << "    public static final int " << std::left << std::setw(10) << op.name
                   << "= " << hex << ";\n";
                break;
            case SpoiDialect::Kotlin:
                os << "    const val " << std::left << std::setw(10) << op.name
                   << "= " << hex << "\n";
                break;
        }
    }
}

inline void spoiEmitCmpLines(std::ostream& os, SpoiDialect d) {
    if (d == SpoiDialect::Ts || d == SpoiDialect::Js) {
        os << "  ";
        bool first = true;
        for (auto& c : kSpoiCmpRows) {
            if (!first) os << ", ";
            os << c.name << ": " << static_cast<unsigned>(c.code);
            first = false;
        }
        os << ",\n";
        return;
    }
    for (auto& c : kSpoiCmpRows) {
        switch (d) {
            case SpoiDialect::Py:
                os << "    " << c.name << " = " << static_cast<unsigned>(c.code) << "\n";
                break;
            case SpoiDialect::Go:
                os << "\tCmp" << std::left << std::setw(3) << c.name
                   << "uint8 = " << static_cast<unsigned>(c.code) << "\n";
                break;
            case SpoiDialect::Rust:
                os << "    pub const " << c.name << ": u8 = " << static_cast<unsigned>(c.code) << ";\n";
                break;
            case SpoiDialect::Java:
                os << "    public static final int " << c.name << " = " << static_cast<unsigned>(c.code) << ";\n";
                break;
            case SpoiDialect::Kotlin:
                os << "    const val " << c.name << " = " << static_cast<unsigned>(c.code) << "\n";
                break;
            default:
                break;
        }
    }
}

} // namespace spoi_gen
