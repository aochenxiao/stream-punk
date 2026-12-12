// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type 登记表读写与校验（T1）

    目录约定（计划 §4）：
        registry/types/<key>.json      每类型一个文件，Git 为真源
    key 与文件名必须一致，写入前会校验 key 为文件系统安全字符集。

    校验规则（计划 §5、§6.1、§11 Task 1）：
        1. typeId 全局唯一
        2. key    全局唯一
        3. 墓碑保留：status=deleted 的 typeId 不得被其它类型使用（永不复用）
        4. key / typeId 一旦存在不可变更；className 变更时旧名必须进 aliases
        5. schemaVersion 必须是当前支持的值

    T-10：本层是校验规则的唯一实现处，Core API（core.hpp）只调用它、不复制规则。
    为了让调用方可靠区分失败原因，ValidationError 携带机器可读的 ErrorCode，
    写入失败抛 RegistryError（std::runtime_error 的子类，what() 文本与改造前逐字节一致）。
*/

#include "sp_type/error_code.hpp"
#include "sp_type/model.hpp"

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

/*
    前置声明：type_record_to_json() 返回 sp::JsonVal，但本头文件刻意不 include
    StreamPunkJson.hpp —— 那会连带引入整个 StreamPunk.hpp，让「只想读登记表」的调用方
    背上运行时的编译成本（model.hpp 的注释也说明了同一取舍）。

    必须写在 namespace sp_type **之外**：写在内层会声明出 sp_type::sp::JsonVal，
    与 registry.cpp 里真实的 ::sp::JsonVal 是两个不同实体，链接期才炸。
    返回不完整类型是合法的，只有真正调用并用到其成员的翻译单元才需要完整定义。
*/
namespace sp {
struct JsonVal;
} // namespace sp

namespace sp_type {

namespace fs = std::filesystem;

// 一条校验失败。file 为出错的文件名（跨记录规则用 <key>.json），message 为中文说明。
// code 是机器可读类别（T-10）；to_string() 的文本保持改造前不变。
struct ValidationError {
    std::string file;
    std::string message;
    // code 追加在末尾：既有 `{file, message}` 聚合初始化仍然有效（Spike-04 S1-D 的教训：
    // 给已有聚合类型加成员必须追加末尾，否则位置化初始化会静默错位/编译失败）
    ErrorCode   code = ErrorCode::Ok;

    std::string to_string() const;
};

/*
    登记表读写失败。what() 与改造前 std::runtime_error 的文本完全一致，
    因此既有 catch(std::exception) 与文本断言不受影响；code() 是新增的分类信息。
*/
class RegistryError : public std::runtime_error {
public:
    RegistryError(ErrorCode code, std::string const& message)
        : std::runtime_error(message), code_(code) {}

