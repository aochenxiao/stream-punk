// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
// ============================================================
// demo_export.cpp — 业务侧示例
// 定义两个版本的结构（V1Player → V2Player），导出元数据存档 versions.dat，
// 并生成一条旧版本（v1）的数据记录 old_record.bin，供 CLI / lib 转换。
//
// 运行后生成：versions.dat、old_record.bin
// ============================================================

#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

#include "sp_migrate/sp_migrate_export.hpp"
#include "stream-punk/StreamPunkJson.hpp"   // Base::fromJsonStream 的 inline 定义

namespace sp {

struct V1Player : public Base {
#define Xt_V1Player(X__) \
    X__(std::string, name, "") \
    X__(i32, level, 0) \
    X__(f64, score, 0.0) \
    X__(bool, active, false) \
    X__(std::vector<i32>, kills, {}) \
    X__(i64, stamina, 0) \
    X__(std::map<std::string DH i32>, inventory, {}) \
    X__(std::optional<std::string>, nickname, std::nullopt)
    V1Player() = default;
    UseData(V1Player);
};

struct V2Player : public Base {
#define Xt_V2Player(X__) \
    X__(std::string, title, "") \
    X__(std::string, name, "") \
    X__(i64, level, 0) \
    X__(std::vector<i64>, kills, {}) \
    X__(i32, rank, 0) \
    X__(u32, power, 0) \
    X__(std::map<std::string DH i64>, inventory, {}) \
    X__(std::optional<std::string>, nickname, std::nullopt)
    V2Player() = default;
    UseData(V2Player);
};

} // namespace sp

int main() {
    using namespace sp_migrate;

    // 1. 捕获两个版本的结构元数据；改名（旧名→新名）随版本显式记录
    //    注意：V1Player/V2Player 是两个 C++ 类型，TypeID 不同；
    //    逻辑上是同一类型演进，v2 沿用 v1 的 typeID（设计 §6：typeID 保持稳定）
    auto v1 = captureVersion<sp::V1Player>(1);
    auto v2 = captureVersion<sp::V2Player>(2,
        {{"score", "rank"}, {"stamina", "power"}}, v1.typeID);

    // 2. 导出元数据存档（之后转换工具 / lib 只依赖这份存档）
    exportArchiveFile("versions.dat", {v1, v2});
    std::cout << "exported versions.dat\n";

    // 3. 生成一条旧版本（v1）数据，打成完整记录写入 old_record.bin
    sp::V1Player src;
    src.name = "knight";
    src.level = 7;
    src.score = 3.75;
    src.active = true;
    src.kills = {1, 2, 3};
    src.stamina = 7;
    src.inventory = {{"hp", 10}, {"mp", 20}};
    src.nickname = "bob";

    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    sp::O out(ss);
    out << src;
    auto s = ss.str();
    std::vector<uint8_t> body(s.begin(), s.end());
    auto rec = sp_version::packRecord(v1.typeID, 1, body);

    std::ofstream f("old_record.bin", std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(rec.data()), static_cast<std::streamsize>(rec.size()));
    std::cout << "wrote old_record.bin (" << rec.size() << " bytes)\n";
    return 0;
}
