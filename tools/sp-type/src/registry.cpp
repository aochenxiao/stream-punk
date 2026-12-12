// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    sp-type 登记表读写与校验实现（T1）

    JSON 复用项目已有的 sp::JsonVal（include/stream-punk/StreamPunkJson.hpp），
    不引入第三方依赖。

    注意：sp::JsonVal 的对象底层是 std::map，输出字段按字母序排列。
    字段名与计划 §5 完全一致，仅排列顺序不同（JSON 对象顺序无语义）。

    ============================ T-11：schemaVersion 2 + objectId ============================

    版本策略是「方案 B」：读 v1 + v2，**写总是 v2**。
      - from_json 读出版本后立刻调 normalize()，之后全程序只见 v2 语义；
      - type_record_to_json **强制写 kSchemaVersion 常量**（不是回显读到的值）。
        这一条是方案 B 的命门：改造前写的是 `r.schemaVersion`，若不改，
        「读 v1 → 保存」仍是 v1，迁移永远空转，而所有测试看起来都正常。
      - save_type_file 落盘前也 normalize 一次，保证「写出去的一定是完整 v2」。

    objectId 的两级分配（都只看本文件内容，绝不读 registry/ids.json）：
      - 类型级：FNV1a64(key) & 0x7FFFFFFF —— key 创建后不可改，派生哈希是纯函数，
        跨并行分支天然不撞号；
      - 字段级：按 fields 数组序一次性编号 + 永不复用（删除的字段进 deletedFields 保留 id）。
    这两条是「同一份 v1 登记表多次迁移 → 逐字节相同」的基础。
*/

#include "sp_type/registry.hpp"
#include "sp_type/io_util.hpp"   // T-13：原子替换写（同目录 .tmp + 回读自检 + rename）

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>   // std::size(kReadableSchemaVersions)
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace sp_type {
namespace {

namespace js = sp;

void log(std::string const& msg) { std::cerr << "[sp-type] " << msg << "\n"; }

/*
    排查用日志，默认静默（与 Core 的 debug_log 同一开关）。

    为什么不像 log() 那样无条件输出：log() 是「真的写了文件」这种既有事件，改造前就有；
    而 normalize 会在**每一次读取**时触发，无条件打印会改变每个命令的 stderr
    （T-10 已经为「对外行为零变化」把 Core 的日志设为默认静默）。排查时设 SP_TYPE_DEBUG=1。
*/
bool debug_enabled() {
    static bool const on = [] {
        char const* v = std::getenv("SP_TYPE_DEBUG");
        return v != nullptr && v[0] != '\0' && std::string(v) != "0";
    }();
    return on;
}

void debug_log(std::string const& msg) {
    if (!debug_enabled()) return;
    std::cerr << "[sp-type:normalize] " << msg << "\n";
}

// 抛一条带错误码的登记表错误；what() 文本与改造前 std::runtime_error 完全一致
[[noreturn]] void fail(ErrorCode code, std::string const& file, std::string const& what) {
    throw RegistryError(code, file + ": " + what);
}

// 读取/解析阶段的失败一律是 IO 或格式问题：对调用方而言都是「读不出来」
[[noreturn]] void fail(std::string const& file, std::string const& what) {
    fail(ErrorCode::IoError, file, what);
}

// ---------------- 读取辅助 ----------------

std::string get_string(js::JsonVal const& obj, std::string const& field, std::string const& file) {
    js::JsonVal const& v = obj[field];
    if (v.type != js::JsonVal::String) {
        fail(file, "字段 \"" + field + "\" 缺失或不是字符串");
    }
    return v.strVal;
}

std::uint32_t get_u32(js::JsonVal const& obj, std::string const& field, std::string const& file) {
    js::JsonVal const& v = obj[field];
    if (v.type == js::JsonVal::Uint && v.uVal <= 0xFFFFFFFFull) {
        return static_cast<std::uint32_t>(v.uVal);
    }
    if (v.type == js::JsonVal::Int && v.iVal >= 0) {
        return static_cast<std::uint32_t>(v.iVal);
    }
    fail(file, "字段 \"" + field + "\" 缺失或不是非负整数");
}

bool get_bool_or(js::JsonVal const& obj, std::string const& field, bool def) {
    js::JsonVal const& v = obj[field];
    return v.type == js::JsonVal::Bool ? v.bVal : def;
}

/*
    T-20：可选 protection。缺失 / null = Allow；存在但不是字符串或非法值 → RecordInvalid。

    为什么非法值不归 IoError：文件能打开、能解析，是「记录内容不合法」，
    与 schemaVersion 不认同一类，归 RecordInvalid 更准确。
*/
Protection get_protection_or_allow(js::JsonVal const& obj, std::string const& field,
                                   std::string const& file) {
    js::JsonVal const& v = obj[field];
    if (v.type == js::JsonVal::Null) return Protection::Allow;
    if (v.type != js::JsonVal::String) {
        fail(ErrorCode::RecordInvalid, file,
             "不支持的 protection: 不是字符串（只允许 allow|ask|deny）");
    }
    try {
        return protection_from_string(v.strVal);
    } catch (std::exception const& e) {
        fail(ErrorCode::RecordInvalid, file, e.what());
    }
}

std::vector<std::string> get_string_array(js::JsonVal const& obj, std::string const& field,
                                          std::string const& file) {
    std::vector<std::string> out;
    js::JsonVal const& v = obj[field];
    if (v.type == js::JsonVal::Null) return out;   // 缺省即空数组
    if (v.type != js::JsonVal::Array) {
        fail(file, "字段 \"" + field + "\" 不是数组");
    }
    for (auto const& e : v.arrVal) {
        if (e.type != js::JsonVal::String) {
            fail(file, "字段 \"" + field + "\" 含非字符串元素");
        }
        out.push_back(e.strVal);
    }
    return out;
}

// 可选 u32：缺失 / null / 类型不符一律按 def 处理，不报错（用于 objectId 这类新字段）
std::uint32_t get_u32_or(js::JsonVal const& obj, std::string const& field, std::uint32_t def) {
    js::JsonVal const& v = obj[field];
    if (v.type == js::JsonVal::Uint && v.uVal <= 0xFFFFFFFFull) {
        return static_cast<std::uint32_t>(v.uVal);
    }
    if (v.type == js::JsonVal::Int && v.iVal >= 0) {
        return static_cast<std::uint32_t>(v.iVal);
    }
    return def;
}

// ---------------- 序列化辅助 ----------------

js::JsonVal make_string_array(std::vector<std::string> const& v) {
    js::JsonVal a;
    a.type = js::JsonVal::Array;   // 显式置 Array，空数组输出 [] 而不是 null
    for (auto const& s : v) a.arrVal.push_back(js::JsonVal(s));
    return a;
}

// ---------------- objectId 派生 ----------------

/*
    类型级 objectId = FNV1a64(key) & 0x7FFFFFFF。

    为什么用 key 派生而不是计数器：
      - key「创建后不可修改」（check_save 的 KeyImmutable），天然是稳定身份；
      - 派生是纯函数 → 不读 registry/ids.json（那是外部可变状态，会让迁移不确定）；
      - 两个并行分支各自新增不同类型，key 不同 → id 天然不同，合并后不撞号。

    掩到 31 位（0x7FFFFFFF）而不是 32 位：结果恒为正、与 typeId 的 u32 语义一致，
    也避开「0 表示未分配」这个哨兵值。

    碰撞处理：这是**确定性**哈希，碰撞时不能「再散列 + 依赖换种子」——那会让同一份
    输入在不同时间得出不同 id。因此碰撞只交给 validate_records() 报出来
    （ErrorCode::ObjectIdDuplicate），由人决定是否在后续版本里换算法。
    31 位空间下数百个类型的碰撞概率约 1e-6 量级，可接受。
*/
constexpr std::uint64_t kFnvOffset = 1469598103934665603ull;
constexpr std::uint64_t kFnvPrime  = 1099511628211ull;

} // namespace

std::uint32_t derive_type_object_id(std::string_view key) {
    std::uint64_t h = kFnvOffset;
    for (char c : key) {
        h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(c));
        h *= kFnvPrime;
    }
    std::uint32_t id = static_cast<std::uint32_t>(h & 0x7FFFFFFFull);
    // 掩码后仍可能为 0（哨兵值）：确定性地改成 1，保证「有 key 就有非零 objectId」
    return id == 0 ? 1u : id;
}

