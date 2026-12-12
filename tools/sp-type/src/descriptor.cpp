// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-50 / B1：C++ 类型字面 -> sp-migrate 存档 desc 的唯一实现
//
// 词汇表、R1–R5 反查规则见 descriptor.hpp 与 T-50 任务书 §2。
// 这里刻意不复制 sp-migrate 的存档格式：导出走 buildArchive/archiveToBytes，
// 落盘走 sp-type 既有的 atomic_write_file(ExactBytes)。

#include "sp_type/descriptor.hpp"

#include "sp_type/io_util.hpp"

#include "sp_migrate/sp_migrate.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string_view>
#include <utility>

namespace sp_type {
namespace {

std::string trim(std::string const& s) {
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\n' || s[b] == '\r')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\n' || s[e - 1] == '\r')) --e;
    return s.substr(b, e - b);
}

// 去掉全部空白：容器/别名匹配前统一规范化（"std::vector< sp::i32 >"）。
std::string strip_ws(std::string const& s) {
    std::string r;
    r.reserve(s.size());
    for (char c : s) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        r.push_back(c);
    }
    return r;
}

bool is_ident_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == ':';
}

// R4：含 const 关键字（作为独立标识符）、引用或指针都视为不可安全解析。
bool has_unparsable_traits(std::string const& s) {
    if (s.find('&') != std::string::npos || s.find('*') != std::string::npos) return true;
    for (std::size_t pos = s.find("const"); pos != std::string::npos; pos = s.find("const", pos + 1)) {
        bool const left_ok  = pos == 0 || !is_ident_char(s[pos - 1]);
        bool const right_ok = pos + 5 >= s.size() || !is_ident_char(s[pos + 5]);
        if (left_ok && right_ok) return true;
    }
    return false;
}

std::map<std::string, std::string> const& atom_table() {
    static std::map<std::string, std::string> const table = {
        // 无符号整数
        {"u8", "u8"}, {"u16", "u16"}, {"u32", "u32"}, {"u64", "u64"},
        {"sp::u8", "u8"}, {"sp::u16", "u16"}, {"sp::u32", "u32"}, {"sp::u64", "u64"},
        {"std::uint8_t", "u8"}, {"std::uint16_t", "u16"},
        {"std::uint32_t", "u32"}, {"std::uint64_t", "u64"},
        // 有符号整数（int -> i32）
        {"i8", "i8"}, {"i16", "i16"}, {"i32", "i32"}, {"i64", "i64"},
        {"sp::i8", "i8"}, {"sp::i16", "i16"}, {"sp::i32", "i32"}, {"sp::i64", "i64"},
        {"std::int8_t", "i8"}, {"std::int16_t", "i16"},
        {"std::int32_t", "i32"}, {"std::int64_t", "i64"},
        {"int", "i32"},
        // 浮点
        {"f32", "f32"}, {"f64", "f64"}, {"sp::f32", "f32"}, {"sp::f64", "f64"},
        {"float", "f32"}, {"double", "f64"},
        // 布尔
        {"bl", "bl"}, {"sp::bl", "bl"}, {"bool", "bl"},
        // 字符（char -> ch）
        {"ch", "ch"}, {"ch8", "ch8"}, {"ch16", "ch16"}, {"ch32", "ch32"},
        {"sp::ch", "ch"}, {"sp::ch8", "ch8"}, {"sp::ch16", "ch16"}, {"sp::ch32", "ch32"},
        {"char", "ch"},
        // 字符串 / 路径
        {"std::string", "string"}, {"sp::string", "string"},
        {"sp::path", "path"}, {"std::filesystem::path", "path"},
    };
    return table;
}

bool is_known_container_base(std::string const& s) {
    return s == "std::vector" || s == "std::deque" || s == "std::list" ||
           s == "std::forward_list" || s == "std::set" || s == "std::unordered_set" ||
           s == "std::optional" || s == "std::atomic" || s == "std::array" ||
           s == "std::map" || s == "std::unordered_map";
}

DescriptorResult fail(DescriptorError e, std::string message) {
    DescriptorResult r;
    r.error   = e;
    r.message = std::move(message);
    return r;
}

