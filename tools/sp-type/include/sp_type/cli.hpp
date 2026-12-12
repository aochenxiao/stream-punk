// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type 命令行入口（T3，计划 §9.1–§9.4）

    这里只声明「把一组参数跑一遍」的纯函数，不做进程级 I/O：
      - main.cpp 负责把 argv 与 std::cout/std::cerr 接上；
      - 测试直接调用 run_cli()，用临时目录 + stringstream 验证行为，不必 fork 进程。

    root 是项目根目录（registry/、generated/ 都相对它解析）。
    传 fs::current_path() 即等价于在项目根下执行 sp-type。
*/

#include <filesystem>
#include <iosfwd>
#include <string>
#include <vector>

namespace sp_type {

namespace fs = std::filesystem;

// 统一退出码。--help 中也列出同一套约定。
enum ExitCode {
    kExitOk = 0,             // 成功
    kExitError = 1,          // 运行期错误：登记表读写、分配器、IO 失败
    kExitUsage = 2,          // 参数错误：未知命令、缺参数、非法取值
    kExitCheckFailed = 3,    // check 发现登记表或生成物问题
    kExitNotImplemented = 4, // 命令已规划但未实现（field / version 属 T4）
};

inline constexpr char const* kCliVersion = "0.1.0";

// args 不含 argv[0]。返回 ExitCode 之一。
int run_cli(std::vector<std::string> const& args, fs::path const& root,
            std::ostream& out, std::ostream& err);

} // namespace sp_type
