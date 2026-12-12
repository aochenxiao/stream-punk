// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    sp-type-e2e 的生成步骤（T9）

    只调用 T5 的公开 API —— Registry::load_all() 读登记表、sp_type::generate() 渲染落盘，
    不重复实现读表/校验/渲染。产出的 generated/ 就是被 main.cpp 与两个手写 .hpp 包含的那份。

    用法: sp-type-e2e-generate <registryRoot> <generatedDir>
          <registryRoot>/types/*.json 为手写夹具，<generatedDir> 不在源码树里（二进制目录）。
*/

#include "sp_type/generator.hpp"
#include "sp_type/registry.hpp"

#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "用法: sp-type-e2e-generate <registryRoot> <generatedDir>\n";
        return 2;
    }

    try {
        sp_type::Registry reg(sp_type::fs::path(argv[1]) / "types");

        // 夹具本身先过一遍 T1 的校验，避免生成物掩盖登记错误
        auto errs = reg.validate();
        if (!errs.empty()) {
            for (auto const& e : errs) std::cerr << "[sp-type-e2e] " << e.to_string() << "\n";
            return 3;
        }

        auto written = sp_type::generate(reg.load_all(), sp_type::fs::path(argv[2]));
        for (auto const& p : written) {
            std::cout << "[sp-type-e2e] 生成 " << p.filename().string() << "\n";
        }
        return 0;
    } catch (std::exception const& e) {
        std::cerr << "[sp-type-e2e] 生成失败: " << e.what() << "\n";
        return 1;
    }
}