// 原子或自定义类型（不含容器）；s 已去掉空白。
DescriptorResult describe_element(std::string const& s, std::vector<TypeRecord> const& types) {
    if (s.empty()) return fail(DescriptorError::UnparsableTypeExpr, "类型表达式为空");

    auto const& table = atom_table();
    auto        it    = table.find(s);
    if (it != table.end()) {
        DescriptorResult r;
        r.desc = it->second;
        return r;
    }

    // R1：className / aliases 精确匹配（trim 后相等）
    std::size_t     matches = 0;
    TypeRecord const* found = nullptr;
    for (auto const& t : types) {
        bool hit = !t.className.empty() && t.className == s;
        if (!hit) {
            hit = std::find(t.aliases.begin(), t.aliases.end(), s) != t.aliases.end();
        }
        if (hit) {
            ++matches;
            found = &t;
        }
    }
    if (matches > 1) {
        return fail(DescriptorError::AmbiguousCustomType,
                    "自定义类型名 \"" + s + "\" 命中 " + std::to_string(matches) + " 个类型");
    }
    if (matches == 0) {
        return fail(DescriptorError::UnresolvedCustomType,
                    "未登记的原子/容器/自定义类型: \"" + s + "\"");
    }
    if (found->typeId == 0) {
        // R3：绝不降级为 custom:0
        return fail(DescriptorError::UnresolvedCustomType,
                    "类型 \"" + s + "\" 已登记但 typeId=0，无法生成 custom:<typeId>");
    }
    DescriptorResult r;
    r.desc = "custom:" + std::to_string(found->typeId);
    return r;
}

// s 已去掉空白；返回 desc 或明确错误。
DescriptorResult describe_normalized(std::string const& s, std::vector<TypeRecord> const& types) {
    {
        auto const& table = atom_table();
        auto        it    = table.find(s);
        if (it != table.end()) {
            DescriptorResult r;
            r.desc = it->second;
            return r;
        }
    }

    std::size_t const lt = s.find('<');
    if (lt == std::string::npos) {
        if (is_known_container_base(s)) {
            return fail(DescriptorError::Unsupported, "容器缺少模板参数: " + s);
        }
        return describe_element(s, types);
    }
    if (s.back() != '>' || lt == 0) {
        return fail(DescriptorError::Unsupported, "模板表达式不完整: " + s);
    }

    std::string const base  = s.substr(0, lt);
    std::string const inner = s.substr(lt + 1, s.size() - lt - 2);
    if (inner.empty()) return fail(DescriptorError::Unsupported, "模板缺少参数: " + s);
    // §2.2：一层容器；内层仍是容器 -> UNSUPPORTED_DESCRIPTOR
    if (inner.find('<') != std::string::npos) {
        return fail(DescriptorError::Unsupported, "不允许容器嵌套: " + s);
    }

    // 单参数容器
    static std::map<std::string, std::string> const prefix = {
        {"std::vector", "vector"},
        {"std::deque", "deque"},
        {"std::list", "list"},
        {"std::forward_list", "flist"},
        {"std::set", "set"},
        {"std::unordered_set", "uset"},
        {"std::optional", "opt"},
        {"std::atomic", "atomic"},
    };
    if (auto it = prefix.find(base); it != prefix.end()) {
        if (inner.find(',') != std::string::npos) {
            return fail(DescriptorError::Unsupported, "容器参数数量不正确: " + s);
        }
        DescriptorResult e = describe_element(inner, types);
        if (!e.ok()) return e;
        DescriptorResult r;
        r.desc = it->second + ":" + e.desc;
        return r;
    }

    if (base == "std::array") {
        std::size_t const comma = inner.find(',');
        if (comma == std::string::npos || inner.find(',', comma + 1) != std::string::npos) {
            return fail(DescriptorError::Unsupported, "std::array 必须形如 std::array<T,N>: " + s);
        }
        std::string const elem  = inner.substr(0, comma);
        std::string const count = inner.substr(comma + 1);
        if (elem.empty() || count.empty()) {
            return fail(DescriptorError::Unsupported, "std::array 必须形如 std::array<T,N>: " + s);
        }
        std::uint64_t n = 0;
        for (char c : count) {
            if (c < '0' || c > '9') {
                return fail(DescriptorError::Unsupported, "std::array 的 N 必须是十进制整数: " + s);
            }
            n = n * 10 + static_cast<std::uint64_t>(c - '0');
            if (n > 0xFFFFFFFFull) {
                return fail(DescriptorError::Unsupported, "std::array 的 N 超出 u32: " + s);
            }
        }
        DescriptorResult e = describe_element(elem, types);
        if (!e.ok()) return e;
        DescriptorResult r;
        r.desc = "array:" + count + ":" + e.desc;
        return r;
    }

    if (base == "std::map" || base == "std::unordered_map") {
        std::size_t const comma = inner.find(',');
        if (comma == std::string::npos || inner.find(',', comma + 1) != std::string::npos) {
            return fail(DescriptorError::Unsupported, "map 必须形如 map<K,V>: " + s);
        }
        std::string const key = inner.substr(0, comma);
        std::string const val = inner.substr(comma + 1);
        if (key.empty() || val.empty()) {
            return fail(DescriptorError::Unsupported, "map 必须形如 map<K,V>: " + s);
        }
        DescriptorResult ek = describe_element(key, types);
        if (!ek.ok()) return ek;
        DescriptorResult ev = describe_element(val, types);
        if (!ev.ok()) return ev;
        DescriptorResult r;
        r.desc = (base == "std::map" ? "map:" : "umap:") + ek.desc + "," + ev.desc;
        return r;
    }

    // §2.2：其它任何模板/类型表达式 -> UNSUPPORTED_DESCRIPTOR（不得猜测）
    return fail(DescriptorError::Unsupported, "不支持的模板类型: " + base);
}

