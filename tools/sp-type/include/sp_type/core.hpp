// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type Core API（T-10）

    ============================ 为什么要有这一层 ============================

    改造前唯一的入口是 cli.hpp:29 的
        int run_cli(argv, root, std::ostream& out, std::ostream& err);
    即「argv 字符串进、ostream 出」。这带来两个无法回避的问题：
      1. WGUI 若要复用规则，只能起子进程解析文本，或自己重写一遍（后者必然规则分叉）；
      2. 写命令没有结构化返回值，调用方无法可靠判断「到底改了什么」。

    本层在 run_cli 与既有模块（Registry / VersionStore / Allocator / Generator）之间
    提供有类型的读写契约，run_cli 退化成它的薄适配层（只做参数解析与文本渲染）。

    ============================ 分层与职责边界 ============================

    前端（CLI / GUI）
        ↓  只做 argv ↔ 类型化对象、文本渲染
    Core API（本文件）—— 工作区视图、读取、校验、预览、提交、状态指纹
        ↓  规则一律调用既有模块，不复制
    Registry / VersionStore / Allocator / Generator（语义未改动）

    **校验规则的唯一实现处仍然是 registry.cpp**：本层只负责把它们「可返回地」暴露出来。
    为此 Registry 新增了 check_save()（返回错误而不是抛异常），
    save() 变成「check_save() 非空则抛」+ 落盘，两条路径共用同一份规则。

    ============================ 状态指纹（乐观并发控制） ============================

    fingerprint() 对「类型登记目录下的 *.json」与「分配器高水位 ids.json」做内容哈希。
    commit_record() 可以携带期望指纹：与磁盘现状不一致即拒绝（FingerprintMismatch），
    不落盘。这样两个 Agent 基于同一状态各改一份时，后提交者会被明确拒绝，
    而不是静默覆盖前者的改动。

    **本层只做并发「检测」，不做「加锁」**。锁与原子写属 T-13，本次刻意不实现：
    指纹只能事后拒绝，不能阻止两个进程同时读到同一状态。

    ============================ 刻意不做的部分 ============================

    - 加锁、原子替换（T-13）
    - CLI 的 --json 结构化输出与 --dry-run 开关（T-30/T-31，依赖本层）

    ============================ T-11 之后与本层的关系 ============================

    schemaVersion 1 → 2 与 objectId 已在 T-11 落地，**全部落在 Registry 层**
    （normalize / derive_type_object_id / retire_field），本层刻意没有任何改动：
    Core 只是「组织调用顺序 + 把异常变返回值」，规则仍然只有 registry.cpp 一份。

    因此本层的三条承诺在 v1/v2 混合登记表上同样成立：
      - preview_record 用 check_save 判定，v1 记录也能预览（读入时已规范化）；
      - commit_record 落盘总是 v2（save_type_file 强制 normalize）；
      - fingerprint 对 v1/v2 文件一视同仁（按字节哈希，不解释版本）。
*/

#include "sp_type/error_code.hpp"
#include "sp_type/allocator.hpp"   // make_allocator() 返回 std::unique_ptr<IdAllocator>：
                                  // 调用方需要完整类型才能析构，因此这里直接给出定义来源
#include "sp_type/generator.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace sp_type {

namespace fs = std::filesystem;

// ============================ 结构化错误 ============================

/*
    一次失败的完整描述。
      code    机器可读类别（error_code.hpp；CLI 用 is_usage_error() 映射退出码）
      message 人类可读原因。**与改造前 CLI 的 stderr 文本一致**，
              因此把 Core 接回 CLI 时对外文本零变化。
      hint    可选修复建议（CLI 目前不打印它，留给 GUI / 后续 T-30）
*/
struct Error {
    ErrorCode   code = ErrorCode::Ok;
    std::string message;
    std::string hint;

    bool ok() const { return code == ErrorCode::Ok; }
};

// 读取类操作的返回值：要么有值，要么有错误（二者互斥）。
template <class T>
struct Result {
    T     value{};
    Error error{};

    bool ok() const { return error.ok(); }
    explicit operator bool() const { return ok(); }

    static Result success(T v) {
        Result r;
        r.value = std::move(v);
        return r;
    }
    static Result failure(ErrorCode code, std::string message, std::string hint = std::string()) {
        Result r;
        r.error = Error{code, std::move(message), std::move(hint)};
        return r;
    }
};

// ============================ 状态指纹 ============================