namespace {

/*
    字段级编号：返回「本类型内下一个可用 id」。

    只看本记录：max(fields[].objectId, deletedFields[].objectId) + 1。
    墓碑参与取值 → 删掉的字段其 id 永不复用（否则删掉最大的那个再新增会拿回同一个号）。
    最小从 1 开始（0 是「未分配」哨兵）。
*/
std::uint32_t next_field_object_id_impl(TypeRecord const& rec) {
    std::uint32_t maxId = 0;
    for (auto const& f : rec.fields) {
        if (f.objectId > maxId) maxId = f.objectId;
    }
    for (auto const& f : rec.deletedFields) {
        if (f.objectId > maxId) maxId = f.objectId;
    }
    return maxId + 1;
}

// 「可读 1..2，写入总是 2」的提示文本（校验错误与 from_json 共用，避免两处措辞漂移）
std::string supported_versions_text() {
    std::string s = "当前可读 ";
    for (std::size_t i = 0; i < std::size(kReadableSchemaVersions); ++i) {
        if (i) s += ", ";
        s += std::to_string(kReadableSchemaVersions[i]);
    }
    s += "；写入总是 " + std::to_string(kSchemaVersion);
    return s;
}

} // namespace

std::uint32_t next_field_object_id(TypeRecord const& rec) {
    return next_field_object_id_impl(rec);
}

// ---------------- 版本规范化 ----------------

