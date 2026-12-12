// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    T-40 只读路由实现（任务书 §3）

    只调用 Core / VersionStore / protection 的读取接口：
      - CoreApi::load_all_types / get_type / validate_registry / paths / root
      - VersionStore::versions（只读目录列表）
      - effective_field_policy / type_policy_fingerprint / default_policy_fingerprint /
        load_signatures
      - read_schema_version（探测旧格式登记文件）

    没有任何写路径；非 GET 一律 405。
*/

#include "sp_type_gui/api.hpp"

#include "web_index.hpp"

#include "sp_type/error_code.hpp"
#include "sp_type/model.hpp"
#include "sp_type/protection.hpp"
#include "sp_type/registry.hpp"
#include "sp_type/version_store.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <cstdint>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

namespace sp_type_gui {

namespace {

namespace fs = std::filesystem;

using sp_type::FieldRecord;
using sp_type::SnapshotDiff;
using sp_type::TypeRecord;

GuiReply json_reply(int status, sp::JsonVal const& body) {
    return GuiReply{status, "application/json; charset=utf-8", body.dump()};
}

GuiReply error_reply(int status, std::string const& code, std::string const& message = std::string()) {
    sp::JsonVal o;
    o["ok"]    = false;
    o["code"]  = code;
    if (!message.empty()) o["message"] = message;
    return json_reply(status, o);
}

sp::JsonVal to_string_array(std::vector<std::string> const& items) {
    sp::JsonVal arr;
    arr.type = sp::JsonVal::Array;
    for (auto const& s : items) arr.arrVal.push_back(sp::JsonVal(s));
    return arr;
}

sp::JsonVal type_summary(TypeRecord const& rec) {
    sp::JsonVal o;
    o["key"]            = rec.key;
    o["typeId"]         = static_cast<std::uint64_t>(rec.typeId);
    o["className"]      = rec.className;
    o["status"]         = std::string(sp_type::to_string(rec.status));
    o["protection"]     = std::string(sp_type::to_string(rec.protection));
    o["objectId"]       = static_cast<std::uint64_t>(rec.objectId);
    o["currentVersion"] = static_cast<std::uint64_t>(rec.currentVersion);
    o["fieldCount"]     = static_cast<std::uint64_t>(rec.fields.size());
    sp::JsonVal aliases;
    aliases.type = sp::JsonVal::Array;
    for (auto const& a : rec.aliases) aliases.arrVal.push_back(sp::JsonVal(a));
    o["aliases"] = aliases;
    return o;
}

sp::JsonVal field_json(TypeRecord const& rec, FieldRecord const& f, std::size_t index,
                       bool with_effective) {
    sp::JsonVal o;
    o["index"]        = static_cast<std::uint64_t>(index);
    o["name"]         = f.name;
    o["type"]         = f.type;
    o["defaultValue"] = f.defaultValue;
    o["opaqueCpp"]    = f.opaqueCpp;
    o["objectId"]     = static_cast<std::uint64_t>(f.objectId);
    o["protection"]   = std::string(sp_type::to_string(f.protection));
    if (with_effective) {
        o["effectiveProtection"] =
            std::string(sp_type::to_string(sp_type::effective_field_policy(rec, f)));
    }
    return o;
}

// 一次工作区快照：类型列表 + 问题 + 旧格式计数。只读。
struct Report {
    std::vector<TypeRecord> recs;
    std::vector<std::string> problems;
    std::vector<std::string> warnings;
    std::uint64_t            legacyCount = 0;
    bool                     loaded      = false;
};

// 签署判定与 CLI check 同源：默认策略跳过；非默认必须有匹配指纹的签署。
void append_signature_problems(sp_type::CoreApi const& core, Report& rep) {
    sp_type::SignatureStore const sigs = sp_type::load_signatures(core.paths().registryDir);
    if (sigs.corrupt) {
        rep.problems.push_back(
            "策略签署文件无效（registry/policy-signatures.json），请修正或重新 ratify");
        return;
    }
    for (auto const& rec : rep.recs) {
        std::string const fp  = sp_type::type_policy_fingerprint(rec);
        std::string const def = sp_type::default_policy_fingerprint(rec);
        if (fp == def) continue;
        auto it = sigs.entries.find(rec.key);
        if (it == sigs.entries.end() || it->second.fingerprint != fp) {
            rep.problems.push_back("策略变更未签署: " + rec.key +
                                   "（运行 sp-type ratify --by <签署人>）");
        }
    }
}

void append_legacy_info(sp_type::CoreApi const& core, Report& rep) {
    std::error_code ec;
    fs::path const  typesDir = core.paths().typesDir;
    if (!fs::is_directory(typesDir, ec)) return;
    for (auto const& entry : fs::directory_iterator(typesDir, ec)) {
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".json") continue;
        try {
            if (sp_type::read_schema_version(entry.path()) != sp_type::kSchemaVersion) {
                ++rep.legacyCount;
            }
        } catch (std::exception const& e) {
            rep.problems.push_back(e.what());
        }
    }
    if (rep.legacyCount > 0) {
        rep.warnings.push_back("存在 " + std::to_string(rep.legacyCount) +
                               " 个旧格式登记文件（schemaVersion < " +
                               std::to_string(sp_type::kSchemaVersion) +
                               "），可运行 sp-type migrate 升级");
    }
}

// 只读取；任何异常都变成 problems，不让 GUI 整屏崩掉。
Report collect_report(sp_type::CoreApi const& core) {
    Report rep;
    auto   all = core.load_all_types();
    if (!all.ok()) {
        rep.problems.push_back(all.error.message);
        return rep;
    }
    rep.recs   = all.value;
    rep.loaded = true;

    try {
        for (auto const& e : core.validate_registry()) rep.problems.push_back(e.to_string());
    } catch (std::exception const& e) {
        rep.problems.push_back("全量校验失败: " + std::string(e.what()));
    }

    append_legacy_info(core, rep);
    append_signature_problems(core, rep);
    return rep;
}

GuiReply handle_status(sp_type::CoreApi const& core) {
    Report rep = collect_report(core);

    sp::JsonVal o;
    o["ok"]            = true;
    // generic_string()：Windows 下统一成正斜杠，避免和 /api/workspaces 的
    // current 用不同分隔符表示同一路径（前端比对「当前方案」会失败）。
    o["root"]          = core.root().generic_string();
    o["schemaVersion"] = static_cast<std::uint64_t>(sp_type::kSchemaVersion);
    o["typeCount"]     = static_cast<std::uint64_t>(rep.recs.size());
    o["legacyCount"]   = rep.legacyCount;
    o["problems"]      = to_string_array(rep.problems);
    return json_reply(200, o);
}

GuiReply handle_types(sp_type::CoreApi const& core) {
    auto all = core.load_all_types();
    if (!all.ok()) return error_reply(500, "ReadFailed", all.error.message);

    sp::JsonVal arr;
    arr.type = sp::JsonVal::Array;
    for (auto const& rec : all.value) arr.arrVal.push_back(type_summary(rec));

    sp::JsonVal o;
    o["ok"]    = true;
    o["types"] = arr;
    return json_reply(200, o);
}

GuiReply handle_type_detail(sp_type::CoreApi const& core, std::string const& key) {
    auto found = core.get_type(key);
    if (!found.ok()) {
        if (found.error.code == sp_type::ErrorCode::NotFound) {
            return error_reply(404, "NotFound", found.error.message);
        }
        return error_reply(500, "ReadFailed", found.error.message);
    }
    TypeRecord const& rec = found.value;

    sp::JsonVal fields;
    fields.type = sp::JsonVal::Array;
    for (std::size_t i = 0; i < rec.fields.size(); ++i) {
        fields.arrVal.push_back(field_json(rec, rec.fields[i], i, true));
    }

    sp::JsonVal deleted;
    deleted.type = sp::JsonVal::Array;
    for (std::size_t i = 0; i < rec.deletedFields.size(); ++i) {
        deleted.arrVal.push_back(field_json(rec, rec.deletedFields[i], i, false));
    }

    sp_type::VersionStore const store(core.paths().versionsDir);
    sp::JsonVal                 versions;
    versions.type = sp::JsonVal::Array;
    for (std::uint32_t v : store.versions(rec.key)) {
        versions.arrVal.push_back(sp::JsonVal(static_cast<std::uint64_t>(v)));
    }

    std::string const fp  = sp_type::type_policy_fingerprint(rec);
    std::string const def = sp_type::default_policy_fingerprint(rec);
    bool const        isDefault = (fp == def);

    std::string signedBy;
    std::string signedAt;
    bool        signedOk = isDefault;   // 默认策略不需要签署
    sp_type::SignatureStore const sigs = sp_type::load_signatures(core.paths().registryDir);
    if (!sigs.corrupt) {
        auto it = sigs.entries.find(rec.key);
        if (it != sigs.entries.end()) {
            signedBy = it->second.signedBy;
            signedAt = it->second.signedAt;
            if (!isDefault && it->second.fingerprint == fp) signedOk = true;
        }
    }

    sp::JsonVal policy;
    policy["fingerprint"] = fp;
    policy["default"]     = isDefault;
    policy["signed"]      = signedOk;
    policy["signedBy"]    = signedBy;
    policy["signedAt"]    = signedAt;

    sp::JsonVal o;
    o["ok"]            = true;
    o["type"]          = type_summary(rec);
    o["fields"]        = fields;
    o["deletedFields"] = deleted;
    o["versions"]      = versions;
    o["policy"]        = policy;
    return json_reply(200, o);
}

// ---------------- T-44：版本差异（只读） ----------------

std::string query_value(std::string const& query, std::string const& name) {
    std::size_t pos = 0;
    while (pos < query.size()) {
        std::size_t end = query.find('&', pos);
        if (end == std::string::npos) end = query.size();
        std::string const item = query.substr(pos, end - pos);
        std::size_t const eq   = item.find('=');
        if (eq != std::string::npos && item.substr(0, eq) == name) return item.substr(eq + 1);
        pos = end + 1;
    }
    return {};
}

bool parse_version(std::string const& s, std::uint32_t& out) {
    if (s.empty() || s.size() > 10) return false;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
    }
    unsigned long long v = 0;
    try {
        v = std::stoull(s);
    } catch (std::exception const&) {
        return false;
    }
    if (v == 0 || v > 0xFFFFFFFFull) return false;
    out = static_cast<std::uint32_t>(v);
    return true;
}

