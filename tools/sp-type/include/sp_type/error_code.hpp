// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type 机器可读错误码（T-10）

    这一层只描述「错误属于哪一类」，**不描述退出码**：
    退出码是 CLI 前端的约定（cli.hpp 的 0/1/2/3/4），Core 与 Registry 都不知道它。
    CLI 在唯一出口处用 is_usage_error() 把码映射回既有退出码，因此
    「Core 内部分类」与「CLI 对外退出码」既可以独立演进，又不会互相污染。

    为什么单独一个头文件（而不是塞进 model.hpp 或 core.hpp）：
      - registry 层（registry.hpp 的 ValidationError）需要携带码，
        而 registry 不能依赖 core（core 依赖 registry），否则形成环；
      - 本头文件没有任何 include，谁都能放心的包含它。
*/

#include <string>

namespace sp_type {

// 错误类别。新增类别时只需在 to_string() 与 is_usage_error() 里各补一行。
enum class ErrorCode {
    Ok = 0,

    // ---- 参数 / 用法 ----
    InvalidArgument,

    // ---- 记录校验 ----
    RecordInvalid,      // 记录级规则不通过（schemaVersion / key / typeId / className / fields）
    FileNameMismatch,   // 文件名与记录里的 key 不一致

    // ---- 冲突 ----
    AlreadyExists,      // 目标已存在（add 一个已存在的 key、重复发布同一版本号…）
    KeyImmutable,       // key 一旦存在不可变更
    TypeIdImmutable,    // typeId 一旦存在不可变更
    TypeIdConflict,     // typeId 已被其它类型（含墓碑）占用
    TombstoneRevive,    // 墓碑不可复活
    AliasMissing,       // className 变更时旧类名未进 aliases
    KeyDuplicate,       // key 全局重复
    TypeIdDuplicate,    // typeId 全局重复
    ObjectIdDuplicate,  // objectId 全局重复（T-11：key 派生哈希碰撞或手工改号）
    ObjectIdImmutable,  // objectId 一旦落盘不可变更（T-11）

    /*
        版本历史冲突（version publish）：版本号已存在 / 跳号 / 父版本不存在 /
        currentVersion 与最新快照不一致。

        它们都是「与已有版本历史不兼容」，不是参数写错 —— 改造前就是
        std::runtime_error（退出码 1），因此不能归到 InvalidArgument。
    */
    VersionConflict,

    /*
        变更被规则拒绝（但参数本身合法）：删除字段未声明 --allow-drop、
        类型变化未声明 --convert、对墓碑类型发布新版本。

        与 RecordInvalid 的区别：RecordInvalid 是「这条记录本身字段不合法」，
        这里是「记录合法，但这个变更需要调用方补声明」。两者共同点是退出码 1。
    */
    ChangeRejected,

    // ---- 未找到 ----
    NotFound,

    // ---- 配置 ----
    /*
        配置内容不可用（不是「参数写错」）。

        为什么必须与 InvalidArgument 分开：`allocator next` 在 allocator=service
        但缺 serviceUrl 时，改造前抛 std::runtime_error → 退出码 1，
        而 `config set service.url ""` 抛 UsageError → 退出码 2。
        两者文本相近但退出码不同，混用会改变既有对外行为。
    */
    ConfigInvalid,

    // ---- IO ----
    IoError,

    // ---- 状态 / 并发 ----
    FingerprintMismatch,  // 携带的期望状态指纹与磁盘现状不一致（乐观并发控制）

    /*
        T-13：落盘可靠性相关的两类运行期错误。

        LockTimeout   等待 registry/.lock 超时（另一进程持锁时间过长）。不是用法错误 → 退出码 1。
        IoRetryable   原子写失败但**原文件未被修改**（自检失败 / rename 被占用 / 磁盘满…），
                      调用方可以稍后重试。不是用法错误 → 退出码 1。

        追加在枚举末尾：既有枚举值与位置化构造不受影响。
    */
    LockTimeout,
    IoRetryable,

    /*
        T-21：保护策略执行判定。

        ProtectionDenied  策略为 deny（含字段有效策略），变更一律拒绝，--approve 不能绕过。
        ApprovalRequired  策略为 ask 且未携带 --approve。
        ApprovalMismatch  批准令牌不存在 / 未批准 / 已消费 / 与本次变更指纹不一致。

        三者都是「变更被拒绝」而不是参数写错：is_usage_error 均为 false → 退出码 1。
        追加在枚举末尾，既有枚举值与位置化构造不受影响。
    */
    ProtectionDenied,
    ApprovalRequired,
    ApprovalMismatch,
};

// 错误码的稳定文本（写日志、GUI 展示用；不参与 CLI 的 --json 契约）。
char const* to_string(ErrorCode c);

/*
    该错误是否属于「参数 / 用法」类：是 → CLI 退出码 2，否 → 退出码 1。

    与 cli.hpp 的既有约定保持一致：
      kExitUsage = 2  参数错误：未知命令、缺参数、非法取值
      kExitError = 1  运行期错误：登记表读写、分配器、IO 失败

    check 命令的「发现问题」是 kExitCheckFailed = 3，但那不是错误码：
    check 的产出是问题清单而不是异常，因此不在这里定义。
*/
bool is_usage_error(ErrorCode c);

} // namespace sp_type
