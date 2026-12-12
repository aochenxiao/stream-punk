// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// 测试用临时目录。
//
// 不依赖系统 %TEMP%：部分 Windows 机器、受限容器和部分 CI 上系统临时目录不可写，
// 之前测试会因此在 create_directories 处抛异常并静默崩溃（0xC0000409）。
// 现在统一落在当前工作目录下的 ./temp（ctest 下即 build/temp），随项目目录可删可清。
//
// 需要换位置时设置环境变量 SP_TEST_TEMP_ROOT。

#pragma once

#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <system_error>

namespace sp_test {

// 临时根目录：SP_TEST_TEMP_ROOT > ./temp
inline std::filesystem::path temp_root() {
    namespace fs = std::filesystem;

    if (char const* env = std::getenv("SP_TEST_TEMP_ROOT")) {
        if (*env != '\0') {
            std::error_code ec;
            fs::path        p{env};
            fs::create_directories(p, ec);
            return p;
        }
    }

    std::error_code ec;
    fs::path        root = fs::current_path(ec);
    if (ec) root = fs::path{"."};
    root /= "temp";
    fs::create_directories(root, ec);
    return root;
}

// 在临时根目录下创建唯一子目录，失败时退回带序号的目录名。
inline std::filesystem::path make_temp_dir(std::string const& prefix) {
    namespace fs = std::filesystem;

    fs::path root = temp_root();
    for (int i = 0; i < 64; ++i) {
        fs::path p = root / (prefix + std::to_string(std::random_device{}()));
        std::error_code ec;
        if (fs::create_directory(p, ec)) return p;
    }

    fs::path        p = root / (prefix + "fallback");
    std::error_code ec;
    fs::create_directories(p, ec);
    return p;
}

} // namespace sp_test
