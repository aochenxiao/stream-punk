// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
// ============================================================
// demo_verify.cpp — 内容级验证
// 用最新版业务类型 V2Player 反序列化 sp-migrate 转换出的 new_record.bin，
// 逐字段核对迁移结果（改名/数值换算/容器元素换算/填默认值）。
//
// 依赖前置：demo_export 生成 versions.dat/old_record.bin，
//           sp-migrate convert 生成 new_record.bin。
// 校验失败返回非 0。
// ============================================================

#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <vector>

#include "sp_migrate/sp_migrate.hpp"
#include "stream-punk/StreamPunk.hpp"
#include "stream-punk/StreamPunkJson.hpp"
#include "stream-punk/StreamPunkVersion.hpp"

namespace sp {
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

namespace {
std::vector<uint8_t> readFile(std::string const& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw sp_migrate::Error("cannot open: " + path);
    return { std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>() };
}
int failCount = 0;
void check(bool ok, std::string const& what) {
    if (!ok) { std::cout << "  [FAIL] " << what << "\n"; ++failCount; }
    else      { std::cout << "  [ OK ] " << what << "\n"; }
}
} // namespace

int main() {
    using namespace sp_migrate;
    auto rec = readFile("new_record.bin");

    // 数据头校验
    uint32_t magic = 0, tid = 0, ver = 0;
    std::memcpy(&magic, rec.data(), 4);
    std::memcpy(&tid, rec.data() + 8, 4);
    std::memcpy(&ver, rec.data() + 12, 4);
    check(magic == 0x53505631u, "record magic == SPV1");
    check(ver == 2, "record structVer == 2");

    // 用最新版业务类型反序列化
    auto rv = sp_version::unpackRecord(rec);
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(reinterpret_cast<const char*>(rv.body.data()), static_cast<std::streamsize>(rv.body.size()));
    ss.seekg(0);
    sp::I in(ss);
    sp::V2Player p;
    in >> p;

    check(p.title == "", "title filled default ''");
    check(p.name == "knight", "name passed through");
    check(p.level == 7, "level i32->i64 widened");
    check(p.rank == 3, "score->rank renamed + f64->i32 truncated (3.75 -> 3)");
    check(p.power == 7, "stamina->power renamed + i64->u32");
    check(p.kills == (std::vector<sp::i64>{1, 2, 3}), "kills element i32->i64");
    check(p.inventory == (std::map<std::string, sp::i64>{{"hp", 10}, {"mp", 20}}),
          "inventory map value i32->i64");
    check(p.nickname == std::optional<std::string>("bob"), "optional preserved");

    std::cout << (failCount == 0 ? "ALL CHECKS PASSED\n" : "SOME CHECKS FAILED\n");
    return failCount == 0 ? 0 : 1;
}
