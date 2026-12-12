// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once
// ============================================================
// sp_migrate.hpp — StreamPunk 数据版本演进：一次性编译的转换核心（公开 API）
//
// 两个交付物：
//   1. sp-migrate 可执行文件：CLI 批量转换（list / preview / convert / info）
//   2. sp-migrate-lib 静态库：include 本头 + 链接 lib，在自己的程序里调用
//
// 设计要点：
//   - 翻译核心（sp::sp_version）只编译一次，此后仅依赖"元数据存档"工作，
//     不依赖任何业务 C++ 类型（业务类型可删除/演进，存档仍在，旧数据照常转换）。
//   - 存档中的字段类型描述使用稳定文本形式（如 "i32"、"vector:i64"、
//     "map:string,i64"、"opt:string"、"array:3:i32"、"custom:<typeID>"），
//     不存编译期枚举数字，保证跨编译单元/跨 StreamPunk 版本稳定。
//   - 业务侧导出存档：include <sp_migrate/sp_migrate_export.hpp>（模板），
//     见 sp_migrate_export.hpp 的注释。
//
// 用法（转换侧 / 用户程序）：
//   auto arc  = sp_migrate::loadArchiveFile("versions.dat");
//   auto res  = sp_migrate::migrateRecord(arc, recordBytes, 0 /*最新*/, {});
//   // res.bytes 为新版本完整记录（含新数据头）；
//   // res.dropped / res.filledDefault 为迁移报告（丢弃的字段 / 填默认值的字段）
//
// 描述符文本语法（存档内稳定格式）：
//   原子      : u8 u16 u32 u64 i8 i16 i32 i64 f32 f64 ch ch8 ch16 ch32 bl
//              string [string:<ch>]   path   custom:<typeID>
//   单子      : opt:<D> atomic:<D> vector:<D> deque:<D> list:<D>
//              flist:<D> set:<D> uset:<D>
//   数组      : array:<N>:<D>
//   映射      : map:<K>,<V>  umap:<K>,<V>   （K/V 为复合时可用括号包裹）
//   分组      : ( <D> )
// ============================================================

#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace sp_migrate {

// 统一错误类型
struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// ---------------- 导出侧数据结构（业务侧用，见 sp_migrate_export.hpp） ----------------

struct FieldMeta {
    std::string name;   // 字段名
    std::string desc;   // 文本描述符，如 "i32"、"vector:i32"、"opt:string"
};

struct TypeVersionMetaData {
    uint32_t typeID = 0;
    std::string className;
    uint32_t structVer = 0;
    std::vector<FieldMeta> fields;
    // 相对父版本的改名记录（旧名 → 新名）；只有改名需要显式记录
    std::vector<std::pair<std::string, std::string>> renames;
};

// ---------------- 查询 / 结果 ----------------

struct VersionInfo {
    uint32_t typeID = 0;
    std::string className;
    uint32_t structVer = 0;
    uint64_t fingerprint = 0;
};

// 迁移预览（安全网）：先看会丢什么 / 填什么，再执行
struct Preview {
    std::vector<std::string> dropped;        // 源端有、目标端没有 → 丢弃
    std::vector<std::string> filledDefault;  // 目标端新增、源端缺省 → 填默认值
};

struct MigrateResult {
    std::vector<uint8_t> bytes;              // 新版本完整记录（含新数据头）
    std::vector<std::string> dropped;
    std::vector<std::string> filledDefault;
};

// 语义换算规则（工具模式替代 C++ 回调）：目标字段数值 × scale
struct ConvertRule {
    std::string member;    // 目标字段名；空 = 任意字段
    std::string fromType;  // 源描述符（如 "f64"）；空 = 任意
    std::string toType;    // 目标描述符；空 = 任意
    double scale = 1.0;    // 换算系数
};

// ---------------- 存档 ----------------

class Archive {
public:
    Archive();
    ~Archive();
    Archive(Archive&&) noexcept;
    Archive& operator=(Archive&&) noexcept;
    Archive(Archive const&) = delete;
    Archive& operator=(Archive const&) = delete;

    bool empty() const;
    size_t typeCount() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    friend Archive buildArchive(std::vector<TypeVersionMetaData> const&);
    friend std::vector<uint8_t> archiveToBytes(Archive const&);
    friend Archive archiveFromBytes(std::span<const uint8_t>);
    friend std::vector<VersionInfo> listVersions(Archive const&);
    friend Preview previewMigration(Archive const&, uint32_t, uint32_t, uint32_t,
                                    std::vector<ConvertRule> const&);
    friend MigrateResult migrateBody(Archive const&, uint32_t, uint32_t,
                                     std::span<const uint8_t>, uint32_t,
                                     std::vector<ConvertRule> const&);
};

// 从业务侧收集的版本元数据构建存档（顺序无关，内部按 typeID/structVer 排序）
Archive buildArchive(std::vector<TypeVersionMetaData> const& versions);

// 存档 ↔ 字节流（文件里就是这个字节流）
std::vector<uint8_t> archiveToBytes(Archive const& a);
Archive archiveFromBytes(std::span<const uint8_t> bytes);

// 存档文件 IO
Archive loadArchiveFile(std::string const& path);
void saveArchiveFile(Archive const& a, std::string const& path);

// 列出存档中的所有 (typeID, structVer) 版本
std::vector<VersionInfo> listVersions(Archive const& a);

// 迁移预览（不写文件）
Preview previewMigration(Archive const& a, uint32_t typeID, uint32_t fromVer,
                         uint32_t toVer /* 0 = 最新 */,
                         std::vector<ConvertRule> const& rules = {});

// 迁移一条完整记录（含 SPV1 数据头；typeID/fromVer 从头部读取）
MigrateResult migrateRecord(Archive const& a, std::span<const uint8_t> record,
                            uint32_t toVer /* 0 = 最新 */,
                            std::vector<ConvertRule> const& rules = {});

// 迁移一段 body（不含数据头，需显式给出 typeID/fromVer）
MigrateResult migrateBody(Archive const& a, uint32_t typeID, uint32_t fromVer,
                          std::span<const uint8_t> body, uint32_t toVer /* 0 = 最新 */,
                          std::vector<ConvertRule> const& rules = {});

// ---------------- 描述符文本化（导出模板与工具共用） ----------------

// SpToken 描述符序列 → 稳定文本（如 {vector,i32} → "vector:i32"）
std::string descriptorToString(std::vector<uint32_t> const& desc);
// 稳定文本 → SpToken 描述符序列（加载存档时重建）
std::vector<uint32_t> descriptorFromString(std::string const& s);

} // namespace sp_migrate