/*
    状态指纹：对「相关文件内容」做 FNV-1a 64 哈希得到的 16 位十六进制串。

    参与哈希的内容（顺序确定，因此同一状态永远得到同一指纹）：
      - typesDir 下全部 *.json：先按文件名升序，每个文件混入「文件名 + 内容」
      - typesDir 的父目录下的 ids.json（分配器高水位），存在才参与

    为什么不含 generated/：生成物是登记表的纯函数产物（generator.cpp 的确定性契约 C5），
    它们不构成「变更所基于的状态」，把它们算进来只会让 fingerprint 无谓地抖动。
    为什么不含 config.json：allocator 的选择不影响登记记录的合法性。

    空指纹（value 为空）表示「不检测」，用于沿用改造前行为的老调用方。
*/
struct StateFingerprint {
    std::string value;

    bool empty() const { return value.empty(); }
};

// ============================ 工作区 ============================

// 项目内所有路径都从 root 解析，因此命令与 Core 都不依赖进程 cwd。
struct WorkspacePaths {
    fs::path root;
    fs::path registryDir;
    fs::path typesDir;
    fs::path versionsDir;   // 版本快照目录（决策 DECISION_VERSION_HISTORY.md：固定 registry/versions）
    fs::path generatedDir;
    fs::path configFile;
    fs::path idsFile;       // LocalAllocator 的高水位文件
    fs::path lockFile;      // T-13：跨进程写锁 <root>/registry/.lock（CLI 写命令持有到命令结束）
};

// 由 root + 配置推导全部路径。单独暴露，是因为 config set 需要在改配置前后各算一次。
WorkspacePaths paths_for(fs::path const& root, RegistryConfig const& cfg);

// config.json 不存在时返回 model.hpp 的默认值（allocator=local）。失败抛 RegistryError。
// 文本与改造前 main.cpp 的实现逐字一致（它原来就抛 std::runtime_error）。
RegistryConfig load_config(fs::path const& root);

// 写 config.json。失败抛 RegistryError。文本与改造前逐字一致。
void save_config(fs::path const& root, RegistryConfig const& cfg);

// 生成物文件名判定：只认本工具命名的几类文件，避免把 generated/ 里的手写文件当垃圾清掉。
bool is_generated_file_name(std::string const& name);

// generatedDir 下全部生成物文件名（升序）。目录不存在返回空。
std::vector<std::string> list_generated_names(fs::path const& generatedDir);

// ============================ 读取 / 预览 / 提交 的结果类型 ============================

// list 的状态过滤（对应 CLI 的 --status）
enum class StatusFilter { Active, Deleted, All };

/*
    变更预览结果：把「如果执行会怎样」讲清楚，但不碰磁盘。

    errors 为空表示这次变更能通过全部规则；非空则是会拒绝写入的原因，
    与 commit 实际拒绝时的错误**同源**（都来自 Registry::check_save）。
    fingerprint 是基于的当前状态，可以原样传给 commit 做乐观并发控制。
*/
struct ChangePreview {
    std::vector<ValidationError> errors;   // 会阻止写入的问题（空 = 可以写入）
    bool                         is_new  = false;  // true = 会新建文件，false = 会覆盖已有文件
    std::string                  targetFile;       // 将被写入的绝对路径（仅诊断用）
    StateFingerprint             fingerprint;

    bool ok() const { return errors.empty(); }
};

/*
    提交结果。
      error       为空表示成功
      fingerprint 提交**之后**的状态指纹（调用方可以据此发起下一次乐观提交）
      changed     本次是否真的写了文件（false 只出现在显式允许的空操作上）
      targetFile  被写入的路径
*/
struct CommitOutcome {
    Error            error{};
    StateFingerprint fingerprint;
    bool             changed    = false;
    std::string      targetFile;

    bool ok() const { return error.ok(); }
};

// ============================ 批量迁移（T-12） ============================

/*
    一个登记文件的迁移结果。
      key          文件名 stem（= 记录 key）
      fromVersion  原 schemaVersion（探测所得）
      changed      true = 需要迁移 / 已迁移；false = 已是当前版本，未重写
*/
struct MigrationEntry {
    std::string   key;
    std::uint32_t fromVersion = 0;
    bool          changed     = false;
};

/*
    批量迁移结果。
      entries  按文件名升序（确定性）
      errors   预检错误，或逐个文件处理失败的原因
      applied  本次是否走了写盘路径（dry-run 恒为 false）
    ok() 为 false 表示不应视为成功（CLI 退出码 1）。

    预检失败时 entries 为空且 errors 非空，且**一个文件都没有写**：
    迁移不得把一份本来就非法的登记表洗白成看似合法。
*/
struct MigrationReport {
    std::vector<MigrationEntry>  entries;
    std::vector<ValidationError> errors;
    bool                         applied = false;

    bool ok() const { return errors.empty(); }
};

// ============================ Core API ============================

