#pragma once
/*
    spoi_accessor_table.hpp — SPOI Accessor 生成器的类型事实来源

    之前 7 种语言的 Accessor 生成器各自手写一份：
      - TypeId 常量表（取值必须与 C++ E_type 一致）
      - spTypeName -> 目标语言类型名的映射
      - 一批从未被调用的 TypeIdConst 辅助函数
    这几份内容已经出现漂移（Python/Java/Kotlin 没有 ch* 常量，其余语言有）。

    现在集中到本文件：
      - kAccessorBaseTypes / kAccessorCharTypes / kAccessorCustomType：类型清单
      - spoiAccessorHasChars / HasCustom：哪些方言声明 char / custom 常量
      - spoiEmitAccessorTypeIds：按方言输出 TypeId 常量块
      - spoiAccessorTypeName：按方言做类型名映射

    各语言生成器仍保留自己的反序列化与字段访问语法（Java 装箱、Kotlin 可空、
    Go type switch、Rust downcast 等语义差异无法用同一段模板表达）。
*/
#include "spoi_generator.hpp"
#include "spoi_builder_table.hpp"   // 复用 SpoiDialect

#include <cctype>
#include <iomanip>
#include <ostream>
#include <string>

namespace spoi_gen {

// =============================== 类型清单 ===============================

struct SpoiAccessorTypeRow {
    const char* name;   // 规范小写名
    uint32_t id;        // 对应 C++ E_type 枚举值
};

inline constexpr SpoiAccessorTypeRow kAccessorBaseTypes[] = {
    {"u8",     static_cast<uint32_t>(sp::E_type::u8)},
    {"u16",    static_cast<uint32_t>(sp::E_type::u16)},
    {"u32",    static_cast<uint32_t>(sp::E_type::u32)},
    {"u64",    static_cast<uint32_t>(sp::E_type::u64)},
    {"i8",     static_cast<uint32_t>(sp::E_type::i8)},
    {"i16",    static_cast<uint32_t>(sp::E_type::i16)},
    {"i32",    static_cast<uint32_t>(sp::E_type::i32)},
    {"i64",    static_cast<uint32_t>(sp::E_type::i64)},
    {"f32",    static_cast<uint32_t>(sp::E_type::f32)},
    {"f64",    static_cast<uint32_t>(sp::E_type::f64)},
    {"string", static_cast<uint32_t>(sp::E_type::string)},
    {"bool",   static_cast<uint32_t>(sp::E_type::bl)},
};

inline constexpr SpoiAccessorTypeRow kAccessorCharTypes[] = {
    {"ch",   static_cast<uint32_t>(sp::E_type::ch)},
    {"ch8",  static_cast<uint32_t>(sp::E_type::ch8)},
    {"ch16", static_cast<uint32_t>(sp::E_type::ch16)},
    {"ch32", static_cast<uint32_t>(sp::E_type::ch32)},
};

inline constexpr SpoiAccessorTypeRow kAccessorCustomType = {
    "custom", static_cast<uint32_t>(sp::E_type::e_unknowType)};

// 哪些方言声明 ch* / custom 常量
inline constexpr bool spoiAccessorHasChars(SpoiDialect d) {
    return d == SpoiDialect::Ts || d == SpoiDialect::Js
        || d == SpoiDialect::Go || d == SpoiDialect::Rust;
}
inline constexpr bool spoiAccessorHasCustom(SpoiDialect d) {
    return d == SpoiDialect::Py || d == SpoiDialect::Ts;
}

// =============================== 命名转换 ===============================

inline std::string spoiUpperName(const std::string& s) {
    std::string r = s;
    for (auto& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

// u8 -> U8, ch16 -> Ch16, string -> String
inline std::string spoiPascalName(const std::string& s) {
    std::string r = s;
    if (r.empty()) return r;
    r[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(r[0])));
    return r;
}

// =============================== TypeId 常量块 ===============================

inline void spoiEmitAccessorTypeIds(std::ostream& os, SpoiDialect d) {
    auto emit = [&](const SpoiAccessorTypeRow& row) {
        const std::string upper = spoiUpperName(row.name);
        const unsigned value = static_cast<unsigned>(row.id);
        switch (d) {
            case SpoiDialect::Py:
                os << "    " << std::left << std::setw(12) << (upper + ": int")
                   << "= " << value << "\n";
                break;
            case SpoiDialect::Ts:
            case SpoiDialect::Js:
                os << "    " << std::left << std::setw(8) << (upper + ":")
                   << value << ",\n";
                break;
            case SpoiDialect::Go:
                os << "\t" << std::left << std::setw(13) << ("TypeId" + spoiPascalName(row.name))
                   << "uint32 = " << value << "\n";
                break;
            case SpoiDialect::Java:
                os << "    public static final long " << std::left << std::setw(7) << upper
                   << "= " << value << "L;\n";
                break;
            case SpoiDialect::Kotlin:
                os << "    const val " << std::left << std::setw(13) << (upper + ": Long")
                   << "= " << value << "L\n";
                break;
            case SpoiDialect::Rust:
                os << "pub const TYPE_ID_" << upper << ": u32 = " << value << ";\n";
                break;
        }
    };

    // 各语言历史输出顺序不同，这里逐方言保持原顺序，避免生成物出现无意义 diff。
    auto emitBase = [&](size_t begin, size_t end) {
        for (size_t i = begin; i < end; ++i) emit(kAccessorBaseTypes[i]);
    };
    constexpr size_t baseCount = sizeof(kAccessorBaseTypes) / sizeof(kAccessorBaseTypes[0]);

    switch (d) {
        case SpoiDialect::Ts:
        case SpoiDialect::Js:
            emitBase(0, 10);                              // u8..f64
            for (auto& row : kAccessorCharTypes) emit(row);
            emitBase(10, baseCount);                      // string, bool
            if (spoiAccessorHasCustom(d)) emit(kAccessorCustomType);
            break;
        case SpoiDialect::Rust:
            emitBase(0, 10);
            for (auto& row : kAccessorCharTypes) emit(row);
            emitBase(10, baseCount);
            break;
        case SpoiDialect::Go:
            emitBase(0, baseCount);
            for (auto& row : kAccessorCharTypes) emit(row);
            break;
        case SpoiDialect::Py:
            emitBase(0, baseCount);
            emit(kAccessorCustomType);
            break;
        case SpoiDialect::Java:
        case SpoiDialect::Kotlin:
            emitBase(0, baseCount);
            break;
    }
}

// =============================== 类型名映射 ===============================

struct SpoiAccessorTypeNaming {
    const char* canonical;
    const char* py;
    const char* ts;
    const char* js;
    const char* go;
    const char* java;
    const char* kotlin;
    const char* rust;
};

inline constexpr SpoiAccessorTypeNaming kAccessorTypeNaming[] = {
    {"u8",     "int",   "number",  "{number}",  "uint8",       "int",     "Int",     "u8"},
    {"u16",    "int",   "number",  "{number}",  "uint16",      "int",     "Int",     "u16"},
    {"u32",    "int",   "number",  "{number}",  "uint32",      "long",    "Long",    "u32"},
    {"u64",    "int",   "bigint",  "{bigint}",  "uint64",      "long",    "Long",    "u64"},
    {"i8",     "int",   "number",  "{number}",  "int8",        "byte",    "Byte",    "i8"},
    {"i16",    "int",   "number",  "{number}",  "int16",       "short",   "Short",   "i16"},
    {"i32",    "int",   "number",  "{number}",  "int32",       "int",     "Int",     "i32"},
    {"i64",    "int",   "bigint",  "{bigint}",  "int64",       "long",    "Long",    "i64"},
    {"f32",    "float", "number",  "{number}",  "float32",     "float",   "Float",   "f32"},
    {"f64",    "float", "number",  "{number}",  "float64",     "double",  "Double",  "f64"},
    {"ch",     "Any",   "number",  "{number}",  "uint8",       "Object",  "Int",     "u8"},
    {"ch8",    "Any",   "number",  "{number}",  "uint8",       "Object",  "Int",     "u8"},
    {"ch16",   "Any",   "number",  "{number}",  "uint16",      "Object",  "Int",     "u16"},
    {"ch32",   "Any",   "number",  "{number}",  "uint32",      "Object",  "Long",    "u32"},
    {"string", "str",   "string",  "{string}",  "string",      "String",  "String",  "String"},
    {"bool",   "bool",  "boolean", "{boolean}", "bool",        "boolean", "Boolean", "bool"},
    {"custom", "Any",   "any",     "{*}",       "interface{}", "Object",  "Any",     "Box<dyn Any>"},
};

inline const char* spoiAccessorTypeName(SpoiDialect d, const std::string& name) {
    const SpoiAccessorTypeNaming* found = &kAccessorTypeNaming[
        sizeof(kAccessorTypeNaming) / sizeof(kAccessorTypeNaming[0]) - 1]; // 默认 custom
    for (auto& row : kAccessorTypeNaming) {
        if (name == row.canonical) { found = &row; break; }
    }
    switch (d) {
        case SpoiDialect::Py:     return found->py;
        case SpoiDialect::Ts:     return found->ts;
        case SpoiDialect::Js:     return found->js;
        case SpoiDialect::Go:     return found->go;
        case SpoiDialect::Java:   return found->java;
        case SpoiDialect::Kotlin: return found->kotlin;
        case SpoiDialect::Rust:   return found->rust;
    }
    return found->ts;
}

} // namespace spoi_gen