sp::JsonVal renamed_json(SnapshotDiff const& d) {
    sp::JsonVal arr;
    arr.type = sp::JsonVal::Array;
    for (auto const& [from, to] : d.renamed) {
        sp::JsonVal e;
        e["from"] = from;
        e["to"]   = to;
        arr.arrVal.push_back(std::move(e));
    }
    return arr;
}

sp::JsonVal type_changed_json(SnapshotDiff const& d) {
    sp::JsonVal arr;
    arr.type = sp::JsonVal::Array;
    for (auto const& t : d.typeChanged) {
        sp::JsonVal e;
        e["name"] = t.name;
        e["from"] = t.fromType;
        e["to"]   = t.toType;
        arr.arrVal.push_back(std::move(e));
    }
    return arr;
}

sp::JsonVal reordered_json(SnapshotDiff const& d) {
    sp::JsonVal arr;
    arr.type = sp::JsonVal::Array;
    for (auto const& m : d.reordered) {
        sp::JsonVal e;
        e["name"]      = m.name;
        e["fromIndex"] = static_cast<std::uint64_t>(m.fromIndex);
        e["toIndex"]   = static_cast<std::uint64_t>(m.toIndex);
        arr.arrVal.push_back(std::move(e));
    }
    return arr;
}

// GET /api/types/<key>/diff?from=N&to=<M|current>
GuiReply handle_type_diff(sp_type::CoreApi const& core, std::string const& key,
                          std::string const& query) {
    auto found = core.get_type(key);
    if (!found.ok()) {
        if (found.error.code == sp_type::ErrorCode::NotFound) {
            return error_reply(404, "NotFound", found.error.message);
        }
        return error_reply(500, "ReadFailed", found.error.message);
    }
    TypeRecord const& rec = found.value;

    std::string const fromRaw = query_value(query, "from");
    std::string const toRaw   = query_value(query, "to");
    if (fromRaw.empty()) {
        return error_reply(400, "InvalidArgument", "缺少参数 from（版本号）");
    }

    std::uint32_t fromVersion = 0;
    if (!parse_version(fromRaw, fromVersion)) {
        return error_reply(400, "InvalidArgument", "from 必须是正整数版本号，收到 \"" + fromRaw + "\"");
    }

    sp_type::VersionStore const store(core.paths().versionsDir);
    if (!store.exists(key, fromVersion)) {
        return error_reply(400, "InvalidArgument",
                           "版本不存在: " + key + " from=" + std::to_string(fromVersion));
    }

    std::vector<FieldRecord> fromFields;
    try {
        fromFields = store.load(key, fromVersion).fields;
    } catch (std::exception const& e) {
        return error_reply(500, "ReadFailed", e.what());
    }

    std::vector<FieldRecord> toFields;
    bool                     toIsCurrent = toRaw.empty() || toRaw == "current";
    std::uint32_t            toVersion   = 0;
    if (toIsCurrent) {
        toFields = rec.fields;
    } else {
        if (!parse_version(toRaw, toVersion)) {
            return error_reply(400, "InvalidArgument",
                               "to 必须是正整数版本号或 current，收到 \"" + toRaw + "\"");
        }
        if (!store.exists(key, toVersion)) {
            return error_reply(400, "InvalidArgument",
                               "版本不存在: " + key + " to=" + std::to_string(toVersion));
        }
        try {
            toFields = store.load(key, toVersion).fields;
        } catch (std::exception const& e) {
            return error_reply(500, "ReadFailed", e.what());
        }
    }

    SnapshotDiff const diff = sp_type::diff_snapshots_by_id(fromFields, toFields);

    sp::JsonVal o;
    o["ok"]          = true;
    o["from"]        = static_cast<std::uint64_t>(fromVersion);
    o["to"]          = toIsCurrent ? sp::JsonVal("current")
                                   : sp::JsonVal(static_cast<std::uint64_t>(toVersion));
    o["added"]       = to_string_array(diff.added);
    o["removed"]     = to_string_array(diff.removed);
    o["renamed"]     = renamed_json(diff);
    o["typeChanged"] = type_changed_json(diff);
    o["reordered"]   = reordered_json(diff);
    return json_reply(200, o);
}