/*
    把任意可读版本的记录**就地**升级到 kSchemaVersion 语义。这是唯一的规范化入口。

    case 1 → 2（当前唯一一步）：
      1) schemaVersion 置 2；
      2) 类型级 objectId 缺失（0）→ 用 key 派生；
      3) 字段级 objectId 缺失（0）→ 按 fields 数组序从 1 开始编号；
         已存在 id 的字段**保留原值**，新增字段取「本类型内最大 id + 1」（永不复用）。

    case 2 → 2：幂等。已有 objectId 一律不重算（重算 = 身份漂移）。
      只补「完全没分配过」（0）的情况，例如手工写出的 2 版文件漏了 objectId。

    第 3 次升版本时：kSchemaVersion 改 3、kReadableSchemaVersions 加 3、
    这里加一个 `case 2:` 分支（从 2 升到 3 的增量），其余不动。

    **幂等性是迁移确定性的前提**：对同一份 v1 输入反复 load → save，第二次之后
    不再改变任何字段，输出逐字节相同。
*/
void normalize(TypeRecord& rec, std::uint32_t fromVersion) {
    std::uint32_t const versionBefore = rec.schemaVersion;

    switch (fromVersion) {
    case 1:
        // v1 完全没有 objectId / deletedFields。v1 记录若手写了 objectId（不该出现，
        // 因为 v1 的 to_json 不认识它），这里尊重已有非零值，只补缺失的。
        debug_log("规范化 " + rec.key + "：v1 -> v2");
        break;
    case 2:
        debug_log("规范化 " + rec.key + "：v2（仅补缺失字段）");
        break;
    default:
        // 不可达：调用方（from_json / save_type_file）已用 is_readable_schema_version 拦过
        debug_log("规范化 " + rec.key + "：未知来源版本 " + std::to_string(fromVersion));
        break;
    }

    // 无论来源版本，写出去的都是当前版本
    rec.schemaVersion = kSchemaVersion;

    // ---- 类型级 objectId：缺失才派生，已有则永不重算 ----
    if (rec.objectId == 0) {
        rec.objectId = derive_type_object_id(rec.key);
        debug_log("  类型 objectId 派生：" + rec.key + " -> " + std::to_string(rec.objectId));
    }

    // ---- 字段级 objectId：按数组序补齐「未分配」的项 ----
    // 先收集已有 id 的最大值，再顺序补号：这样「部分字段已有 id、部分没有」的半迁移
    // 文件也不会与原 id 撞号。
    std::uint32_t next = next_field_object_id_impl(rec);
    for (auto& f : rec.fields) {
        if (f.objectId != 0) continue;
        f.objectId = next++;
        debug_log("  字段 objectId 分配：" + rec.key + "." + f.name + " -> " +
                  std::to_string(f.objectId));
    }
    // 墓碑同样补号（正常不会缺，防御手工编辑）
    for (auto& f : rec.deletedFields) {
        if (f.objectId != 0) continue;
        f.objectId = next++;
        debug_log("  字段墓碑 objectId 补号：" + rec.key + "." + f.name + " -> " +
                  std::to_string(f.objectId));
    }

    if (versionBefore != rec.schemaVersion) {
        debug_log("  版本 " + std::to_string(versionBefore) + " -> " +
                  std::to_string(rec.schemaVersion));
    }
}

namespace {

/*
    把一个字段搬进墓碑。关键点：墓碑**保留 objectId**。
    这样 next_field_object_id_impl() 在算 max 时会把已删的 id 计入，
    删掉末尾字段后再新增不会拿回同一个号。
*/
bool retire_field_impl(TypeRecord& rec, std::string const& name) {
    for (auto it = rec.fields.begin(); it != rec.fields.end(); ++it) {
        if (it->name != name) continue;
        rec.deletedFields.push_back(*it);   // 连 objectId 一起搬
        rec.fields.erase(it);
        debug_log("字段墓碑化 " + rec.key + "." + name + "（objectId " +
                  std::to_string(rec.deletedFields.back().objectId) + " 保留不复用）");
        return true;
    }
    return false;
}

} // namespace

