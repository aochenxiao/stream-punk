// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    sp-type 保护策略执行判定实现（T-21）

    规则、指纹、提案与签署全部集中在这里；main.cpp 只是调用方。
    所有落盘都走 io_util 的 atomic_write_file（同目录 .tmp + 回读自检 + rename），
    跨进程写锁由 run_cli 在写命令入口持有。
*/

#include "sp_type/protection.hpp"

#include "sp_type/io_util.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace sp_type {
namespace {

namespace js = sp;

// ---------------- 哈希 ----------------

// 与 core.cpp 同款 FNV-1a 64（offset 非标准值，但本仓一致即可）。
constexpr std::uint64_t kFnvOffset = 1469598103934665603ull;
constexpr std::uint64_t kFnvPrime  = 1099511628211ull;

std::uint64_t fnv1a(std::string const& s) {
    std::uint64_t h = kFnvOffset;
    for (unsigned char c : s) {
        h ^= static_cast<std::uint64_t>(c);
        h *= kFnvPrime;
    }
    return h;
}

std::string hex16(std::uint64_t v) {
    static char const* digits = "0123456789abcdef";
    std::string        s(16, '0');
    for (int i = 15; i >= 0; --i) {
        s[static_cast<std::size_t>(i)] = digits[v & 0xF];
        v >>= 4;
    }
    return s;
}

bool is_hex16(std::string const& s) {
    if (s.size() != 16) return false;
    for (char c : s) {
        bool const ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        if (!ok) return false;
    }
    return true;
}

// ---------------- 文件 / JSON 辅助 ----------------

std::string read_text(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) throw RegistryError(ErrorCode::IoError, "无法读取文件: " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::string json_str(js::JsonVal const& o, char const* k, std::string const& def = std::string()) {
    js::JsonVal const& v = o[k];
    return v.type == js::JsonVal::String ? v.strVal : def;
}

std::uint32_t json_u32(js::JsonVal const& o, char const* k, std::uint32_t def = 0) {
    js::JsonVal const& v = o[k];
    if (v.type == js::JsonVal::Uint) return static_cast<std::uint32_t>(v.uVal);
    if (v.type == js::JsonVal::Int) return static_cast<std::uint32_t>(v.iVal);
    return def;
}

// 一条「影响策略」的记录：只保留 objectId 与非 allow 的 protection。
// 字段名 / 顺序 / 类型 / allow 字段都不参与指纹。
struct PolicyEntry {
    std::uint32_t objectId = 0;
    Protection    policy   = Protection::Allow;
};

// 收集 fields + deletedFields 中 protection != Allow 的条目，按 objectId 升序。
std::vector<PolicyEntry> non_allow_policy_entries(TypeRecord const& rec) {
    std::vector<PolicyEntry> v;
    auto add = [&v](FieldRecord const& f) {
        if (f.protection != Protection::Allow) v.push_back({f.objectId, f.protection});
    };
    for (auto const& f : rec.fields) add(f);
    for (auto const& f : rec.deletedFields) add(f);
    std::stable_sort(v.begin(), v.end(), [](PolicyEntry const& a, PolicyEntry const& b) {
        return a.objectId < b.objectId;
    });
    return v;
}

} // namespace

// ============================ 有效策略 ============================

int protection_rank(Protection p) {
    switch (p) {
    case Protection::Allow: return 0;
    case Protection::Ask:   return 1;
    case Protection::Deny:  return 2;
    }
    return 0;
}

Protection effective_field_policy(TypeRecord const& rec, FieldRecord const& field) {
    return field.protection != Protection::Allow ? field.protection : rec.protection;
}

Protection strictest_policy(TypeRecord const& rec) {
    Protection strictest = rec.protection;
    for (auto const& f : rec.fields) {
        Protection const eff = effective_field_policy(rec, f);
        if (protection_rank(eff) > protection_rank(strictest)) strictest = eff;
    }
    return strictest;
}

ChangePlan plan_change(TypeRecord const& rec, std::string const& op,
                       std::string const& fieldName, std::string const& newValue) {
    ChangePlan p;
    p.key = rec.key;
    p.op  = op;

    if (op == "rename-class") {
        p.field    = "";
        p.oldValue = rec.className;
        p.newValue = newValue;
        p.objectId = rec.objectId;
        p.policy   = rec.protection;
        return p;
    }
    if (op == "delete") {
        p.field    = "";
        p.oldValue = rec.key;
        p.newValue = newValue;
        p.objectId = rec.objectId;
        p.policy   = strictest_policy(rec);
        return p;
    }

    bool const fieldOp = op == "rename" || op == "remove" || op == "move" || op == "set-type";
    if (!fieldOp) {
        throw RegistryError(ErrorCode::InvalidArgument, "未知的受保护操作: " + op);
    }
    if (fieldName.empty()) {
        throw RegistryError(ErrorCode::InvalidArgument, "操作 " + op + " 需要 --field <name>");
    }

    FieldRecord const* target = nullptr;
    int                index  = -1;
    for (std::size_t i = 0; i < rec.fields.size(); ++i) {
        if (rec.fields[i].name == fieldName) {
            target = &rec.fields[i];
            index  = static_cast<int>(i);
            break;
        }
    }
    if (target == nullptr) {
        throw RegistryError(ErrorCode::NotFound,
                            "未找到字段: " + rec.key + "." + fieldName + "（sp-type field list " +
                                rec.key + " 查看）");
    }

    p.field    = target->name;
    p.objectId = target->objectId;
    p.policy   = effective_field_policy(rec, *target);

    if (op == "rename") {
        p.oldValue = target->name;
        p.newValue = newValue;
    } else if (op == "remove") {
        p.oldValue = target->name;
        p.newValue = "";
    } else if (op == "move") {
        p.oldValue = std::to_string(index);
        p.newValue = newValue;
    } else {   // set-type
        p.oldValue = target->type;
        p.newValue = newValue;
    }
    return p;
}

std::string change_fingerprint(ChangePlan const& plan) {
    std::string s;
    s += plan.key;
    s += '\0';
    s += plan.field;
    s += '\0';
    s += plan.op;
    s += '\0';
    s += plan.oldValue;
    s += '\0';
    s += plan.newValue;
    s += '\0';
    s += std::to_string(plan.objectId);
    s += '\0';
    s += to_string(plan.policy);
    return hex16(fnv1a(s));
}

// ============================ 提案 ============================

fs::path proposals_dir(fs::path const& registryDir) { return registryDir / ".proposals"; }

fs::path proposal_file(fs::path const& registryDir, std::string const& id) {
    return proposals_dir(registryDir) / (id + ".json");
}

std::vector<Proposal> list_proposals(fs::path const& registryDir) {
    std::vector<Proposal> out;
    fs::path const       dir = proposals_dir(registryDir);
    std::error_code      ec;
    if (!fs::exists(dir, ec)) return out;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file()) continue;
        if (it->path().extension() != ".json") continue;
        try {
            out.push_back(load_proposal(registryDir, it->path().stem().string()));
        } catch (RegistryError const&) {
            // 单条损坏跳过，不拖垮整表
        }
    }
    std::sort(out.begin(), out.end(),
              [](Proposal const& a, Proposal const& b) { return a.id < b.id; });
    return out;
}