GuiReply handle_check(sp_type::CoreApi const& core) {
    Report rep = collect_report(core);

    sp::JsonVal o;
    o["ok"]          = rep.problems.empty();
    o["problems"]    = to_string_array(rep.problems);
    o["warnings"]    = to_string_array(rep.warnings);
    o["legacyCount"] = rep.legacyCount;
    return json_reply(200, o);
}

// 列出可用「方案」（含 registry/ 的工作区目录）：扫描当前 root 的父目录下一层。
// 注意：路径一律用 generic_string() 输出（正斜杠），否则前端拿 current 与列表项
// 直接比较会因反斜杠/正斜杠混用而永远不相等。
GuiReply handle_workspaces(sp_type::CoreApi const& core) {
    sp::JsonVal arr;
    arr.type = sp::JsonVal::Array;

    fs::path const parent = core.root().parent_path();
    std::error_code      ec;
    if (fs::exists(parent, ec) && fs::is_directory(parent, ec)) {
        for (fs::directory_iterator it(parent, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_directory()) continue;
            fs::path const candidate = it->path();
            std::error_code       rec;
            if (!fs::is_directory(candidate / "registry", rec)) continue;

            sp::JsonVal w;
            w["root"] = candidate.generic_string();
            w["name"] = candidate.filename().string();
            arr.arrVal.push_back(w);
        }
    }

    sp::JsonVal o;
    o["ok"]        = true;
    o["current"]   = core.root().generic_string();
    o["workspaces"] = arr;
    return json_reply(200, o);
}

