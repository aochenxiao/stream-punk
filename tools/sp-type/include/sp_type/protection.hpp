// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type 保护策略执行判定（T-21，依据 T-5a=A / T-5b=A）

    本模块承载「有效策略 / 变更指纹 / 提案 / 一次性批准令牌 / 策略签署」，
    main.cpp 只做参数解析与调用，不复制这里的任何规则。

    ============================ 判定规则 ============================

    字段有效策略 = field.protection != Allow ? field.protection : type.protection
        （类型级向下继承；字段可升级、不可降级）

    rename（改 className）看类型策略。
    delete（删类型）取类型策略与所有字段有效策略中的最严者（Allow < Ask < Deny）。
    六类受保护路径：field rename/remove/move/set-type、delete、rename --class。

    deny 一律拒绝（--approve 不能绕过）；ask 必须「提案 → 批准 → 一次性令牌」。
    拒绝/失败发生在任何写盘之前，因此登记文件字节不变。

    ============================ 指纹 ============================

    提案 id = 变更指纹 = FNV1a64（与 core.cpp 同款算法，非标准 offset）
        over key \0 field \0 op \0 oldValue \0 newValue \0 objectId \0 policy
        输出 16 位小写十六进制。

    类型策略指纹 = FNV1a64 over
        key
        + 类型级 protection 非 allow 时：\0 type:<protection>
        + fields + deletedFields 中所有 protection != Allow 的条目（objectId 升序）：
          \0 <objectId>:<protection>
    该串只覆盖策略本身：字段改名/调序/改类型/新增 allow 字段/删除字段（墓碑保留）都不变。

    ============================ 存储 ============================

    提案：registry/.proposals/<id>.json（不入库；.gitignore 已忽略）
    签署：registry/policy-signatures.json（入库，Git 为真源）
    两者都经 atomic_write_file 落盘，写命令的进程锁由 run_cli 持有。
*/

#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"   // fs / ErrorCode / RegistryError

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace sp_type {

// 策略强弱：Allow(0) < Ask(1) < Deny(2)。
int protection_rank(Protection p);

// 字段的有效策略（类型级继承）。
Protection effective_field_policy(TypeRecord const& rec, FieldRecord const& field);

// 删类型的判定：类型策略与所有字段有效策略中的最严者。
Protection strictest_policy(TypeRecord const& rec);

// 一次受保护变更的规范描述（提案指纹的输入）。
struct ChangePlan {
    std::string   key;
    std::string   op;         // rename | remove | move | set-type | rename-class | delete
    std::string   field;      // 字段名；rename-class / delete 为空
    std::string   oldValue;
    std::string   newValue;
    std::uint32_t objectId = 0;
    Protection    policy   = Protection::Allow;
};

/*
    由登记记录 + 命令参数算出规范描述。
    字段不存在 → RegistryError(NotFound)；--field 缺失或 op 未知 → RegistryError(InvalidArgument)。
    不对「是否允许」做判断（由调用方按 plan.policy 决定）。
*/
ChangePlan plan_change(TypeRecord const& rec, std::string const& op,
                       std::string const& fieldName, std::string const& newValue);

// 提案 id / 变更指纹（16 位小写十六进制）。
std::string change_fingerprint(ChangePlan const& plan);

// ============================ 提案 ============================

struct Proposal {
    std::string   id;
    std::string   key;
    std::string   field;
    std::string   op;
    std::string   oldValue;
    std::string   newValue;
    std::uint32_t objectId = 0;
    std::string   policy;      // 提案时的有效策略（"ask"）
    std::string   reason;
    std::string   status;      // pending | approved | consumed
    std::string   approvedBy;
    std::string   approvedAt;
    std::string   createdAt;
};

fs::path proposals_dir(fs::path const& registryDir);
fs::path proposal_file(fs::path const& registryDir, std::string const& id);

// 读取提案；不存在或 id 非法 → RegistryError(NotFound)，内容非法 → RegistryError(RecordInvalid)。
Proposal load_proposal(fs::path const& registryDir, std::string const& id);
void     save_proposal(fs::path const& registryDir, Proposal const& p);

// 列出 .proposals/ 下全部提案（按 id 升序）。损坏/无法解析的条目跳过，不抛异常。
std::vector<Proposal> list_proposals(fs::path const& registryDir);

// 生成 pending 提案（只应在有效策略为 ask 时调用），返回 id。
std::string create_proposal(fs::path const& registryDir, ChangePlan const& plan,
                            std::string const& reason);

// 批准 pending 提案；非 pending（含重复批准）→ ChangeRejected（退出码 1）。
void approve_proposal(fs::path const& registryDir, std::string const& id,
                      std::string const& by);

// 校验一次性令牌：存在 + status=approved + 重算指纹一致；任一不符 → ApprovalMismatch。
void verify_approval(fs::path const& registryDir, std::string const& id,
                     ChangePlan const& plan);

// 把提案标记为 consumed（原子写）。重复使用会因状态不符在 verify_approval 被拒。
void consume_proposal(fs::path const& registryDir, std::string const& id);

// ============================ 策略签署（T-5b） ============================

struct SignatureEntry {
    std::string fingerprint;
    std::string signedBy;
    std::string signedAt;
};

struct SignatureStore {
    std::map<std::string, SignatureEntry> entries;   // key → 签署
    bool                                  corrupt = false;
};

fs::path signatures_file(fs::path const& registryDir);

// 类型策略指纹：只覆盖 key + 非 allow 的类型/字段 protection（objectId 升序）。
// 字段名、顺序、类型、allow 字段均不参与，因此合法字段编辑不会误报未签署。
std::string type_policy_fingerprint(TypeRecord const& rec);

// 「全 allow」默认指纹（只含 key）。
// check 用它判断「该类型是否根本没有非默认策略」，从而不误报未签署。
std::string default_policy_fingerprint(TypeRecord const& rec);

// 读取签署文件；不存在 → 空且不损坏；损坏/格式非法 → corrupt=true。
SignatureStore load_signatures(fs::path const& registryDir);
void           save_signatures(fs::path const& registryDir, SignatureStore const& store);

// 用当前记录重算指纹并写入一条签署（读改写整份文件；corrupt 文件会被覆盖重建）。
void sign_type(fs::path const& registryDir, TypeRecord const& rec, std::string const& by);

// 当前时间（ISO8601 UTC，形如 2026-12-09T02:30:00Z）。
std::string now_iso8601();

} // namespace sp_type