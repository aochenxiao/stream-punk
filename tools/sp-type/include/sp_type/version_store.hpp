// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type 版本快照存储（T4，决策 DECISION_VERSION_HISTORY.md）

    目录约定：
        registry/versions/<key>/<N>.json    发布时冻结的字段快照，只追加、不覆盖

    为什么单独存一目录：TypeRecord（T1 契约，13 字段）没有历史字段，
    把 versions 数组塞进类型文件会破坏 T1 已冻结的契约，也会让同一文件在多 Agent
    并行时冲突面变大。快照里落盘 allowDrop / converts 作为「发布时做了什么破格声明」
    的审计线索（计划 §8）。

    // shortcut: versions 目录固定为 registry/versions，不随 config.json 的 typesDir 变化，
    //           将来若要支持多注册表根目录，再给 RegistryConfig 加 versionsDir
*/

#include "sp_type/model.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sp_type {

namespace fs = std::filesystem;

// 单个已发布版本的字段快照
struct VersionSnapshot {
    std::string              key;
    std::uint32_t            version       = 0;  // 身份
    std::uint32_t            parentVersion = 0;  // 首次发布为 0
    std::uint32_t            typeId        = 0;
    std::string              className;
    std::uint32_t            index         = 0;  // 发布序列序号，从 1 开始（仅诊断用）
    std::vector<FieldRecord> fields;
    std::vector<std::string> allowDrop;               // 本次发布显式声明的丢弃字段
    std::map<std::string, std::string> converts;      // 字段名 -> 转换规则名
};

// 两个字段列表的差异。按字段名对齐；「同位置旧名消失 + 新名出现」记为改名候选（决策 §语义 6）。
struct FieldDiff {
    std::vector<std::string> added;      // 新增字段名（迁移时填默认值）
    std::vector<std::string> removed;    // 被删字段名（需要 allowDrop）
    struct Retype {
        std::string name;
        std::string from;
        std::string to;
    };
    std::vector<Retype>      retyped;    // 类型变化（需要内置转换或 --convert）
    std::vector<std::string> redefaulted;  // 默认值变化
    std::vector<std::string> moved;      // 顺序变化
    struct Rename {
        std::string from;
        std::string to;
    };
    std::vector<Rename> renamed;         // 改名候选

    bool empty() const {
        return added.empty() && removed.empty() && retyped.empty() && redefaulted.empty() &&
               moved.empty() && renamed.empty();
    }
};

// 字段差异（from -> to）
FieldDiff diff_fields(std::vector<FieldRecord> const& from, std::vector<FieldRecord> const& to);

/*
    T-44：GUI「版本差异」用的快照差异（只读纯函数）。

    与 diff_fields 的区别：以字段 objectId 为身份判定改名/改类型/调序，而不是靠
    「同下标 + 同类型 + 同默认值」猜测。这对 GUI 展示足够，但不改变 publish 的
    --allow-drop / --convert 校验语义（那条路径仍用 diff_fields）。

    - 两侧都有 objectId（>0）→ 按 id 匹配；同一 id 换名字 = renamed。
    - 任一侧 objectId == 0（T-42 之前发布的旧快照）→ 按名字匹配，且保守：
      不产生 renamed（无法区分「改名」与「删一个再加一个」）。
    - added / removed / renamed / typeChanged / reordered 均按名字升序输出，结果确定。
*/
struct SnapshotDiff {
    std::vector<std::string>                          added;
    std::vector<std::string>                          removed;
    std::vector<std::pair<std::string, std::string>>  renamed;  // 旧名, 新名
    struct TypeChange {
        std::string name;
        std::string fromType;
        std::string toType;
    };
    std::vector<TypeChange> typeChanged;
    struct Move {
        std::string name;
        std::size_t fromIndex;
        std::size_t toIndex;
    };
    std::vector<Move> reordered;
};

SnapshotDiff diff_snapshots_by_id(std::vector<FieldRecord> const& from,
                                  std::vector<FieldRecord> const& to);

// 计划 §8「安全数值类型转换 → 自动转换」：同一符号族内的整数加宽。
// 其它跨族 / 收窄 / 容器变化都必须由 --convert 显式声明。
bool is_builtin_safe_convert(std::string const& from, std::string const& to);

class VersionStore {
public:
    // versionsDir 即 registry/versions；目录不必预先存在（首次 init 前也能查询）。
    explicit VersionStore(fs::path versionsDir);

    fs::path const& dir() const { return dir_; }
    fs::path        dir_for(std::string_view key) const;
    fs::path        path_for(std::string_view key, std::uint32_t version) const;

    // 已发布版本号，升序。目录不存在或有非数字文件名时只返回可解析的部分。
    std::vector<std::uint32_t> versions(std::string_view key) const;

    // 最新已发布版本号；一个快照都没有返回 0（= 从未发布）。
    std::uint32_t latest(std::string_view key) const;

    bool exists(std::string_view key, std::uint32_t version) const;

    // 读第 version 版快照；文件不存在抛 std::runtime_error。
    VersionSnapshot load(std::string_view key, std::uint32_t version) const;

    // 追加写快照。写盘前检查：目录内同版本号已存在 → 抛异常（只追加、不覆盖）。
    void append(VersionSnapshot const& snap) const;

    // 从当前工作字段生成快照（publish 用）。
    static VersionSnapshot snapshot_of(TypeRecord const& rec, std::uint32_t parentVersion,
                                       std::uint32_t index,
                                       std::vector<std::string>              allowDrop,
                                       std::map<std::string, std::string>    converts);

    static std::string     to_json(VersionSnapshot const& snap);
    static VersionSnapshot from_json(std::string const& text, std::string const& file);

private:
    fs::path dir_;
};

} // namespace sp_type