TypeRecord from_json(js::JsonVal const& o, std::string const& file) {
    if (o.type != js::JsonVal::Object) {
        fail(file, "顶层不是 JSON 对象");
    }

    TypeRecord r;
    r.schemaVersion  = get_u32(o, "schemaVersion", file);
    /*
        版本闸门放在读取端（T-11）。

        改造前版本校验只在 validate_record 里，from_json 完全不看 → v1 文件
        「能 load、能 show、能 field edit」，直到 save 才被拒。这会造成
        「读到就以为兼容」的假象。这里在读入时就明确拒绝不可读版本，
        让问题在最早的位置暴露。

        注意：**能读**不等于**能写**。读 v1 是允许的（方案 B），写永远是 v2。
    */
    if (!is_readable_schema_version(r.schemaVersion)) {
        // 用 RecordInvalid 而不是 IoError：文件本身能打开也能解析，是**版本不认**，
        // 归类为「记录不合法」更准确，也让 check 的输出与改造前同一个类别。
        fail(ErrorCode::RecordInvalid, file,
             "不支持的 schemaVersion: " + std::to_string(r.schemaVersion) + "（" +
                 supported_versions_text() + "）");
    }
    r.key            = get_string(o, "key", file);
    r.typeId         = get_u32(o, "typeId", file);
    r.className      = get_string(o, "className", file);
    r.aliases        = get_string_array(o, "aliases", file);
    try {
        r.status = type_status_from_string(get_string(o, "status", file));
    } catch (std::exception const& e) {
        fail(file, e.what());
    }
    r.sourceFile     = get_string(o, "sourceFile", file);
    r.currentVersion = get_u32(o, "currentVersion", file);
    // 可选字段：老登记文件没有 deletedReason（缺失/null 都视为未记录，向后兼容）
    js::JsonVal const& reason = o["deletedReason"];
    if (reason.type == js::JsonVal::String) r.deletedReason = reason.strVal;
    // 可选字段（v2）：缺失按 0 = 未分配，交给 normalize() 补
    r.objectId = get_u32_or(o, "objectId", 0);
    // T-20：保护策略。缺失 = Allow；非法值 / 非字符串 → RecordInvalid
    r.protection = get_protection_or_allow(o, "protection", file);

    js::JsonVal const& fields = o["fields"];
    if (fields.type != js::JsonVal::Array) {
        fail(file, "字段 \"fields\" 缺失或不是数组");
    }
    for (auto const& fo : fields.arrVal) {
        if (fo.type != js::JsonVal::Object) {
            fail(file, "fields 中存在非对象元素");
        }
        FieldRecord f;
        f.name         = get_string(fo, "name", file);
        f.type         = get_string(fo, "type", file);
        f.defaultValue = get_string(fo, "defaultValue", file);
        f.opaqueCpp    = get_bool_or(fo, "opaqueCpp", false);
        f.objectId     = get_u32_or(fo, "objectId", 0);
        f.protection   = get_protection_or_allow(fo, "protection", file);
        r.fields.push_back(std::move(f));
    }

    // 字段墓碑（v2）：只用于「id 永不复用」；不参与生成 / 快照 / diff
    js::JsonVal const& tombs = o["deletedFields"];
    if (tombs.type == js::JsonVal::Array) {
        for (auto const& fo : tombs.arrVal) {
            if (fo.type != js::JsonVal::Object) {
                fail(file, "deletedFields 中存在非对象元素");
            }
            FieldRecord f;
            f.name         = get_string(fo, "name", file);
            f.type         = get_string(fo, "type", file);
            f.defaultValue = get_string(fo, "defaultValue", file);
            f.opaqueCpp    = get_bool_or(fo, "opaqueCpp", false);
            f.objectId     = get_u32_or(fo, "objectId", 0);
            f.protection   = get_protection_or_allow(fo, "protection", file);
            r.deletedFields.push_back(std::move(f));
        }
    } else if (tombs.type != js::JsonVal::Null) {
        fail(file, "字段 \"deletedFields\" 不是数组");
    }

    // 读完立刻规范化：之后全程序只见 v2 语义，不再有「这份记录是 v1 还是 v2」的分支
    normalize(r, r.schemaVersion);
    return r;
}

// key 会成为文件名，必须是文件系统安全的小写标识符（阻止 "../" 之类路径穿越）
namespace {

bool is_valid_key(std::string_view k) {
    if (k.empty()) return false;
    for (char c : k) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok) return false;
    }
    return true;
}

std::string join_errors(std::vector<ValidationError> const& errs) {
    std::string s;
    for (auto const& e : errs) {
        if (!s.empty()) s += "\n";
        s += e.to_string();
    }
    return s;
}

} // namespace

// ---------------- 公开的 objectId / 墓碑辅助 ----------------

bool retire_field(TypeRecord& rec, std::string const& name) {
    return retire_field_impl(rec, name);
}

// ---------------- 状态字符串 ----------------

char const* to_string(TypeStatus s) {
    switch (s) {
    case TypeStatus::Active:  return "active";
    case TypeStatus::Deleted: return "deleted";
    }
    return "active";
}

TypeStatus type_status_from_string(std::string_view s) {
    if (s == "active")  return TypeStatus::Active;
    if (s == "deleted") return TypeStatus::Deleted;
    throw std::invalid_argument("非法 status 值: \"" + std::string(s) + "\"（只允许 active / deleted）");
}

// ---------------- T-20：保护策略字符串 ----------------

char const* to_string(Protection p) {
    switch (p) {
    case Protection::Allow: return "allow";
    case Protection::Ask:   return "ask";
    case Protection::Deny:  return "deny";
    }
    return "allow";
}

Protection protection_from_string(std::string_view s) {
    if (s == "allow") return Protection::Allow;
    if (s == "ask")   return Protection::Ask;
    if (s == "deny")  return Protection::Deny;
    throw std::invalid_argument("不支持的 protection: \"" + std::string(s) + "\"（只允许 allow|ask|deny）");
}

std::string ValidationError::to_string() const {
    return file.empty() ? message : (file + ": " + message);
}

// ---------------- 序列化（唯一实现，T-10） ----------------

