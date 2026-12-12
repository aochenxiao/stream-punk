// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    T-41 受控写接口（任务书 §3）

    设计原则：**不复制任何业务规则**。本模块只做三件事：
      1. HTTP 层安全校验（token / Origin / 方法 / Content-Type / 体积）
      2. JSON 请求 → CLI argv 的机械映射
      3. 进程内调用 sp_type::run_cli()，把退出码映射回 JSON

    因此保护策略、写锁、提案/审批、签署、原子写等语义与 CLI 完全同源。

    契约（任务书 §3）：
        WriteReply handle_write(root, path, body, token, expected_token,
                                origin, allowed_origin);

    为了能测试「非 POST → 405」与 Content-Type，另提供携带完整请求字段的
    WriteRequest 重载；上方的 7 参数版本等价于 method=POST、
    content_type=application/json。
*/

#include <filesystem>
#include <string>

namespace sp_type_gui {

struct WriteReply {
    int         status = 200;
    std::string body;   // application/json
};

struct WriteRequest {
    std::string method       = "POST";
    std::string path;                                   // /api/write/...
    std::string content_type = "application/json";
    std::string body;
    std::string token;                                  // X-SP-Token
    std::string origin;                                 // Origin（可为空）
};

WriteReply handle_write(std::filesystem::path const& root, WriteRequest const& req,
                        std::string const& expected_token, std::string const& allowed_origin);

WriteReply handle_write(std::filesystem::path const& root, std::string const& path,
                        std::string const& body, std::string const& token,
                        std::string const& expected_token, std::string const& origin,
                        std::string const& allowed_origin);

} // namespace sp_type_gui
