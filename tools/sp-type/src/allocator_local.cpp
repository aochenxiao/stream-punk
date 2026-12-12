// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    本地 ID 分配器实现（T2，计划 §6.1；高水位落盘见 §9.3、T11）

    扫描逻辑复用 T1 的 Registry::load_all()：它按文件名排序读取全部 *.json，
    含 status=deleted 的墓碑。本文件不再自己遍历目录。

    持久化只存一份真源：<typesDir 父目录>/ids.json 的 highWater
    （默认 registry/ids.json，随登记表进 Git）。不再另存计数器文件，
    否则两份数据可能不同步。做法与 T7 服务端「单一真源」一致。
*/

#include "sp_type/allocator.hpp"
#include "sp_type/io_util.hpp"   // T-13：ids.json 原子替换写

#include "stream-punk/StreamPunkJson.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace sp_type {
namespace {

namespace js = sp;

void log(std::string const& msg) { std::cerr << "[sp-type] " << msg << "\n"; }

// 高水位随登记表放在 registry/ 下；typesDir 没有父目录（如 "types"）时退回到它自身
fs::path ids_file_for(fs::path const& typesDir) {
    fs::path parent = typesDir.parent_path();
    return (parent.empty() ? typesDir : parent) / "ids.json";
}

// 高水位文件不可用：一律抛出，绝不静默当成 0 —— 那会退回「登记表最大值 + 1」，
// 把已经发出去的号再发一遍（计划 §6.2「不能从当前最大 ID 重新推算后直接回退」）。
[[noreturn]] void throw_corrupt(fs::path const& file, std::string const& why) {
    throw std::runtime_error("LocalAllocator: 高水位文件损坏 " + file.string() + "（" + why +
                             "）；修好后重试（直接删除会让已分配的号可能被重发）");
}

} // namespace

LocalAllocator::LocalAllocator(fs::path typesDir, Sz firstId)
    : dir_(std::move(typesDir)), idsFile_(ids_file_for(dir_)), firstId_(firstId) {
    if (firstId_ == 0) {
        throw std::invalid_argument("LocalAllocator: 起始 typeId 不能为 0");
    }
}

namespace {

/*
    读高水位文件的唯一实现（T-13 抽出）。

    成员 read_high_water() 与公开只读的 peek_high_water() 都走这里，
    这样 check 命令的「高水位回退」提示与真正分配时的判定是同一套规则，
    不会出现「提示说没问题、分配却抛损坏」这种分叉。
*/
Sz read_high_water_file(fs::path const& idsFile) {
    std::error_code ec;
    if (!fs::exists(idsFile, ec)) return 0;  // 首次运行：从空开始

    std::ifstream in(idsFile, std::ios::binary);
    if (!in) {
        throw std::runtime_error("LocalAllocator: 无法读取高水位文件 " + idsFile.string());
    }
    std::ostringstream ss;
    ss << in.rdbuf();

    js::JsonVal root;
    try {
        root = js::JsonVal::parse(ss.str());
    } catch (std::exception const& e) {
        throw std::runtime_error("LocalAllocator: 高水位文件损坏 " + idsFile.string() + " (" +
                                 e.what() +
                                 ")；修好后重试（直接删除会让已分配的号可能被重发）");
    }

    // 文件只由本工具写入，格式固定为 {"highWater": <非负整数>}。
    // 其它形态（根不是对象、类型不对、缺字段、负数）全部按损坏处理：
    // 静默当成 0 会退回「登记表最大值 + 1」，把已经发出去的号重发一遍。
    if (root.type != js::JsonVal::Object) {
        throw_corrupt(idsFile, "顶层不是 JSON 对象");
    }
    // 显式用 const 查表：非 const operator[] 会改写 root，掩盖「缺字段」这一损坏形态
    js::JsonVal const& v = static_cast<js::JsonVal const&>(root)["highWater"];
    if (v.type == js::JsonVal::Uint && v.uVal <= std::numeric_limits<Sz>::max()) {
        return static_cast<Sz>(v.uVal);
    }
    if (v.type == js::JsonVal::Int && v.iVal >= 0 &&
        static_cast<std::uint64_t>(v.iVal) <= std::numeric_limits<Sz>::max()) {
        return static_cast<Sz>(v.iVal);
    }
    throw_corrupt(idsFile, "highWater 缺失或不是非负整数");
}

/*
    T-31：号段起点的唯一计算。

    take_first（真实分配）与 peek_next（dry-run 预测）都走这里，避免两条路径各算一遍
    导致「预测 1001、实际 1002」这种分叉。本函数**只读**：读登记表 + 读 ids.json。
*/
Sz compute_base(fs::path const& dir, fs::path const& idsFile, Sz firstId, Sz nextHint,
                std::size_t count) {
    // 每次分配都重扫登记表：CLI 一个进程内会连续新增多个类型文件。
    // shortcut: 每次分配 O(n) 次文件读取；类型数量级在数百以内，够用
    Sz maxId = 0;
    for (auto const& rec : Registry(dir).load_all()) {
        // 墓碑（status=deleted）同样参与：删掉活动类型后 max 不能变小，否则 ID 会回退
        if (rec.typeId > maxId) maxId = rec.typeId;
    }
    // 落盘高水位参与取 max：登记文件被删（或号的登记文件从未写成功）时也不重发
    Sz const recorded = read_high_water_file(idsFile);
    if (recorded > maxId) maxId = recorded;

    if (maxId == std::numeric_limits<Sz>::max()) {
        throw std::runtime_error("LocalAllocator: typeId 已用尽（" + std::to_string(maxId) + "）");
    }

    // maxId == 0（空登记表且没有高水位）或只有小于起始值的旧 ID 时，从起始值开始
    Sz base = (maxId >= firstId) ? static_cast<Sz>(maxId + 1) : firstId;
    // 进程内高水位：同一次运行里即使高水位文件被外部删掉，也不把发出去的号再发一遍
    if (nextHint > base) base = nextHint;

    std::uint64_t const end = static_cast<std::uint64_t>(base) + count;  // 独占上界
    if (end - 1 > std::numeric_limits<Sz>::max()) {
        throw std::runtime_error("LocalAllocator: 申请 " + std::to_string(count) +
                                 " 个 ID 会越过 typeId 上限（起始 " + std::to_string(base) + "）");
    }
    return base;
}

} // namespace

