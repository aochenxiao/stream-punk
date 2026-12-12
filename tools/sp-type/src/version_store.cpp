// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    sp-type 版本快照存储实现（T4）

    JSON 复用项目已有的 sp::JsonVal（include/stream-punk/StreamPunkJson.hpp），
    与 registry.cpp 同一套做法，不引入第三方依赖。

    快照落盘内容见决策 DECISION_VERSION_HISTORY.md「决定：采用 B」：

        { "key": "player", "version": 2, "parentVersion": 1, "typeId": 1001,
          "className": "Hero", "index": 2,
          "fields": [ { "name": ..., "type": ..., "defaultValue": ..., "opaqueCpp": ...,
                        "objectId": 1 } ],          // T-42：objectId 可选（>0 才写）
          "allowDrop": ["obsoleteFlag"], "converts": { "legacyScore": "score_v2" } }

    T-42（B2 自动 renames）：字段 objectId 是「设计期身份」，只用来确认相邻版本的改名，
    不参与 sp-migrate 的字节转换；旧快照没有该键时读成 0，导出保守地不产生 renames。

    注意：sp::JsonVal 的对象底层是 std::map，输出字段按字母序排列（JSON 对象顺序无语义）。
*/

#include "sp_type/version_store.hpp"
#include "sp_type/io_util.hpp"   // T-13：版本快照原子替换写

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace sp_type {
namespace {

namespace js = sp;

[[noreturn]] void fail(std::string const& file, std::string const& what) {
    throw std::runtime_error(file + ": " + what);
}

// ---------------- JSON 读取辅助 ----------------

std::string get_string(js::JsonVal const& obj, std::string const& field, std::string const& file) {
    js::JsonVal const& v = obj[field];
    if (v.type != js::JsonVal::String) fail(file, "字段 \"" + field + "\" 缺失或不是字符串");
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

// 可选 u32：缺失 / null / 类型不符一律按 def 处理（T-42：旧快照没有 objectId）。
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

std::vector<std::string> get_string_array(js::JsonVal const& obj, std::string const& field,
                                          std::string const& file) {
    std::vector<std::string> out;
    js::JsonVal const&       v = obj[field];
    if (v.type == js::JsonVal::Null) return out;  // 缺省即空数组
    if (v.type != js::JsonVal::Array) fail(file, "字段 \"" + field + "\" 不是数组");
    for (auto const& e : v.arrVal) {
        if (e.type != js::JsonVal::String) fail(file, "字段 \"" + field + "\" 含非字符串元素");
        out.push_back(e.strVal);
    }
    return out;
}

// ---------------- JSON 序列化辅助 ----------------

js::JsonVal make_string_array(std::vector<std::string> const& v) {
    js::JsonVal a;
    a.type = js::JsonVal::Array;  // 显式置 Array，空数组输出 [] 而不是 null
    for (auto const& s : v) a.arrVal.push_back(js::JsonVal(s));
    return a;
}

/*
    字段 → JSON（版本快照专用）。

    T-42 起**可选**写入字段级 objectId（> 0 才写）：B2 依赖「同一 objectId 在相邻版本
    里换了名字」来确认改名，而快照是导出侧唯一能拿到历史字段的入口。
    - 写：objectId == 0（未分配）时省略，保证手工构造/旧格式快照字节不变。
    - 读：缺失按 0 处理（T-42 之前发布的快照没有该键），导出时保守地不产生 renames。
    - objectId 仍不进 sp-migrate 存档、不进生成物、不进数据转换路径。

    其余 4 个基础键（name/type/defaultValue/opaqueCpp）保持 T11 契约不变。
*/
js::JsonVal fields_to_json(std::vector<FieldRecord> const& fs) {
    js::JsonVal a;
    a.type = js::JsonVal::Array;
    for (auto const& f : fs) {
        js::JsonVal fo;
        fo["name"]         = js::JsonVal(f.name);
        fo["type"]         = js::JsonVal(f.type);
        fo["defaultValue"] = js::JsonVal(f.defaultValue);
        fo["opaqueCpp"]    = js::JsonVal(f.opaqueCpp);
        if (f.objectId != 0) {
            fo["objectId"] = js::JsonVal(static_cast<js::u64>(f.objectId));
        }
        a.arrVal.push_back(std::move(fo));
    }
    return a;
}

std::vector<FieldRecord> fields_from_json(js::JsonVal const& o, std::string const& file) {
    std::vector<FieldRecord> fs;
    js::JsonVal const&       arr = o["fields"];
    if (arr.type != js::JsonVal::Array) fail(file, "字段 \"fields\" 缺失或不是数组");
    for (auto const& e : arr.arrVal) {
        if (e.type != js::JsonVal::Object) fail(file, "\"fields\" 元素不是对象");
        FieldRecord          f;
        std::string          name = file;  // 每个字段都带上下文，出错好定位
        js::JsonVal const&   n    = e["name"];
        if (n.type != js::JsonVal::String) fail(file, "\"fields[].name\" 缺失或不是字符串");
        name          = file + "#" + n.strVal;
        f.name        = n.strVal;
        f.type        = get_string(e, "type", name);
        js::JsonVal const& d = e["defaultValue"];
        if (d.type == js::JsonVal::String) f.defaultValue = d.strVal;
        js::JsonVal const& op = e["opaqueCpp"];
        f.opaqueCpp           = (op.type == js::JsonVal::Bool) ? op.bVal : false;
        // T-42：可选字段身份；旧快照没有该键 -> 0（导出时 renames 保守为空）。
        f.objectId            = get_u32_or(e, "objectId", 0);
        fs.push_back(std::move(f));
    }
    return fs;
}

std::string read_file(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) throw std::runtime_error("无法读取版本快照: " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// 文件名（不含扩展名）是否为纯十进制正整数
bool parse_version_name(std::string const& stem, std::uint32_t& out) {
    if (stem.empty() || stem.size() > 10) return false;
    for (char c : stem) {
        if (c < '0' || c > '9') return false;
    }
    unsigned long long v = 0;
    try {
        v = std::stoull(stem);
    } catch (std::exception const&) {
        return false;
    }
    if (v == 0 || v > 0xFFFFFFFFull) return false;
    out = static_cast<std::uint32_t>(v);
    return true;
}

} // namespace

// ---------------- 字段差异 ----------------

FieldDiff diff_fields(std::vector<FieldRecord> const& from, std::vector<FieldRecord> const& to) {
    FieldDiff d;

    std::map<std::string, std::size_t> fromIdx, toIdx;
    for (std::size_t i = 0; i < from.size(); ++i) fromIdx[from[i].name] = i;
    for (std::size_t j = 0; j < to.size(); ++j) toIdx[to[j].name] = j;

    std::set<std::string> removedSet, addedSet;
    for (auto const& f : from) {
        if (!toIdx.count(f.name)) removedSet.insert(f.name);
    }
    for (auto const& f : to) {
        if (!fromIdx.count(f.name)) addedSet.insert(f.name);
    }

    // 改名候选：旧名在下标 i 消失，且 to[i] 是同下标新出现的名字（决策 §语义 6）。
    // 只认「同位置 + 同类型 + 同默认值」：否则「删掉一个字段、同一位置又加一个」会被误判成
    // 改名，从而绕过 --allow-drop / --convert 校验。改名同时改类型时退化为「删除+新增」，
    // 需要显式声明——错在保守一侧，不会漏校验。
    // shortcut: 改名 + 改类型/默认值会呈现为删除+新增，需要 --allow-drop / --convert。
    //           根治身份已就绪：T-42 起版本快照会记录字段 objectId（见本文件 fields_to_json），
    //           `同 id 出现在两个位置`就是**观察到的改名**，不再是猜测。但 diff_fields 同时
    //           服务于 publish 的 --allow-drop/--convert 校验，切换判定会改变既有校验语义，
    //           不在 T-42 范围内；export-meta 的 renames 已改用 compute_renames 按 id 推导。
    //           在 diff_fields 切换前保持现状：退化为删除+新增，错在保守一侧。
    std::vector<bool> toMatched(to.size(), false);
    for (std::size_t i = 0; i < from.size() && i < to.size(); ++i) {
        std::string const& oldName = from[i].name;
        std::string const& newName = to[i].name;
        if (!removedSet.count(oldName) || !addedSet.count(newName)) continue;
        if (toMatched[i]) continue;
        if (from[i].type != to[i].type || from[i].defaultValue != to[i].defaultValue) continue;
        d.renamed.push_back({oldName, newName});
        removedSet.erase(oldName);
        addedSet.erase(newName);
        toMatched[i] = true;
    }

    // 真正的新增 / 删除保持各自源顺序，便于输出稳定
    for (auto const& f : from) {
        if (removedSet.count(f.name)) d.removed.push_back(f.name);
    }
    for (auto const& f : to) {
        if (addedSet.count(f.name)) d.added.push_back(f.name);
    }

    // 两侧都存在的字段：类型 / 默认值变化。位置变化单独按「相对顺序」判断，
    // 否则增删字段引起的下标位移会被误报成顺序调整。
    std::vector<std::string> commonFrom, commonTo;
    for (auto const& f : from) {
        if (toIdx.count(f.name)) commonFrom.push_back(f.name);
    }
    for (auto const& f : to) {
        if (fromIdx.count(f.name)) commonTo.push_back(f.name);
    }
    std::map<std::string, std::size_t> toRank;
    for (std::size_t k = 0; k < commonTo.size(); ++k) toRank[commonTo[k]] = k;

    for (std::size_t k = 0; k < commonFrom.size(); ++k) {
        std::string const& name = commonFrom[k];
        std::size_t const  i    = fromIdx[name];
        std::size_t const  j    = toIdx[name];
        if (from[i].type != to[j].type) d.retyped.push_back({name, from[i].type, to[j].type});
        if (from[i].defaultValue != to[j].defaultValue) d.redefaulted.push_back(name);
        if (toRank[name] != k) d.moved.push_back(name);
    }
    return d;
}

SnapshotDiff diff_snapshots_by_id(std::vector<FieldRecord> const& from,
                                  std::vector<FieldRecord> const& to) {
    SnapshotDiff d;
    std::size_t const npos = static_cast<std::size_t>(-1);

    std::map<std::uint32_t, std::size_t> fromById;
    std::map<std::string, std::size_t>   fromByName;
    for (std::size_t i = 0; i < from.size(); ++i) {
        fromByName.emplace(from[i].name, i);
        if (from[i].objectId != 0) fromById.emplace(from[i].objectId, i);
    }

    std::vector<std::size_t> toFrom(to.size(), npos);  // to 下标 -> from 下标
    std::vector<bool>        fromUsed(from.size(), false);

    for (std::size_t j = 0; j < to.size(); ++j) {
        FieldRecord const& b = to[j];
        std::size_t        fi = npos;

        if (b.objectId != 0) {
            auto const it = fromById.find(b.objectId);
            if (it != fromById.end() && !fromUsed[it->second]) fi = it->second;
        }
        if (fi == npos) {
            // 名字兜底只用于「至少一侧没有身份」的场景（T-42 之前的旧快照）。
            // 两侧都有身份但 id 不同 → 是两个不同字段，不能按名字硬配。
            auto const it = fromByName.find(b.name);
            if (it != fromByName.end() && !fromUsed[it->second] &&
                (from[it->second].objectId == 0 || b.objectId == 0)) {
                fi = it->second;
            }
        }
        if (fi == npos) {
            d.added.push_back(b.name);
            continue;
        }

        fromUsed[fi] = true;
        toFrom[j]    = fi;
        FieldRecord const& a = from[fi];
        if (a.name != b.name) d.renamed.emplace_back(a.name, b.name);
        if (a.type != b.type) d.typeChanged.push_back({b.name, a.type, b.type});
    }
    for (std::size_t i = 0; i < from.size(); ++i) {
        if (!fromUsed[i]) d.removed.push_back(from[i].name);
    }

    // 调序：只在「两侧都匹配上」的字段之间看相对顺序，避免增删字段造成下标整体位移被误报。
    // 输出仍给绝对下标（fromIndex / toIndex），便于 UI 直接展示。
    std::vector<std::size_t> matchedTo;  // 按 to 顺序保存匹配上的 to 下标
    for (std::size_t j = 0; j < to.size(); ++j) {
        if (toFrom[j] != npos) matchedTo.push_back(j);
    }
    for (std::size_t k = 0; k < matchedTo.size(); ++k) {
        std::size_t const j  = matchedTo[k];
        std::size_t const fi = toFrom[j];
        std::size_t       rankFrom = 0;
        for (std::size_t m = 0; m < matchedTo.size(); ++m) {
            if (toFrom[matchedTo[m]] < fi) ++rankFrom;
        }
        if (rankFrom != k) d.reordered.push_back({to[j].name, fi, j});
    }

    // 确定性输出：全部按名字升序（renamed 按旧名）。
    std::sort(d.added.begin(), d.added.end());
    std::sort(d.removed.begin(), d.removed.end());
    std::sort(d.renamed.begin(), d.renamed.end());
    std::sort(d.typeChanged.begin(), d.typeChanged.end(),
              [](SnapshotDiff::TypeChange const& a, SnapshotDiff::TypeChange const& b) {
                  return a.name < b.name;
              });
    std::sort(d.reordered.begin(), d.reordered.end(),
              [](SnapshotDiff::Move const& a, SnapshotDiff::Move const& b) {
                  return a.name < b.name;
              });
    return d;
}

bool is_builtin_safe_convert(std::string const& from, std::string const& to) {
    struct Int {
        bool        isSigned;
        unsigned    bits;
    };
    auto lookup = [](std::string const& s) -> Int {
        static std::map<std::string, Int> const table = {
            {"i8", {true, 8}},   {"i16", {true, 16}}, {"i32", {true, 32}}, {"i64", {true, 64}},
            {"u8", {false, 8}},  {"u16", {false, 16}}, {"u32", {false, 32}}, {"u64", {false, 64}},
            {"Sz", {false, 32}},
        };
        auto it = table.find(s);
        return it == table.end() ? Int{false, 0} : it->second;
    };
    Int a = lookup(from), b = lookup(to);
    // 未知类型名（自定义 C++ 原文）、跨符号族、同宽改名都不是「安全自动转换」
    if (a.bits == 0 || b.bits == 0) return false;
    if (a.isSigned != b.isSigned) return false;
    return b.bits > a.bits;
}

// ---------------- VersionStore ----------------

VersionStore::VersionStore(fs::path versionsDir) : dir_(std::move(versionsDir)) {}

fs::path VersionStore::dir_for(std::string_view key) const {
    return dir_ / std::string(key);
}

fs::path VersionStore::path_for(std::string_view key, std::uint32_t version) const {
    return dir_for(key) / (std::to_string(version) + ".json");
}

bool VersionStore::exists(std::string_view key, std::uint32_t version) const {
    std::error_code ec;
    return fs::exists(path_for(key, version), ec);
}

std::vector<std::uint32_t> VersionStore::versions(std::string_view key) const {
    std::vector<std::uint32_t> out;
    std::error_code            ec;
    fs::path const             d = dir_for(key);
    if (!fs::is_directory(d, ec)) return out;
    for (auto const& e : fs::directory_iterator(d, ec)) {
        if (!e.is_regular_file()) continue;
        std::string const name = e.path().filename().string();
        if (name.size() <= 5 || name.compare(name.size() - 5, 5, ".json") != 0) continue;
        std::uint32_t v = 0;
        if (parse_version_name(name.substr(0, name.size() - 5), v)) out.push_back(v);
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::uint32_t VersionStore::latest(std::string_view key) const {
    auto vs = versions(key);
    return vs.empty() ? 0u : vs.back();
}

VersionSnapshot VersionStore::load(std::string_view key, std::uint32_t version) const {
    fs::path const    p = path_for(key, version);
    std::error_code   ec;
    if (!fs::exists(p, ec)) {
        throw std::runtime_error("未找到版本快照: " + std::string(key) + " 版本 " +
                                 std::to_string(version) + "（" + p.string() + "）");
    }
    return from_json(read_file(p), p.string());
}

void VersionStore::append(VersionSnapshot const& snap) const {
    if (snap.key.empty()) throw std::runtime_error("版本快照缺少 key");
    if (snap.version == 0) throw std::runtime_error("版本快照缺少 version");

    fs::path        p = path_for(snap.key, snap.version);
    std::error_code ec;
    // 只追加、不覆盖（计划 §14.7「元数据不可删」）
    if (fs::exists(p, ec)) {
        throw std::runtime_error("版本已存在，拒绝覆盖: " + snap.key + " 版本 " +
                                 std::to_string(snap.version) + "（" + p.string() + "）");
    }
    fs::create_directories(p.parent_path(), ec);
    if (ec) throw std::runtime_error("创建版本目录失败: " + p.parent_path().string());

    // T-13：原子替换写；失败抛 IoRetryable 且不留下半截快照（元数据不可删，更不能写坏）
    atomic_write_file(p, to_json(snap) + "\n", AtomicVerify::JsonParse);
}

VersionSnapshot VersionStore::snapshot_of(TypeRecord const& rec, std::uint32_t parentVersion,
                                          std::uint32_t index, std::vector<std::string> allowDrop,
                                          std::map<std::string, std::string> converts) {
    VersionSnapshot s;
    s.key           = rec.key;
    s.version       = rec.currentVersion;
    s.parentVersion = parentVersion;
    s.typeId        = rec.typeId;
    s.className     = rec.className;
    s.index         = index;
    s.fields        = rec.fields;
    s.allowDrop     = std::move(allowDrop);
    s.converts      = std::move(converts);
    return s;
}

std::string VersionStore::to_json(VersionSnapshot const& snap) {
    js::JsonVal o;
    o["key"]           = js::JsonVal(snap.key);
    o["version"]       = js::JsonVal(static_cast<js::u64>(snap.version));
    o["parentVersion"] = js::JsonVal(static_cast<js::u64>(snap.parentVersion));
    o["typeId"]        = js::JsonVal(static_cast<js::u64>(snap.typeId));
    o["className"]     = js::JsonVal(snap.className);
    o["index"]         = js::JsonVal(static_cast<js::u64>(snap.index));
    o["fields"]        = fields_to_json(snap.fields);
    o["allowDrop"]     = make_string_array(snap.allowDrop);

    js::JsonVal conv;
    conv.type = js::JsonVal::Object;
    for (auto const& [field, rule] : snap.converts) {
        conv[field] = js::JsonVal(rule);
    }
    o["converts"] = std::move(conv);
    return o.dump(2);
}

VersionSnapshot VersionStore::from_json(std::string const& text, std::string const& file) {
    js::JsonVal j;
    try {
        j = js::JsonVal::parse(text);
    } catch (std::exception const& e) {
        fail(file, std::string("JSON 解析失败: ") + e.what());
    }
    if (j.type != js::JsonVal::Object) fail(file, "顶层不是 JSON 对象");

    VersionSnapshot s;
    s.key           = get_string(j, "key", file);
    s.version       = get_u32(j, "version", file);
    s.parentVersion = get_u32(j, "parentVersion", file);
    s.typeId        = get_u32(j, "typeId", file);
    s.className     = get_string(j, "className", file);
    s.index         = get_u32(j, "index", file);
    s.fields        = fields_from_json(j, file);
    s.allowDrop     = get_string_array(j, "allowDrop", file);

    js::JsonVal const& conv = j["converts"];
    if (conv.type != js::JsonVal::Null) {
        if (conv.type != js::JsonVal::Object) fail(file, "字段 \"converts\" 不是对象");
        for (auto const& [field, rule] : conv.objVal) {
            if (rule.type != js::JsonVal::String) {
                fail(file, "\"converts." + field + "\" 不是字符串");
            }
            s.converts[field] = rule.strVal;
        }
    }
    return s;
}

} // namespace sp_type