Proposal load_proposal(fs::path const& registryDir, std::string const& id) {
    if (!is_hex16(id)) {
        throw RegistryError(ErrorCode::NotFound, "提案 id 非法（应为 16 位小写十六进制）: " + id);
    }
    fs::path const f = proposal_file(registryDir, id);
    std::error_code       ec;
    if (!fs::exists(f, ec)) {
        throw RegistryError(ErrorCode::NotFound, "提案不存在: " + id);
    }

    js::JsonVal j;
    try {
        j = js::JsonVal::parse(read_text(f));
    } catch (RegistryError const&) {
        throw;
    } catch (std::exception const& e) {
        throw RegistryError(ErrorCode::RecordInvalid,
                            "提案 JSON 解析失败: " + f.string() + " (" + e.what() + ")");
    }
    if (j.type != js::JsonVal::Object) {
        throw RegistryError(ErrorCode::RecordInvalid, "提案顶层不是 JSON 对象: " + f.string());
    }

    Proposal p;
    p.id         = id;
    p.key        = json_str(j, "key");
    p.field      = json_str(j, "field");
    p.op         = json_str(j, "op");
    p.oldValue   = json_str(j, "oldValue");
    p.newValue   = json_str(j, "newValue");
    p.objectId   = json_u32(j, "objectId");
    p.policy     = json_str(j, "policy");
    p.reason     = json_str(j, "reason");
    p.status     = json_str(j, "status", "pending");
    p.approvedBy = json_str(j, "approvedBy");
    p.approvedAt = json_str(j, "approvedAt");
    p.createdAt  = json_str(j, "createdAt");

    // 内容与文件名指纹绑定：防止把一个已批准提案复制成另一个 id 来绕过绑定。
    ChangePlan stored;
    stored.key      = p.key;
    stored.op       = p.op;
    stored.field    = p.field;
    stored.oldValue = p.oldValue;
    stored.newValue = p.newValue;
    stored.objectId = p.objectId;
    try {
        stored.policy = protection_from_string(p.policy);
    } catch (std::exception const& e) {
        throw RegistryError(ErrorCode::RecordInvalid, "提案 policy 非法: " + std::string(e.what()));
    }
    if (change_fingerprint(stored) != id) {
        throw RegistryError(ErrorCode::ApprovalMismatch,
                            "提案内容与 id 指纹不一致（文件可能被篡改）: " + id);
    }
    return p;
}

