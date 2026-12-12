// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
// ============================================================
// demo_use_lib.cpp — 用户视角示例
// 只 include 公开头 + 链接 sp-migrate-lib，不依赖任何业务 C++ 类型：
// 加载存档 → 列出版本 → 迁移旧记录 → 写出新记录。
//
// 依赖前置：先运行 demo_export（生成 versions.dat / old_record.bin）
// 运行后生成：new_record.bin
// ============================================================

#include "sp_migrate/sp_migrate.hpp"

#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

namespace {

std::vector<uint8_t> readFile(std::string const& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw sp_migrate::Error("cannot open file: " + path);
    return { std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>() };
}

} // namespace

int main() {
    using namespace sp_migrate;

    // 1. 加载存档（内容来自业务侧 demo_export 导出）
    auto arc = loadArchiveFile("versions.dat");

    // 2. 列出所有版本
    auto vs = listVersions(arc);
    std::cout << "archive versions:\n";
    for (auto const& v : vs) {
        std::cout << "  typeID=" << v.typeID << "  " << v.className
                  << "  structVer=" << v.structVer
                  << "  fingerprint=" << v.fingerprint << "\n";
    }

    // 3. 迁移一条旧记录到最新版本
    auto rec = readFile("old_record.bin");
    auto res = migrateRecord(arc, rec, 0, {});

    std::cout << "dropped      :";
    if (res.dropped.empty()) std::cout << " (none)";
    for (auto const& s : res.dropped) std::cout << " " << s;
    std::cout << "\nfilledDefault:";
    if (res.filledDefault.empty()) std::cout << " (none)";
    for (auto const& s : res.filledDefault) std::cout << " " << s;
    std::cout << "\n";

    // 4. 校验新记录头并写出
    uint32_t magic = 0;
    if (res.bytes.size() >= 4) std::memcpy(&magic, res.bytes.data(), 4);
    std::cout << "new record: magic=0x" << std::hex << magic
              << " size=" << std::dec << res.bytes.size() << " bytes\n";

    std::ofstream f("new_record.bin", std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(res.bytes.data()), static_cast<std::streamsize>(res.bytes.size()));
    std::cout << "wrote new_record.bin\n";
    return 0;
}