// export-meta 用：把一条版本记录翻译成 sp_migrate 元数据。
void append_version(sp_migrate::TypeVersionMetaData& meta, TypeRecord const& rec,
                    std::vector<FieldRecord> const& fields,
                    std::vector<TypeRecord> const& active, ExportStats& stats) {
    for (auto const& f : fields) {
        if (f.opaqueCpp) {
            ++stats.skippedOpaque;
            continue;
        }
        DescriptorResult d = describe_cpp_type(f.type, active);
        if (!d.ok()) {
            stats.errors.push_back("描述符错误: " + rec.key + "." + f.name + " — " + d.message);
            continue;
        }
        sp_migrate::FieldMeta fm;
        fm.name = f.name;
        fm.desc = d.desc;
        meta.fields.push_back(std::move(fm));
    }
}

std::vector<TypeRecord> active_types(std::vector<TypeRecord> const& all) {
    std::vector<TypeRecord> out;
    out.reserve(all.size());
    for (auto const& r : all) {
        if (r.status == TypeStatus::Active) out.push_back(r);
    }
    return out;
}

// B2：build_version_metadata 的唯一实现。额外接收 ExportStats 是为了让
// export_versions_dat 保留 types / versions / skippedOpaque 的统计口径。
std::vector<sp_migrate::TypeVersionMetaData>
build_metadata_impl(std::vector<TypeRecord> const& all, VersionStore const& store,
                    ExportStats& stats) {
    std::vector<TypeRecord> const active = active_types(all);
    stats.types                          = active.size();

    std::vector<sp_migrate::TypeVersionMetaData> metas;
    for (auto const& rec : active) {
        std::vector<std::uint32_t> const vers = store.versions(rec.key);
        if (vers.empty()) {
            // 无快照：当前记录生成一条（structVer 至少为 1），没有相邻版本可比 → renames 空。
            sp_migrate::TypeVersionMetaData meta;
            meta.typeID    = rec.typeId;
            meta.className = rec.className;
            meta.structVer = rec.currentVersion == 0 ? 1 : rec.currentVersion;
            append_version(meta, rec, rec.fields, active, stats);
            metas.push_back(std::move(meta));
            ++stats.versions;
            continue;
        }

        // 已发布快照优先：每个快照生成一条（structVer=版本号，升序）。
        // 上一版字段用于推导本版 renames；首版没有上一版，保持为空。
        std::vector<FieldRecord> prevFields;
        bool                     havePrev = false;
        for (std::uint32_t v : vers) {
            VersionSnapshot snap;
            try {
                snap = store.load(rec.key, v);
            } catch (std::exception const& e) {
                stats.errors.push_back("读取版本快照失败: " + rec.key + " 版本 " +
                                       std::to_string(v) + " — " + e.what());
                continue;
            }
            sp_migrate::TypeVersionMetaData meta;
            meta.typeID    = snap.typeId == 0 ? rec.typeId : snap.typeId;
            meta.className = snap.className.empty() ? rec.className : snap.className;
            meta.structVer = snap.version;
            if (havePrev) meta.renames = compute_renames(prevFields, snap.fields);
            append_version(meta, rec, snap.fields, active, stats);
            prevFields = snap.fields;
            havePrev   = true;
            metas.push_back(std::move(meta));
            ++stats.versions;
        }
    }
    return metas;
}

} // namespace

