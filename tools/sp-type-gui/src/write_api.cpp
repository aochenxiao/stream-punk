// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    T-41 受控写接口实现（任务书 §3）

    核心约束：**不复制任何业务规则**。
    本文件只做「HTTP 安全校验 → JSON 参数 → CLI argv → run_cli() → 退出码映射」，
    保护策略、写锁（registry/.lock）、提案/审批、一次性令牌、签署、原子写全部由
    sp_type::run_cli() 这条与 CLI 完全相同的路径完成。

    审计（registry/.audit.jsonl）是唯一的本文件写入，且只在命令成功且非 dryRun 时追加。
    shortcut: 服务器是单线程串行 accept（见 main.cpp），因此追加不需要跨进程锁；
    同一工作区若同时有另一个 CLI 进程写，审计行仍以单次 O_APPEND 写入，不会相互覆盖，
    但顺序可能与业务提交顺序不同——审计只用于追溯，不作为事务日志。
*/

#include "sp_type_gui/write_api.hpp"

#include "sp_type/cli.hpp"
#include "sp_type/protection.hpp"   // now_iso8601

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace sp_type_gui {

namespace {

namespace fs = std::filesystem;
using sp::JsonVal;

constexpr std::size_t kMaxBodyBytes = 64 * 1024;

WriteReply json_reply(int status, JsonVal const& body) {
    return WriteReply{status, body.dump()};
}

WriteReply error_reply(int status, char const* code, std::string const& message = std::string()) {
    JsonVal o;
    o["ok"]   = false;
    o["code"] = code;
    if (!message.empty()) o["message"] = message;
    return json_reply(status, o);
}

std::string trim(std::string const& s) {
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

bool non_blank(std::string const& s) { return !trim(s).empty(); }

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// JSON 值 → argv 文本：字符串原样；数字转十进制；其他（对象/数组/null）为空。
std::string text_of(JsonVal const& v) {
    switch (v.type) {
    case JsonVal::String: return v.strVal;
    case JsonVal::Int: return std::to_string(v.iVal);
    case JsonVal::Uint: return std::to_string(v.uVal);
    case JsonVal::Float: {
        std::ostringstream ss;
        ss << v.fVal;
        return ss.str();
    }
    case JsonVal::Bool: return v.bVal ? "true" : "false";
    default: return {};
    }
}

std::string param(JsonVal const& body, char const* name) { return text_of(body[name]); }

// 首 3 行非空文本（去首尾空白），用于 JSON 的 output / message 字段。
std::string first_lines(std::string const& text) {
    std::istringstream in(text);
    std::string        line;
    std::string        out;
    std::size_t        taken = 0;
    while (std::getline(in, line) && taken < 3) {
        std::string const t = trim(line);
        if (t.empty()) continue;
        if (!out.empty()) out += '\n';
        out += t;
        ++taken;
    }
    return out;
}

// 成功写操作的审计行。目录不存在时创建；失败忽略（业务已提交，不能因审计失败回滚）。
void append_audit(fs::path const& root, std::string const& action, std::string const& op,
                  std::string const& key, std::string const& field, std::string const& reason) {
    fs::path const dir = root / "registry";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) return;

    JsonVal o;
    o["ts"]       = sp_type::now_iso8601();
    o["operator"] = op;
    o["action"]   = action;
    o["key"]      = key;
    o["field"]    = field;
    o["reason"]   = reason;
    o["dryRun"]   = false;

    std::ofstream out(dir / ".audit.jsonl", std::ios::binary | std::ios::app);
    if (out) out << o.dump() << "\n";
}

bool append_approve(std::vector<std::string>& args, JsonVal const& body) {
    std::string const id = param(body, "approve");
    if (id.empty()) return false;
    args.push_back("--approve");
    args.push_back(id);
    return true;
}

} // namespace

WriteReply handle_write(fs::path const& root, WriteRequest const& req,
                        std::string const& expected_token,
                        std::string const& allowed_origin) {
    std::string const path = req.path.substr(0, req.path.find('?'));

    // ---- 路由前缀：只接受 /api/write/* ----
    if (path.rfind("/api/write/", 0) != 0) {
        return error_reply(404, "NotFound");
    }

    // ---- 方法：写接口只接受 POST ----
    if (req.method != "POST") return error_reply(405, "MethodNotAllowed");

    // ---- token ----
    if (expected_token.empty() || req.token.empty() || req.token != expected_token) {
        return error_reply(403, "Forbidden", "X-SP-Token 缺失或不匹配");
    }

    // ---- Origin：浏览器跨站请求必须拒绝；curl 无 Origin 时仍要求 token ----
    if (!req.origin.empty() && req.origin != allowed_origin) {
        return error_reply(403, "Forbidden", "Origin 不被允许: " + req.origin);
    }

    // ---- Content-Type ----
    std::string const ct = lower(req.content_type);
    if (ct.rfind("application/json", 0) != 0) {
        return error_reply(400, "InvalidArgument", "Content-Type 必须是 application/json");
    }

    // ---- 体积 ----
    if (req.body.size() > kMaxBodyBytes) {
        return error_reply(400, "InvalidArgument", "请求体超过 64KB");
    }

    // ---- JSON ----
    JsonVal body;
    try {
        body = JsonVal::parse(req.body);
    } catch (std::exception const& e) {
        return error_reply(400, "InvalidArgument", std::string("JSON 解析失败: ") + e.what());
    }
    if (body.type != JsonVal::Object) {
        return error_reply(400, "InvalidArgument", "请求体必须是 JSON 对象");
    }

    // ---- operator（所有写操作必需） ----
    std::string const opName = trim(param(body, "operator"));
    if (opName.empty()) return error_reply(400, "InvalidArgument", "缺少 operator");

    // ---- reason（render / ratify 之外必需） ----
    std::string const reason = trim(param(body, "reason"));
    bool const        reasonOptional =
        path == "/api/write/render" || path == "/api/write/ratify";
    if (!reasonOptional && reason.empty()) {
        return error_reply(400, "InvalidArgument", "缺少 reason（该操作必须说明理由）");
    }

    // ---- 路由表：JSON 字段 → CLI argv ----
    std::vector<std::string> args;
    std::string              missing;
    std::string              auditKey;
    std::string              auditField;

    auto need = [&](char const* name) {
        std::string v = param(body, name);
        if (!non_blank(v) && missing.empty()) missing = name;
        return v;
    };
    auto opt = [&](char const* name) { return param(body, name); };

    if (path == "/api/write/add") {
        args = {"add", need("key"), "--class", need("className")};
        auditKey = param(body, "key");
    } else if (path == "/api/write/rename") {
        args = {"rename", need("key"), "--class", need("className")};
        append_approve(args, body);
        auditKey = param(body, "key");
    } else if (path == "/api/write/delete") {
        args = {"delete", need("key"), "--reason", reason};
        append_approve(args, body);
        auditKey = param(body, "key");
    } else if (path == "/api/write/field/add") {
        args = {"field", "add", need("key"), need("name"), "--type", need("type")};
        if (body.has_key("defaultValue")) {
            args.push_back("--default");
            args.push_back(opt("defaultValue"));
        }
        if (body["opaque"].type == JsonVal::Bool && body["opaque"].bVal) {
            args.push_back("--opaque");
        }
        auditKey   = param(body, "key");
        auditField = param(body, "name");
    } else if (path == "/api/write/field/remove") {
        args = {"field", "remove", need("key"), need("name"), "--allow-drop"};
        append_approve(args, body);
        auditKey   = param(body, "key");
        auditField = param(body, "name");
    } else if (path == "/api/write/field/rename") {
        args = {"field", "rename", need("key"), need("name"), "--new", need("newName")};
        append_approve(args, body);
        auditKey   = param(body, "key");
        auditField = param(body, "name");
    } else if (path == "/api/write/field/set-type") {
        args = {"field", "set-type", need("key"), need("name"), "--type", need("type")};
        append_approve(args, body);
        auditKey   = param(body, "key");
        auditField = param(body, "name");
    } else if (path == "/api/write/field/set-default") {
        args = {"field", "set-default", need("key"), need("name"), "--default", need("default")};
        append_approve(args, body);
        auditKey   = param(body, "key");
        auditField = param(body, "name");
    } else if (path == "/api/write/field/move") {
        args = {"field", "move", need("key"), need("name"), "--to", need("to")};
        append_approve(args, body);
        auditKey   = param(body, "key");
        auditField = param(body, "name");
    } else if (path == "/api/write/protect/set") {
        args = {"protect", "set", need("key")};
        std::string const field = opt("field");
        if (!field.empty()) {
            args.push_back("--field");
            args.push_back(field);
        }
        args.push_back(need("level"));
        auditKey   = param(body, "key");
        auditField = field;
    } else if (path == "/api/write/protect/propose") {
        args = {"protect", "propose", need("key")};
        std::string const field = opt("field");
        if (!field.empty()) {
            args.push_back("--field");
            args.push_back(field);
        }
        args.push_back("--op");
        args.push_back(need("op"));
        std::string const newValue = opt("newValue");
        if (!newValue.empty()) {
            args.push_back("--new");
            args.push_back(newValue);
        }
        args.push_back("--reason");
        args.push_back(reason);
        auditKey   = param(body, "key");
        auditField = field;
    } else if (path == "/api/write/protect/approve") {
        args = {"protect", "approve", need("proposalId"), "--by", opName};
    } else if (path == "/api/write/ratify") {
        args = {"ratify", "--by", opName};
        if (!reason.empty()) {
            args.push_back("--reason");
            args.push_back(reason);
        }
    } else if (path == "/api/write/version/publish") {
        args = {"version", "publish", need("key"), "--version", need("version")};
        auditKey = param(body, "key");
    } else if (path == "/api/write/render") {
        args = {"render"};
    } else if (path == "/api/write/migrate") {
        args = {"migrate"};
    } else {
        return error_reply(404, "NotFound");
    }

    if (!missing.empty()) {
        return error_reply(400, "InvalidArgument", "缺少参数: " + missing);
    }

    bool const dryRun = body["dryRun"].type == JsonVal::Bool && body["dryRun"].bVal;
    if (dryRun) args.push_back("--dry-run");

    // ---- 与 CLI 完全同源：进程内调用 run_cli ----
    std::ostringstream out, err;
    int const          rc = sp_type::run_cli(args, root, out, err);

    std::string combined = out.str();
    if (!err.str().empty()) combined += (combined.empty() ? "" : "\n") + err.str();
    std::string const summary = first_lines(combined);

    if (rc == sp_type::kExitOk) {
        if (!dryRun) append_audit(root, path, opName, auditKey, auditField, reason);
        JsonVal o;
        o["ok"]     = true;
        o["dryRun"] = dryRun;
        o["output"] = summary;
        return json_reply(200, o);
    }

    // 退出码映射（任务书 §3.3）；失败一律不写审计。
    char const* code   = "CommandFailed";
    int         status = 500;
    if (rc == sp_type::kExitUsage) {
        code   = "InvalidArgument";
        status = 400;
    } else if (rc == sp_type::kExitCheckFailed) {
        code   = "CheckFailed";
        status = 500;
    }

    JsonVal o;
    o["ok"]     = false;
    o["code"]   = code;
    o["message"] = summary.empty() ? "命令失败（退出码 " + std::to_string(rc) + "）" : summary;
    o["dryRun"] = dryRun;
    return json_reply(status, o);
}

WriteReply handle_write(fs::path const& root, std::string const& path, std::string const& body,
                        std::string const& token, std::string const& expected_token,
                        std::string const& origin, std::string const& allowed_origin) {
    WriteRequest req;
    req.method       = "POST";
    req.path         = path;
    req.content_type = "application/json";
    req.body         = body;
    req.token        = token;
    req.origin       = origin;
    return handle_write(root, req, expected_token, allowed_origin);
}

} // namespace sp_type_gui