// 列出当前工作区的待审批提案。
GuiReply handle_proposals(sp_type::CoreApi const& core) {
    std::vector<sp_type::Proposal> const proposals =
        sp_type::list_proposals(core.paths().registryDir);

    sp::JsonVal arr;
    arr.type = sp::JsonVal::Array;
    for (auto const& p : proposals) {
        sp::JsonVal j;
        j["id"]         = p.id;
        j["key"]        = p.key;
        j["field"]      = p.field;
        j["op"]         = p.op;
        j["oldValue"]   = p.oldValue;
        j["newValue"]   = p.newValue;
        j["reason"]     = p.reason;
        j["status"]     = p.status;
        j["approvedBy"] = p.approvedBy;
        j["createdAt"]  = p.createdAt;
        arr.arrVal.push_back(j);
    }

    sp::JsonVal o;
    o["ok"]        = true;
    o["proposals"] = arr;
    return json_reply(200, o);
}

} // namespace

GuiReply handle_request(sp_type::CoreApi const& core, std::string const& method,
                        std::string const& target) {
    if (method != "GET") return error_reply(405, "MethodNotAllowed");

    std::size_t const qmark = target.find('?');
    std::string const path  = target.substr(0, qmark);
    std::string const query = qmark == std::string::npos ? std::string() : target.substr(qmark + 1);

    if (path == "/") return GuiReply{200, "text/html; charset=utf-8", web_index_html()};
    if (path == "/api/status") return handle_status(core);
    if (path == "/api/types") return handle_types(core);
    if (path == "/api/check") return handle_check(core);
    if (path == "/api/workspaces") return handle_workspaces(core);
    if (path == "/api/proposals") return handle_proposals(core);

    std::string const prefix = "/api/types/";
    if (path.rfind(prefix, 0) == 0 && path.size() > prefix.size()) {
        std::string const rest  = path.substr(prefix.size());
        std::size_t const slash = rest.find('/');
        if (slash == std::string::npos) return handle_type_detail(core, rest);

        std::string const key = rest.substr(0, slash);
        std::string const sub = rest.substr(slash + 1);
        if (!key.empty() && sub == "diff") return handle_type_diff(core, key, query);
        return error_reply(404, "NotFound");
    }

    return error_reply(404, "NotFound");
}

} // namespace sp_type_gui