Sz LocalAllocator::read_high_water() const { return read_high_water_file(idsFile_); }

Sz LocalAllocator::peek_high_water(fs::path const& idsFile) {
    return read_high_water_file(idsFile);
}

void LocalAllocator::write_high_water(Sz high) const {
    std::error_code ec;
    if (idsFile_.has_parent_path()) {
        fs::create_directories(idsFile_.parent_path(), ec);
        if (ec) {
            throw std::runtime_error("LocalAllocator: 创建高水位目录失败: " +
                                     idsFile_.parent_path().string() + " (" + ec.message() + ")");
        }
    }

    js::JsonVal root;
    root["highWater"] = js::JsonVal(static_cast<js::u64>(high));

    /*
        T-13：原子替换写 + 回读 JSON 自检。

        ids.json 一旦被写坏（半截 / 撕裂），已发出的号就无从恢复（只能人工修），
        因此这里绝不直接 trunc 目标文件：写临时文件、自检通过后才 rename 覆盖。
        失败抛 IoRetryable，原高水位保持不变 —— 宁可这次分配失败，也不重发已发出的号。
    */
    atomic_write_file(idsFile_, root.dump(2) + "\n", AtomicVerify::JsonParse);
}

Sz LocalAllocator::take_first(std::size_t count) {
    // 号段起点由 compute_base 统一计算（与 peek_next 共用同一份逻辑）
    Sz const base = compute_base(dir_, idsFile_, firstId_, next_, count);

    std::uint64_t const end = static_cast<std::uint64_t>(base) + count;  // 独占上界

    // 先落盘再返回：写失败就不发号，避免「号发出去了却没有记录」
    write_high_water(static_cast<Sz>(end - 1));
    next_ = static_cast<Sz>(end);

    log("分配 typeId 号段：起始 " + std::to_string(base) + "，数量 " + std::to_string(count) +
        "（" + dir_.string() + "，高水位 " + std::to_string(end - 1) + "）");
    return base;
}

Sz LocalAllocator::allocate() {
    return take_first(1);
}

std::vector<Sz> LocalAllocator::reserve(std::size_t count) {
    if (count == 0) return {};

    Sz const first = take_first(count);
    std::vector<Sz> ids;
    ids.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        ids.push_back(static_cast<Sz>(first + i));
    }
    return ids;
}

std::vector<Sz> LocalAllocator::peek_next(std::size_t count) const {
    if (count == 0) return {};

    Sz const        base = compute_base(dir_, idsFile_, firstId_, next_, count);
    std::vector<Sz> ids;
    ids.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        ids.push_back(static_cast<Sz>(base + i));
    }
    return ids;
}

} // namespace sp_type