void save_proposal(fs::path const& registryDir, Proposal const& p) {
    js::JsonVal o;
    o["id"]         = js::JsonVal(p.id);
    o["key"]        = js::JsonVal(p.key);
    o["field"]      = js::JsonVal(p.field);
    o["op"]         = js::JsonVal(p.op);
    o["oldValue"]   = js::JsonVal(p.oldValue);
    o["newValue"]   = js::JsonVal(p.newValue);
    o["objectId"]   = js::JsonVal(static_cast<js::u64>(p.objectId));
    o["policy"]     = js::JsonVal(p.policy);
    o["reason"]     = js::JsonVal(p.reason);
    o["status"]     = js::JsonVal(p.status);
    o["approvedBy"] = js::JsonVal(p.approvedBy);
    o["approvedAt"] = js::JsonVal(p.approvedAt);
    o["createdAt"]  = js::JsonVal(p.createdAt);

    atomic_write_file(proposal_file(registryDir, p.id), o.dump(2) + "\n",
                      AtomicVerify::JsonParse);
}

std::string create_proposal(fs::path const& registryDir, ChangePlan const& plan,
                            std::string const& reason) {
    Proposal p;
    p.id         = change_fingerprint(plan);
    p.key        = plan.key;
    p.field      = plan.field;
    p.op         = plan.op;
    p.oldValue   = plan.oldValue;
    p.newValue   = plan.newValue;
    p.objectId   = plan.objectId;
    p.policy     = to_string(plan.policy);
    p.reason     = reason;
    p.status     = "pending";
    p.createdAt  = now_iso8601();
    save_proposal(registryDir, p);
    return p.id;
}

void approve_proposal(fs::path const& registryDir, std::string const& id,
                      std::string const& by) {
    Proposal p = load_proposal(registryDir, id);
    if (p.status != "pending") {
        throw RegistryError(ErrorCode::ChangeRejected,
                            "提案不是 pending，无法批准（当前状态: " + p.status + "）");
    }
    p.status     = "approved";
    p.approvedBy = by;
    p.approvedAt = now_iso8601();
    save_proposal(registryDir, p);
}

void verify_approval(fs::path const& registryDir, std::string const& id,
                     ChangePlan const& plan) {
    if (id != change_fingerprint(plan)) {
        throw RegistryError(ErrorCode::ApprovalMismatch,
                            "批准令牌与本次变更不匹配（令牌绑定的是另一个变更）");
    }
    Proposal p = load_proposal(registryDir, id);   // 不存在 → NotFound（退出码 1）
    if (p.status != "approved") {
        throw RegistryError(ErrorCode::ApprovalMismatch,
                            "批准令牌无效（状态: " + p.status +
                                "；已消费的令牌只能使用一次）");
    }
}