char const* to_string(DescriptorError e) {
    switch (e) {
    case DescriptorError::None: return "NONE";
    case DescriptorError::Unsupported: return "UNSUPPORTED_DESCRIPTOR";
    case DescriptorError::UnresolvedCustomType: return "UNRESOLVED_CUSTOM_TYPE";
    case DescriptorError::AmbiguousCustomType: return "AMBIGUOUS_CUSTOM_TYPE";
    case DescriptorError::UnparsableTypeExpr: return "UNPARSABLE_TYPE_EXPR";
    }
    return "UNKNOWN";
}

DescriptorResult describe_cpp_type(std::string const& cppType,
                                   std::vector<TypeRecord> const& types) {
    std::string const trimmed = trim(cppType);
    if (trimmed.empty()) {
        return fail(DescriptorError::UnparsableTypeExpr, "类型表达式为空");
    }
    if (has_unparsable_traits(trimmed)) {
        return fail(DescriptorError::UnparsableTypeExpr,
                    "含 const/&/* 等无法安全识别的表达式: \"" + trimmed + "\"");
    }
    return describe_normalized(strip_ws(trimmed), types);
}

std::vector<std::pair<std::string, std::string>>
compute_renames(std::vector<FieldRecord> const& prev, std::vector<FieldRecord> const& curr) {
    std::map<std::uint32_t, std::string> idToName;
    for (auto const& f : prev) {
        if (f.objectId == 0) continue;   // 未分配身份：不参与配对
        idToName.emplace(f.objectId, f.name);
    }

    std::vector<std::pair<std::string, std::string>> out;
    for (auto const& f : curr) {
        if (f.objectId == 0) continue;
        auto const it = idToName.find(f.objectId);
        if (it == idToName.end()) continue;        // 新增字段
        if (it->second == f.name) continue;        // 名字未变（含改类型/调序）
        out.emplace_back(it->second, f.name);
    }
    // 按旧名升序：同一份登记表无论字段顺序如何，导出的存档都逐字节一致。
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<sp_migrate::TypeVersionMetaData>
build_version_metadata(std::vector<TypeRecord> const& all, VersionStore const& store,
                       std::vector<std::string>& errors) {
    ExportStats stats;
    std::vector<sp_migrate::TypeVersionMetaData> metas = build_metadata_impl(all, store, stats);
    errors = std::move(stats.errors);
    return metas;
}

ExportStats export_versions_dat(std::vector<TypeRecord> const& all, VersionStore const& store,
                                fs::path const& out, bool dryRun) {
    ExportStats stats;
    // 与 build_version_metadata 共用同一实现；这里多保留 types/versions/skippedOpaque 统计。
    std::vector<sp_migrate::TypeVersionMetaData> metas = build_metadata_impl(all, store, stats);

    if (!stats.errors.empty()) return stats;   // R5：任一错误 -> 零写入
    if (dryRun) return stats;                  // dry-run：不建目录、不写文件

    try {
        sp_migrate::Archive const archive = sp_migrate::buildArchive(metas);
        std::vector<std::uint8_t> const bytes = sp_migrate::archiveToBytes(archive);
        std::string const content(reinterpret_cast<char const*>(bytes.data()), bytes.size());
        // 原子写 + 逐字节回读自检（与 generated/ 产物同一契约）
        atomic_write_file(out, content, AtomicVerify::ExactBytes);
    } catch (std::exception const& e) {
        stats.errors.push_back("写入存档失败: " + out.string() + " — " + e.what());
    }
    return stats;
}

std::vector<std::string> descriptor_problems(std::vector<TypeRecord> const& all) {
    std::vector<std::string>            problems;
    std::vector<TypeRecord> const       active = active_types(all);
    for (auto const& rec : active) {
        for (auto const& f : rec.fields) {
            if (f.opaqueCpp) continue;   // opaque 字段不参与描述符
            DescriptorResult d = describe_cpp_type(f.type, active);
            if (!d.ok()) {
                problems.push_back("描述符错误: " + rec.key + "." + f.name + " — " + d.message);
            }
        }
    }
    return problems;
}

} // namespace sp_type