/*
    登记记录 → JSON。**这是落盘与 `--json` 输出共用的唯一实现**（T-10 合并了两份，
    T-11 因此只需改一处）。

    版本字段（T-11 的命门）：
        写的是 **kSchemaVersion 常量**，不是 `r.schemaVersion`（回显读到的值）。
        改造前是回显，于是「读 v1 → 保存」仍写回 1，迁移永远不生效 —— 而所有测试
        与人工检查都会看起来正常。改成常量后，任何一次写盘都把记录落成当前版本。

    objectId 的位置：写在**键名字典序**里由 std::map 决定，与插入顺序无关
    （sp::JsonVal 的对象是 std::map）。所以「为什么放这个位置」这个问题对 JSON 层
    没有意义 —— 但它在 **C++ 结构体**里很有意义：见 model.hpp 的说明，
    FieldRecord::objectId 必须追加在末尾，否则 test/ 里 42 处位置化聚合初始化全部编译失败。
*/
sp::JsonVal type_record_to_json(TypeRecord const& r) {
    js::JsonVal o;
    // 常量而非 r.schemaVersion：方案 B 的「写总是 v2」就落在这一个表达式上
    o["schemaVersion"]  = js::JsonVal(static_cast<js::u64>(kSchemaVersion));
    o["key"]            = js::JsonVal(r.key);
    o["typeId"]         = js::JsonVal(static_cast<js::u64>(r.typeId));
    o["className"]      = js::JsonVal(r.className);
    o["aliases"]        = make_string_array(r.aliases);
    o["status"]         = js::JsonVal(std::string(to_string(r.status)));
    o["sourceFile"]     = js::JsonVal(r.sourceFile);
    o["currentVersion"] = js::JsonVal(static_cast<js::u64>(r.currentVersion));
    // 可选字段：只有 delete --reason 写过才输出，没人记录的旧文件因此保持字节不变
    if (!r.deletedReason.empty()) o["deletedReason"] = js::JsonVal(r.deletedReason);
    /*
        类型级 objectId：**总是输出**（v2 的正式字段，不是可选项）。

        为什么不在 0 时省略：省略会让「手工删掉 objectId」与「从未分配」不可区分，
        而下一次读会重新派生 —— 派生是纯函数所以结果相同，但显式写出让「这是个正式
        字段」这件事在文件里可见，也让字节幂等更容易验证。
    */
    o["objectId"] = js::JsonVal(static_cast<js::u64>(r.objectId));
    // T-20：类型级保护策略仅在非 Allow 时输出（默认不改变旧文件字节）
    if (r.protection != Protection::Allow) {
        o["protection"] = js::JsonVal(std::string(to_string(r.protection)));
    }

    js::JsonVal fields;
    fields.type = js::JsonVal::Array;
    for (auto const& f : r.fields) {
        js::JsonVal fo;
        fo["name"]         = js::JsonVal(f.name);
        fo["type"]         = js::JsonVal(f.type);
        fo["defaultValue"] = js::JsonVal(f.defaultValue);
        fo["opaqueCpp"]    = js::JsonVal(f.opaqueCpp);
        fo["objectId"]     = js::JsonVal(static_cast<js::u64>(f.objectId));
        if (f.protection != Protection::Allow) {
            fo["protection"] = js::JsonVal(std::string(to_string(f.protection)));
        }
        fields.arrVal.push_back(std::move(fo));
    }
    o["fields"] = std::move(fields);

    /*
        字段墓碑：空数组时**不输出该键**。
        这样「没删过字段」的记录（含全部旧记录）的 JSON 键集合不变，
        收缩版承诺「可选字段不影响旧文件其他字节」得以成立。
    */
    if (!r.deletedFields.empty()) {
        js::JsonVal tombs;
        tombs.type = js::JsonVal::Array;
        for (auto const& f : r.deletedFields) {
            js::JsonVal fo;
            fo["name"]         = js::JsonVal(f.name);
            fo["type"]         = js::JsonVal(f.type);
            fo["defaultValue"] = js::JsonVal(f.defaultValue);
            fo["opaqueCpp"]    = js::JsonVal(f.opaqueCpp);
            fo["objectId"]     = js::JsonVal(static_cast<js::u64>(f.objectId));
            if (f.protection != Protection::Allow) {
                fo["protection"] = js::JsonVal(std::string(to_string(f.protection)));
            }
            tombs.arrVal.push_back(std::move(fo));
        }
        o["deletedFields"] = std::move(tombs);
    }
    return o;
}

// ---------------- 记录级校验 ----------------

