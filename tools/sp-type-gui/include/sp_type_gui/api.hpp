// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    T-40 只读 Web GUI 的路由（纯函数，不含 socket）

    socket 层（main.cpp）与测试共用这一个函数，因此测试不需要监听端口。

    契约（任务书 §3）：
        GET /                 单页 UI（text/html）
        GET /api/status       工作区概览
        GET /api/types        类型摘要列表
        GET /api/types/<key>  类型详情（字段 / 版本 / 策略签署）
        GET /api/types/<key>/diff?from=N&to=<M|current>
                              版本差异（T-44，只读；按 objectId 判定改名/改类型/调序）
        GET /api/check        全量校验结果
    非 GET → 405；类型不存在 / 未知路径 → 404；JSON 单行。
    参数缺失 / 版本不存在 → 400 (InvalidArgument)。

    A8：本模块只调用 Core / VersionStore / protection 的读取接口，没有任何写路径。
*/

#include "sp_type/core.hpp"

#include <string>

namespace sp_type_gui {

struct GuiReply {
    int         status = 200;
    std::string content_type;
    std::string body;
};

GuiReply handle_request(sp_type::CoreApi const& core, std::string const& method,
                        std::string const& target);

} // namespace sp_type_gui