    ErrorCode code() const noexcept { return code_; }

private:
    ErrorCode code_;
};

// 记录级校验（不含跨记录规则）：字段完整性、schemaVersion、key 字符集等。
std::vector<ValidationError> validate_record(TypeRecord const& rec, std::string const& file);

// 全局校验：在记录级之上检查 key / typeId 唯一（含墓碑）。objectId 也在这一层查全局唯一。
std::vector<ValidationError> validate_records(std::vector<TypeRecord> const& recs);

/*
    ============================ 版本规范化（T-11） ============================

    把任意**可读**版本的记录就地升级到当前 kSchemaVersion 语义。这是唯一的规范化入口：

        normalize(rec, 1)   补 objectId（类型级按 key 派生、字段级按数组序编号），版本置 2
        normalize(rec, 2)   幂等；只补「完全没分配过」（objectId == 0）的情况

    from_json() 读完立刻调用它，save_type_file() 落盘前再调用一次，
    因此**离开读取路径之后，全程序只见当前版本的语义**。

    幂等性是「同一份 v1 输入多次迁移 → 逐字节相同」的前提：
    已有 objectId 的字段永不重算（重算 = 身份漂移）。
*/
void normalize(TypeRecord& rec, std::uint32_t fromVersion);

/*
    类型级 objectId 的派生函数（FNV1a64(key) & 0x7FFFFFFF，0 改成 1）。

    暴露给 main.cpp 的 `add` 与测试：新建类型时用它预置 objectId，行为与 normalize 完全一致
    （因为是同一个函数）。**它不是分配器**：不读 registry/ids.json、不写任何高水位。
*/
std::uint32_t derive_type_object_id(std::string_view key);

/*
    本记录内下一个可用的字段级 objectId（= max(fields[], deletedFields[]) + 1）。

    新增字段（`field add`）用它取号。墓碑参与取值 → 删掉的 id 永不复用。
*/
std::uint32_t next_field_object_id(TypeRecord const& rec);

/*
    把一个字段从 fields 搬到 deletedFields（字段墓碑），保留其 name/type/default/objectId。

    这是 `field remove` 从 T-11 起的写入方式：**不再把字段从记录里抹掉**，
    否则「本类型内最大 id + 1」会在删掉末尾字段后算回同一个号 —— 那就是 id 复用。

    返回值：true = 找到了该字段并已搬走；false = 没找到（调用方照常报「字段不存在」）。
*/
bool retire_field(TypeRecord& rec, std::string const& name);

// 单文件读写。解析失败或字段类型不符抛 RegistryError（消息带文件名）。
TypeRecord load_type_file(fs::path const& file);
void       save_type_file(fs::path const& file, TypeRecord const& rec);

/*
    只读登记文件的 schemaVersion（T-12 迁移的前置探测）。

    用真实 JSON 解析而不是手工扫字符：解析失败 / 顶层不是对象 / 字段缺失或类型不符
    一律抛 RegistryError（消息带文件名）。迁移据此决定「跳过 / 升级 / 报错」，
    与 load_type_file 走同一套解析规则。
*/
std::uint32_t read_schema_version(fs::path const& file);

/*
    登记记录的唯一序列化实现（T-10）。

    改造前有两份实现（registry.cpp:92 的 to_json 与 main.cpp:209 的 record_to_json），
    字段清单相同但分别演进的风险很高（T-11 加 objectId 时极易只改一处）。
    现在两者合并到这里：registry.cpp 内部与 CLI 的 --json 输出都调用它。

    输出字段：schemaVersion / key / typeId / className / aliases / status /
              sourceFile / currentVersion / fields[]，deletedReason 仅在非空时输出。
    JsonVal 的对象底层是 std::map，因此键按字母序排列（JSON 对象顺序无语义）。
*/
sp::JsonVal type_record_to_json(TypeRecord const& rec);

class Registry {
public:
    explicit Registry(fs::path typesDir);

    fs::path const& types_dir() const { return dir_; }
    fs::path        path_for(std::string_view key) const;

    // 扫描 typesDir 下全部 *.json，按文件名排序（保证结果稳定）。
    // 目录不存在视为空登记表。任一文件解析失败即抛出。
    std::vector<TypeRecord> load_all() const;

    // 全量校验：收集所有错误而不在第一个错误处停止（供 sp-type check 使用）。
    std::vector<ValidationError> validate() const;

    /*
        写入前规则检查（T-10 新增）：**不落盘**，把会阻止写入的问题全部返回。

        这是 save() 的规则实现本体，也是 Core API 的 preview 与 commit 共用的唯一路径。
        返回空表示可以安全写入。检查项与 save() 完全一致：
          - 记录级规则通过
          - 目标文件已存在时，key / typeId 不可变更
          - 墓碑不可复活（复活的 typeId 会与其自身墓碑冲突，等于复用历史身份）
          - className 变更时旧类名必须出现在 aliases 中
          - typeId 不得与同目录其它类型（含墓碑）冲突

        每条 ValidationError 都带 file（<key>.json）与机器可读 code。
        注意：本方法自身仍可能因「目录不可读 / 已有文件损坏」抛 RegistryError ——
        那不是「记录不合法」，而是「无法判断是否合法」，必须让调用方看到。
    */
    std::vector<ValidationError> check_save(TypeRecord const& rec) const;

    /*
        写入单个类型文件。规则检查委托给 check_save()，任一违规即抛 RegistryError，
        文件不被修改。what() 文本与改造前逐字一致（check_save 的每条 message
        拼成 "文件: 原因" 后作为 what）：
          - 记录级不合法 → code = RecordInvalid
          - 身份冲突类     → 对应的 KeyImmutable / TypeIdImmutable / TombstoneRevive /
                            AliasMissing / TypeIdConflict
    */
    void save(TypeRecord const& rec) const;

private:
    // 排序后的 *.json 绝对路径列表
    std::vector<fs::path> files() const;

    fs::path dir_;
};

} // namespace sp_type
