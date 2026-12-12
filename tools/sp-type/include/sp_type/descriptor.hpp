// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type 描述符生成（T-50 / B1 单向流）

    把登记表里的 C++ 类型字面翻译成 sp-migrate 存档使用的稳定 desc 文本
    （如 "i32"、"vector:i64"、"map:string,i64"、"custom:42"），供：

      sp-type export-meta   生成 versions.dat（sp-migrate 读取的存档）
      sp-type check         在登记阶段暴露「B1 无法安全解释的类型」

    ============================ 词汇表边界 ============================
    只接受已定案的白名单（技术设计 §8.2 / T-50 任务书 §2）：
      - 原子别名：sp::u32 / u32 / std::uint32_t / int / std::string / ...
      - 一层容器：vector / deque / list / forward_list / set / unordered_set /
                  optional / atomic / array / map / unordered_map
      - 自定义类型：按 className / aliases 精确匹配登记表（R1–R5）

    任何超出这三类的表达式都明确失败，绝不猜测、绝不降级为 custom:0。
    容器内层再出现容器 → Unsupported（不允许嵌套）。
    含 const / & / * 的表达式 → Unparsable。

    ============================ 反查规则（R1–R5） ============================
      R1  字段 type 与某类型的 className 或 aliases 精确匹配 → custom:<typeId>
      R2  多个类型匹配 → AmbiguousCustomType（不得取第一个）
      R3  无法匹配且不是原子/容器 → UnresolvedCustomType
      R4  含 const / & / * → UnparsableTypeExpr
      R5  以上错误在 check 中可见（descriptor_problems），export-meta 中阻止写文件

    ============================ 刻意不做的部分 ============================
    - 不获取 registry 写锁：只读登记表，输出文件可写到任意路径。
    - renames 只推导「相邻已发布版本」：跨版本（如 1 -> 3）不回溯，逐段相邻即可覆盖。

    ============================ B2：自动 renames ============================
    版本快照里的字段 objectId（T-42 起可选落盘）是跨版本稳定的身份锚点：
    同一 objectId 在两个版本里换了名字 → 改名；新增/删除/调序/改类型都不产生 rename。
    旧快照（T-42 之前发布）没有 objectId，读回为 0，按保守策略不产生任何 rename。
*/

#include "sp_type/version_store.hpp"   // TypeRecord / VersionStore / fs

#include "sp_migrate/sp_migrate.hpp"   // TypeVersionMetaData（build_version_metadata 返回值）

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace sp_type {

enum class DescriptorError {
    None,
    Unsupported,          // UNSUPPORTED_DESCRIPTOR：超出词汇表（含容器嵌套）
    UnresolvedCustomType, // UNRESOLVED_CUSTOM_TYPE：既非白名单也查不到类型
    AmbiguousCustomType,  // AMBIGUOUS_CUSTOM_TYPE：className/aliases 命中多个类型
    UnparsableTypeExpr,   // UNPARSABLE_TYPE_EXPR：含 const / & / * 等无法安全识别的表达式
};

// 稳定错误码文本（与任务书 §2.3 的码名一致），用于日志/报告与测试断言。
char const* to_string(DescriptorError e);

struct DescriptorResult {
    std::string     desc;
    DescriptorError error = DescriptorError::None;
    std::string     message;   // 人类可读原因（error != None 时非空）

    bool ok() const { return error == DescriptorError::None; }
};

/*
    唯一实现：C++ 类型字面 → 存档 desc。

    types 用于 R1 自定义反查（调用方传 active 类型；本函数不做状态过滤）。
    cppType 允许带空白（如 "std::vector< sp::i32 >"），内部规范化后再匹配。
*/
DescriptorResult describe_cpp_type(std::string const& cppType,
                                   std::vector<TypeRecord> const& types);

/*
    export-meta 的统计与错误汇总。

    errors 非空表示一个字节都不应写（调用方据 dryRun 决定是否真的落盘）。
*/
struct ExportStats {
    std::size_t              types         = 0;   // 参与导出的 active 类型数
    std::size_t              versions      = 0;   // 生成的 TypeVersionMetaData 条数
    std::size_t              skippedOpaque = 0;   // opaqueCpp=true 被跳过的字段数
    std::vector<std::string> errors;              // 文件级 / 字段级错误（已含上下文）
};

/*
    B2：推导相邻两个版本的字段改名（旧名 -> 新名）。

    - 只按 field.objectId 配对；任一侧 objectId == 0 的字段不参与（旧快照 / 未分配）。
    - 同 objectId 且 name 不同 → 记一对；新增/删除/调序/改类型都不产生记录。
    - 输出按旧名升序，保证同一输入恒得同一顺序。
*/
std::vector<std::pair<std::string, std::string>>
compute_renames(std::vector<FieldRecord> const& prev,
                std::vector<FieldRecord> const& curr);

/*
    B2：把 active 类型的已发布快照翻译成 sp-migrate 版本元数据（含 renames）。

    - 版本来源与 export_versions_dat 相同：有快照逐版本（升序）；无快照当前记录一条。
    - 第 N 版（N > 首版）renames = compute_renames(上一版 fields, 本版 fields)。
    - 无快照 / 首版 / 旧快照（字段无 objectId）→ renames 为空。
    - 快照读取失败写入 errors，调用方应据此拒绝写文件。
    - 字段描述符错误也写入 errors（与 export_versions_dat 同一闸门）。
*/
std::vector<sp_migrate::TypeVersionMetaData>
build_version_metadata(std::vector<TypeRecord> const& all, VersionStore const& store,
                       std::vector<std::string>& errors);

/*
    生成 sp-migrate 存档（versions.dat）。

    - 只遍历 active 类型（墓碑跳过）。
    - 存在 registry/versions/<key>/<N>.json → 每个快照生成一条（structVer=N）。
    - 无快照 → 当前记录生成一条（structVer=max(currentVersion,1)）。
    - renames 由相邻快照的字段 objectId 推导（B2）；旧快照无 objectId 时保守为空。
    - opaqueCpp=true 的字段跳过并计数；false 走 describe_cpp_type。
    - 任一错误 → 不写文件，errors 收齐全部错误。
    - dryRun=true：只校验并返回统计，不建目录、不写文件。
    - 成功：sp_migrate::buildArchive → archiveToBytes → atomic_write_file(ExactBytes)。

    本函数不抛异常：IO / 存档构建失败也收进 errors，由 CLI 转成 exit 1。
*/
ExportStats export_versions_dat(std::vector<TypeRecord> const& all, VersionStore const& store,
                                fs::path const& out, bool dryRun);

/*
    check 用：返回全部字段级描述符错误。
    每条已格式化为「描述符错误: <key>.<field> — <原因>」。
    只检查 active 类型、opaqueCpp=false 的字段。
*/
std::vector<std::string> descriptor_problems(std::vector<TypeRecord> const& all);

} // namespace sp_type