std::vector<ValidationError> validate_record(TypeRecord const& rec, std::string const& file) {
    std::vector<ValidationError> errs;
    // 记录级失败统一归为 RecordInvalid：调用方需要区分的是「这条记录本身不合法」
    // 还是「与别的记录冲突」，逐条细分留给后续按需加。
    auto add = [&](std::string m) {
        errs.push_back(ValidationError{file, std::move(m), ErrorCode::RecordInvalid});
    };

    /*
        版本校验（T-11 改为「集合判定」）。

        改造前是 `!= kSchemaVersion` 严格相等；方案 B 下必须接受 kReadableSchemaVersions。
        但**能从磁盘读进来**与**允许写出去**是两件事：save_type_file 会先 normalize，
        所以真正走到这里时记录已是 kSchemaVersion。这里保留「可读集合」判定，是为了
        让 Core 的 preview_record()（不落盘、直接检查调用方构造的记录）不会对
        一份合法的 v1 记录误报「版本不支持」。
    */
    if (!is_readable_schema_version(rec.schemaVersion)) {
        add("不支持的 schemaVersion: " + std::to_string(rec.schemaVersion) + "（" +
            supported_versions_text() + "）");
    }
    if (!is_valid_key(rec.key)) {
        add("key 非法: \"" + rec.key + "\"（只允许小写字母、数字、- 和 _）");
    }
    if (rec.typeId == 0) {
        add("typeId 必须大于 0");
    }
    if (rec.className.empty()) {
        add("className 不能为空");
    }
    if (rec.currentVersion == 0) {
        add("currentVersion 必须大于 0");
    }

    /*
        objectId 校验（T-11）。只查**重复**，不查「有没有分配」。

        为什么不把 objectId == 0 当作错误：0 的语义是「尚未分配」，而分配是纯函数
        （normalize 由 key 派生 / 按下标编号），任何记录都能在写盘前被确定性地补齐。
        把它当错误会让所有「手工构造的 v1 记录」在校验层变红，而磁盘上其实不可能
        存在缺 objectId 的 v2 文件（save_type_file 强制 normalize）。
        真正的危险是**重复**：两个字段/两个类型共用一个 id，保护策略会同时命中它们。
    */
    {
        std::map<std::uint32_t, std::string> byObjectId;
        auto claim = [&](std::uint32_t id, std::string const& name, std::string const& where) {
            if (id == 0) return;   // 未分配，交给 normalize()
            auto [it, inserted] = byObjectId.emplace(id, name);
            if (!inserted) {
                add(where + " (" + name + ") 的 objectId " + std::to_string(id) +
                    " 与 \"" + it->second + "\" 重复；objectId 在类型内必须唯一");
            }
        };
        for (std::size_t i = 0; i < rec.fields.size(); ++i) {
            FieldRecord const& f = rec.fields[i];
            claim(f.objectId, f.name, "fields[" + std::to_string(i) + "]");
        }
        for (std::size_t i = 0; i < rec.deletedFields.size(); ++i) {
            FieldRecord const& f = rec.deletedFields[i];
            claim(f.objectId, f.name, "deletedFields[" + std::to_string(i) + "]");
        }
    }

    std::map<std::string, std::size_t> seen;
    for (std::size_t i = 0; i < rec.fields.size(); ++i) {
        FieldRecord const& f = rec.fields[i];
        std::string where = "fields[" + std::to_string(i) + "]";
        if (f.name.empty()) {
            add(where + " 的 name 不能为空");
        } else if (!seen.emplace(f.name, i).second) {
            add(where + " 的字段名重复: \"" + f.name + "\"");
        }
        if (f.type.empty()) {
            add(where + " (" + f.name + ") 的 type 不能为空");
        }
    }
    return errs;
}

// ---------------- 全局校验 ----------------

std::vector<ValidationError> validate_records(std::vector<TypeRecord> const& recs) {
    std::vector<ValidationError> errs;

    auto dup_file = [](TypeRecord const& r) { return r.key + ".json"; };

    // key 全局唯一
    std::map<std::string, TypeRecord const*> byKey;
    for (auto const& r : recs) {
        auto [it, inserted] = byKey.emplace(r.key, &r);
        if (!inserted) {
            errs.push_back(ValidationError{dup_file(r),
                                           "key 全局重复: \"" + r.key +
                                               "\"（已存在 typeId " + std::to_string(it->second->typeId) +
                                               "，本记录 typeId " + std::to_string(r.typeId) +
                                               "；同一 key 只能有一个登记文件）",
                                           ErrorCode::KeyDuplicate});
        }
    }

    // typeId 全局唯一，墓碑同样占位
    std::map<std::uint32_t, TypeRecord const*> byId;
    for (auto const& r : recs) {
        auto [it, inserted] = byId.emplace(r.typeId, &r);
        if (inserted) continue;
        TypeRecord const& owner = *it->second;
        std::string ownerDesc = "\"" + owner.key + "\"";
        if (owner.status == TypeStatus::Deleted) {
            ownerDesc += "（墓碑，已删除）";
        }
        std::string msg = "typeId 全局重复: " + std::to_string(r.typeId) + " 已被 " + ownerDesc +
                          " 占用；typeId 永不复用";
        if (owner.status == TypeStatus::Deleted || r.status == TypeStatus::Deleted) {
            msg += "（墓碑保留，其 typeId 不得再分配给任何类型）";
        }
        errs.push_back(ValidationError{dup_file(r), std::move(msg), ErrorCode::TypeIdDuplicate});
    }

    /*
        objectId 全局唯一（T-11）。

        typeId 已有「墓碑占位、永不复用」的规则；objectId 作为**另一条身份线**同样不能撞：
        保护策略与变更历史按 objectId 索引，两个类型共用一个 id 会让策略同时命中它们。

        类型级 objectId 是 key 的派生哈希，正常情况天然唯一；这里报出来的是
        **哈希碰撞**（或有人手工改过 objectId）。碰撞不能自动「再散列」——
        那会让同一份输入在不同时刻得出不同 id，破坏迁移确定性。
        */
    std::map<std::uint32_t, TypeRecord const*> byObjectId;
    for (auto const& r : recs) {
        if (r.objectId == 0) continue;  // 未分配由 validate_record 单独报，这里不重复
        auto [it, inserted] = byObjectId.emplace(r.objectId, &r);
        if (inserted) continue;
        TypeRecord const& owner = *it->second;
        std::string ownerDesc = "\"" + owner.key + "\"";
        if (owner.status == TypeStatus::Deleted) ownerDesc += "（墓碑，已删除）";
        errs.push_back(ValidationError{dup_file(r),
                                       "objectId 全局重复: " + std::to_string(r.objectId) + " 已被 " +
                                           ownerDesc + " 占用；objectId 在登记表内必须唯一" +
                                           "（该值由 key 派生，碰撞需换算法或改 key，不能就地改号）",
                                       ErrorCode::ObjectIdDuplicate});
    }

    return errs;
}