/*
    CoreApi 绑定一个工作区（root），构造时读取 config.json 并解析全部路径。

    所有读取方法都不抛异常到调用方：失败通过 Result::error / CommitOutcome::error 返回。
    这样 GUI 不会因为一条坏记录整屏崩掉，CLI 也只需在一处把 Error 转回异常。
*/
class CoreApi {
public:
    // root 是项目根目录（registry/、generated/ 都相对它解析）。
    // 构造不读磁盘配置以外的东西；配置损坏时抛 RegistryError（与改造前一致）。
    explicit CoreApi(fs::path root);

    fs::path const&          root() const { return root_; }
    RegistryConfig const&    config() const { return cfg_; }
    WorkspacePaths const&    paths() const { return paths_; }

    // ---------------- 读取 ----------------

    // 列出类型（默认只列 active，与 CLI 默认一致）。
    Result<std::vector<TypeRecord>> list_types(StatusFilter filter = StatusFilter::Active) const;

    // 全部类型，含墓碑。任一文件解析失败即返回错误（对应改造前 load_all 抛异常）。
    Result<std::vector<TypeRecord>> load_all_types() const;

    // 按 key 取一条；不存在 → NotFound（文本 "未找到类型: <key>"，与改造前一致）。
    Result<TypeRecord> get_type(std::string const& key) const;

    // 取一条可编辑的类型：额外拒绝墓碑（"类型已删除（墓碑）: <key>，不可编辑字段"）。
    // 改名 / 发布等命令的墓碑文案不同，因此那两处仍用 get_type + 自己的文案。
    Result<TypeRecord> get_editable_type(std::string const& key) const;

    // 该 key 的登记文件是否已存在
    bool exists(std::string const& key) const;

    // ---------------- 校验 ----------------

    // 记录级校验（不含跨记录规则）。纯函数，不读磁盘。
    std::vector<ValidationError> validate_record(TypeRecord const& rec) const;

    // 全量校验：一次报出所有问题（供 check 使用，不在第一个错误处停止）。
    std::vector<ValidationError> validate_registry() const;

    // ---------------- 状态指纹 ----------------

    // 当前状态指纹。IO 失败返回空指纹（调用方据此跳过并发检测而不是误报冲突）。
    StateFingerprint fingerprint() const;

    // ---------------- 预览 / 提交 ----------------

    /*
        预览一次类型写入：跑完整套 save 规则，返回「会不会被拒、写到哪个文件」，
        **不落盘**。这是 --dry-run（T-31）与 GUI 确认对话框的数据来源。
    */
    ChangePreview preview_record(TypeRecord const& rec) const;

    /*
        提交一次类型写入（真正落盘）。

        expect 非空时先比对状态指纹：不一致直接返回 FingerprintMismatch，绝不落盘。
        expect 为空表示不做并发检测（改造前的行为，CLI 目前走这条）。

        落盘前仍会跑一遍 check_save，因此「预览通过 → 期间被人改动 → 提交」不会写出
        非法记录；但指纹检测才是发现「别人已经改了同一类型」的手段。
    */
    CommitOutcome commit_record(TypeRecord const& rec, StateFingerprint const& expect = {}) const;

    // ---------------- 批量迁移（T-12） ----------------

    /*
        把 typesDir 下仍是旧格式（可读且 < kSchemaVersion）的登记文件重新落盘为当前版本。

        apply=false 时只探测：不创建目录、不写任何文件。
        迁移前先跑 Registry::validate() 全量预检，有任何错误则一个文件都不写（errors 非空）。
        序列化复用 save_type_file / type_record_to_json，不存在第二份 to_json。
        已是当前版本的文件不重写，因此本命令幂等（第二次运行 changed 全为 false）。
    */
    MigrationReport migrate_types(bool apply);

    // ---------------- 分配器 ----------------

    /*
        按 config.json 的 allocator 选择创建分配器。
        失败抛 RegistryError（文本与改造前 main.cpp 的实现逐字一致）：
        service 分支在当前构建里明确失败，绝不静默退回本地分配（两个离线分支会撞 ID）。
    */
    std::unique_ptr<IdAllocator> make_allocator() const;

    // ---------------- 生成物 ----------------

    // 当前登记表对应的期望生成物（纯函数，不落盘）。load_all_types 失败时返回错误。
    Result<std::vector<GeneratedFile>> render_expected() const;

    // generatedDir 下实际存在的生成物文件名（升序）
    std::vector<std::string> generated_names() const;

private:
    fs::path           root_;
    RegistryConfig     cfg_;
    WorkspacePaths     paths_;
    Registry           registry_;
};

} // namespace sp_type