void consume_proposal(fs::path const& registryDir, std::string const& id) {
    Proposal p = load_proposal(registryDir, id);
    p.status = "consumed";
    save_proposal(registryDir, p);
}

// ============================ 策略签署 ============================

fs::path signatures_file(fs::path const& registryDir) {
    return registryDir / "policy-signatures.json";
}

/*
    类型策略指纹（缺陷修复后的定义）：只覆盖「策略本身」，不覆盖字段身份。

        key
        + 类型级 protection 非 allow 时：\0 type:<protection>
        + fields + deletedFields 中所有 protection != Allow 的条目（objectId 升序）：
          \0 <objectId>:<protection>

    因此字段改名 / 调序 / 改类型 / 新增 allow 字段 / 删除字段（墓碑保留 objectId+protection）
    都不改变指纹；只有 protection 值被改、或带非 allow 策略的字段被真实增删才改变指纹。
*/
std::string type_policy_fingerprint(TypeRecord const& rec) {
    std::string s = rec.key;
    if (rec.protection != Protection::Allow) {
        s += '\0';
        s += "type:";
        s += to_string(rec.protection);
    }
    for (auto const& e : non_allow_policy_entries(rec)) {
        s += '\0';
        s += std::to_string(e.objectId);
        s += ':';
        s += to_string(e.policy);
    }
    return hex16(fnv1a(s));
}

// 「全 allow」默认指纹：无类型策略、无非 allow 字段 → 只含 key。
std::string default_policy_fingerprint(TypeRecord const& rec) {
    return hex16(fnv1a(rec.key));
}

SignatureStore load_signatures(fs::path const& registryDir) {
    SignatureStore st;
    fs::path const f = signatures_file(registryDir);
    std::error_code ec;
    if (!fs::exists(f, ec)) return st;

    js::JsonVal j;
    try {
        j = js::JsonVal::parse(read_text(f));
    } catch (std::exception const&) {
        st.corrupt = true;
        return st;
    }
    if (j.type != js::JsonVal::Object || j["signatures"].type != js::JsonVal::Object) {
        st.corrupt = true;
        return st;
    }
    for (auto const& [key, v] : j["signatures"].objVal) {
        if (v.type != js::JsonVal::Object || v["fingerprint"].type != js::JsonVal::String) {
            st.corrupt = true;
            continue;
        }
        SignatureEntry e;
        e.fingerprint = v["fingerprint"].strVal;
        e.signedBy    = json_str(v, "signedBy");
        e.signedAt    = json_str(v, "signedAt");
        st.entries[key] = e;
    }
    return st;
}

void save_signatures(fs::path const& registryDir, SignatureStore const& store) {
    js::JsonVal root;
    root["schemaVersion"] = js::JsonVal(static_cast<js::u64>(1));

    js::JsonVal sigs;
    for (auto const& [key, e] : store.entries) {
        js::JsonVal v;
        v["fingerprint"] = js::JsonVal(e.fingerprint);
        v["signedBy"]    = js::JsonVal(e.signedBy);
        v["signedAt"]    = js::JsonVal(e.signedAt);
        sigs[key]        = std::move(v);
    }
    root["signatures"] = std::move(sigs);

    atomic_write_file(signatures_file(registryDir), root.dump(2) + "\n",
                      AtomicVerify::JsonParse);
}

void sign_type(fs::path const& registryDir, TypeRecord const& rec, std::string const& by) {
    SignatureStore store = load_signatures(registryDir);
    if (store.corrupt) store = SignatureStore{};   // 损坏文件按「空」重建

    SignatureEntry e;
    e.fingerprint = type_policy_fingerprint(rec);
    e.signedBy    = by;
    e.signedAt    = now_iso8601();
    store.entries[rec.key] = e;
    save_signatures(registryDir, store);
}

std::string now_iso8601() {
    std::time_t const t = std::time(nullptr);
    std::tm*          g = std::gmtime(&t);
    if (g == nullptr) return "";
    std::tm tm = *g;
    char    buf[32] = {0};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

} // namespace sp_type