// ---------------- 单文件读写 ----------------

TypeRecord load_type_file(fs::path const& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        fail(file.filename().string(), "无法打开登记文件: " + file.string());
    }
    std::ostringstream ss;
    ss << in.rdbuf();

    js::JsonVal root;
    try {
        root = js::JsonVal::parse(ss.str());
    } catch (std::exception const& e) {
        fail(file.filename().string(), std::string("JSON 解析失败: ") + e.what());
    }
    return from_json(root, file.filename().string());
}

std::uint32_t read_schema_version(fs::path const& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        fail(file.filename().string(), "无法打开登记文件: " + file.string());
    }
    std::ostringstream ss;
    ss << in.rdbuf();

    js::JsonVal root;
    try {
        root = js::JsonVal::parse(ss.str());
    } catch (std::exception const& e) {
        fail(file.filename().string(), std::string("JSON 解析失败: ") + e.what());
    }
    if (root.type != js::JsonVal::Object) {
        fail(file.filename().string(), "顶层不是 JSON 对象");
    }
    return get_u32(root, "schemaVersion", file.filename().string());
}

void save_type_file(fs::path const& file, TypeRecord const& rec) {
    std::error_code ec;
    if (file.has_parent_path()) {
        fs::create_directories(file.parent_path(), ec);
        if (ec) {
            fail(file.filename().string(), "创建目录失败: " + file.parent_path().string() +
                                               " (" + ec.message() + ")");
        }
    }

    /*
        落盘前规范化（T-11）。

        为什么在**这里**也做一次（from_json 已经做过）：
          - save_type_file 是「直接写」的低层入口，不经 validate_record（改造前就是这样，
            test/test_sp_type_registry.cpp 用它在临时目录里铺夹具）。若它写出一份缺
            objectId 的记录，下一次 load 会重新派生 —— 结果虽然相同，但「写出去的一定是
            完整 v2」这条不变式就不再成立，调试时容易误判。
          - 更重要的是版本：即便调用方手里的 TypeRecord 是 v1，落盘也必须变 v2。
        规范化本身是幂等的，重复调用没有副作用。
    */
    TypeRecord normalized = rec;
    normalize(normalized, normalized.schemaVersion);

    /*
        T-13：原子替换写（同目录 .tmp → flush/close 检查 → 回读 JSON 自检 → rename 覆盖）。
        写一半被杀 / 磁盘满时目标文件保持原内容，绝不出现半截登记文件；
        失败抛 IoRetryable（可重试），原文件完好。
    */
    atomic_write_file(file, type_record_to_json(normalized).dump(2) + "\n", AtomicVerify::JsonParse);
    log("已写入 " + file.string());
}

// ---------------- Registry ----------------

Registry::Registry(fs::path typesDir) : dir_(std::move(typesDir)) {}

fs::path Registry::path_for(std::string_view key) const {
    return dir_ / (std::string(key) + ".json");
}

std::vector<fs::path> Registry::files() const {
    std::vector<fs::path> out;
    std::error_code ec;
    if (!fs::is_directory(dir_, ec)) {
        log("登记目录不存在，视为空登记表: " + dir_.string());
        return out;
    }
    for (auto const& entry : fs::directory_iterator(dir_, ec)) {
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".json") continue;
        out.push_back(entry.path());
    }
    if (ec) {
        fail(dir_.string(), "扫描登记目录失败: " + ec.message());
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<TypeRecord> Registry::load_all() const {
    std::vector<TypeRecord> recs;
    for (auto const& p : files()) {
        recs.push_back(load_type_file(p));
    }
    log("已加载 " + std::to_string(recs.size()) + " 条类型登记（" + dir_.string() + "）");
    return recs;
}

std::vector<ValidationError> Registry::validate() const {
    std::vector<ValidationError> errs;
    std::vector<TypeRecord> recs;

    for (auto const& p : files()) {
        std::string fn = p.filename().string();
        try {
            TypeRecord r = load_type_file(p);
            // 文件名必须等于 key，否则按 key 查找会静默失效
            if (p.stem().string() != r.key) {
                errs.push_back(ValidationError{
                    fn,
                    "文件名与 key 不一致: 文件名为 \"" + p.stem().string() + "\"，记录 key 为 \"" +
                        r.key + "\"",
                    ErrorCode::FileNameMismatch});
            }
            for (auto& e : validate_record(r, fn)) errs.push_back(std::move(e));
            recs.push_back(std::move(r));
        } catch (RegistryError const& e) {
            // 解析/读取失败：沿用 RegistryError 已带的码（IoError 或更具体的类别）
            errs.push_back(ValidationError{fn, e.what(), e.code()});
        } catch (std::exception const& e) {
            errs.push_back(ValidationError{fn, e.what(), ErrorCode::IoError});
        }
    }

    for (auto& e : validate_records(recs)) errs.push_back(std::move(e));
    return errs;
}

void Registry::save(TypeRecord const& rec) const {
    // 规则检查与「预览」共用 check_save()：一处实现，两条路径，不存在两套规则。
    std::vector<ValidationError> errs = check_save(rec);
    if (errs.empty()) {
        save_type_file(path_for(rec.key), rec);
        return;
    }

    std::string const fn = rec.key + ".json";

    // 记录级问题：保持改造前的聚合文案（"记录不合法，拒绝写入:\n" + 逐条 to_string()），
    // 这样 what() 与改造前的 std::runtime_error 逐字节一致。
    std::vector<ValidationError> recordErrs;
    for (auto const& e : errs) {
        if (e.code == ErrorCode::RecordInvalid) recordErrs.push_back(e);
    }
    if (!recordErrs.empty()) {
        throw RegistryError(ErrorCode::RecordInvalid,
                            fn + ": 记录不合法，拒绝写入:\n" + join_errors(recordErrs));
    }

    // 身份冲突类：改造前就是「碰到第一条就抛」，这里保持同样的顺序与文本。
    throw RegistryError(errs.front().code, errs.front().file + ": " + errs.front().message);
}

std::vector<ValidationError> Registry::check_save(TypeRecord const& rec) const {
    std::vector<ValidationError> errs;
    std::string const            fn = rec.key + ".json";

    // 1) 记录级规则
    for (auto& e : validate_record(rec, fn)) errs.push_back(std::move(e));
    if (!errs.empty()) return errs;  // 记录本身不合法时，跨记录规则没有意义

    // 2) 与已有登记文件比对：身份不可变更
    fs::path        target = path_for(rec.key);
    std::error_code ec;
    if (fs::exists(target, ec)) {
        // 已有文件损坏会抛 RegistryError(IoError)：那是「无法判断」，必须让调用方看到
        TypeRecord old = load_type_file(target);
        if (old.key != rec.key) {
            errs.push_back({fn, "key 不可变更: 原为 \"" + old.key + "\"，新为 \"" + rec.key + "\"",
                            ErrorCode::KeyImmutable});
        }
        if (old.typeId != rec.typeId) {
            errs.push_back({fn, "typeId 不可变更: 原为 " + std::to_string(old.typeId) + "，新为 " +
                                    std::to_string(rec.typeId),
                            ErrorCode::TypeIdImmutable});
        }
        if (old.status == TypeStatus::Deleted && rec.status == TypeStatus::Active) {
            errs.push_back({fn, "墓碑不可复活: typeId " + std::to_string(old.typeId) +
                                    " 已随类型删除，历史身份不得复用",
                            ErrorCode::TombstoneRevive});
        }
        /*
            objectId 不可变更（T-11）。与 key / typeId 同属「历史身份」：一旦落盘就不得改写，
            否则保护策略会在同一份登记表上指向不同对象。

            允许的唯一例外：旧记录是 0（v1 文件刚迁移、还没落盘），此时 rec 已由 normalize()
            补上派生值 —— 那不是「变更」，是「首次分配」。
        */
        if (old.objectId != 0 && rec.objectId != 0 && old.objectId != rec.objectId) {
            errs.push_back({fn, "objectId 不可变更: 原为 " + std::to_string(old.objectId) +
                                    "，新为 " + std::to_string(rec.objectId) +
                                    "（该值由 key 派生，手改会破坏身份追踪）",
                            ErrorCode::ObjectIdImmutable});
        }
        if (old.className != rec.className) {
            bool aliased = std::find(rec.aliases.begin(), rec.aliases.end(), old.className) !=
                           rec.aliases.end();
            if (!aliased) {
                errs.push_back({fn, "className 由 \"" + old.className + "\" 改为 \"" +
                                        rec.className + "\"，旧类名必须保留在 aliases 中",
                                ErrorCode::AliasMissing});
            }
        }
    }
    if (!errs.empty()) return errs;

    // 3) typeId 不得与登记目录中其它类型冲突（墓碑同样占位，永不复用）
    // shortcut: 每次写入 O(n) 次文件读取（扫描同目录查 typeId 冲突）；类型数量级在数百以内，够用
    for (auto const& p : files()) {
        if (p.filename() == target.filename()) continue;  // 自身旧文件由第 2 步负责
        TypeRecord other = load_type_file(p);
        if (other.typeId != rec.typeId) continue;
        std::string desc = "\"" + other.key + "\"";
        if (other.status == TypeStatus::Deleted) desc += "（墓碑，已删除）";
        errs.push_back({fn, "typeId " + std::to_string(rec.typeId) + " 已被 " + desc +
                                " 占用；typeId 永不复用",
                        ErrorCode::TypeIdConflict});
    }

    return errs;
}

} // namespace sp_type
