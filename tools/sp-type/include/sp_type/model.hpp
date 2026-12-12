// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

/*
    sp-type 类型模型（T1，T-11 引入 objectId 后升到 schemaVersion 2）

    字段与计划 §5「类型登记文件」示例一一对应：
        schemaVersion / key / typeId / className / aliases / status /
        sourceFile / fields[] / fields[].name / fields[].type /
        fields[].defaultValue / fields[].opaqueCpp / currentVersion

    T11 追加可选字段 deletedReason（墓碑原因）：老的登记文件没有它，缺失按「未记录」
    处理，序列化时省略。

    T-11 追加 objectId（类型级 + 字段级稳定内部 ID）与 deletedFields（字段墓碑）：
    用途只有一个 —— 让保护策略与变更历史能**跟随对象身份**（改名 / 改类型 / 调序后
    仍指向同一对象）。objectId **不进生成物、不进协议、不进版本快照、不进数据转换路径**。

    ============================ 「旧文件字节不变」承诺的收缩（T-11） ============================

    T11 时的承诺是「旧登记文件读回再写，字节不变」。schemaVersion 升到 2 之后，
    这条承诺**对 schemaVersion 字段本身不再成立**：任何一次写盘都会把
    `"schemaVersion": 1` 改写成 `2`（这是方案 B 的惰性迁移，是刻意行为，不是缺陷）。

    现在仍然成立的收缩版承诺：
      - 新增的**可选**字段（deletedReason / objectId / deletedFields）在「无需迁移」时
        不影响旧文件的其他字节；deletedReason 空、deletedFields 空时**不输出**该键。
      - 读 → 写 → 再读 → 再写 是**字节幂等**的（第二次写与第一次写逐字节相同）。

    本头文件刻意不依赖 StreamPunk 运行时（不 include StreamPunk.hpp），
    以便 CLI(T3)、GUI(T8)、生成器(T5) 只共享数据模型，不承担运行时的编译成本。
*/

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace sp_type {

/*
    当前登记文件格式版本。只有登记文件结构发生不兼容变化时才递增。

        1  已冻结：无 objectId / 无 deletedFields
        2  当前  ：引入 objectId（类型级 + 字段级）与 deletedFields（字段墓碑）

    T-11 的兼容策略是「方案 B」：**读 v1 + v2，写总是 v2**（惰性迁移）。
    理由：本仓是多 Agent 并行工作流，只支持 v2 会让所有尚未 rebase 的分支在合并时
    构建失败（e2e 夹具 + 校验 + CI 一起红）。读 v1 让老分支照常工作，写 v2 让迁移自动收敛。
*/
inline constexpr std::uint32_t kSchemaVersion = 2;

/*
    可读取的历史版本集合。写入总是 kSchemaVersion，读入接受这个集合内的任意版本，
    并由 normalize() 就地升级到 kSchemaVersion 语义。

    为什么是常量数组而不是 `v == 1 || v == 2`：第 3 次升版本时只改这一行 + normalize()
    加一个 case，不需要在读取路径里再翻一遍。
*/
inline constexpr std::uint32_t kReadableSchemaVersions[] = {1, 2};

// 该版本是否可读（写路径的版本校验与 from_json 的规范化判定共用这一个谓词）。
inline constexpr bool is_readable_schema_version(std::uint32_t v) {
    for (std::uint32_t readable : kReadableSchemaVersions) {
        if (readable == v) return true;
    }
    return false;
}

// 类型生命周期状态。deleted 为墓碑：文件保留，typeId 永不复用。
enum class TypeStatus { Active, Deleted };

// 与 JSON 中的 "active" / "deleted" 互转；非法值抛 std::invalid_argument。
char const* to_string(TypeStatus s);
TypeStatus  type_status_from_string(std::string_view s);

/*
    T-20：对象级保护策略（仅存储与展示，**不实现拦截**）。

        Allow  默认。未显式设置时不写 protection 键。
        Ask    需要人工确认（许可机制属 T-5a，待用户裁定；T-20 只记录策略）。
        Deny   禁止变更（六类路径的执行判定属 T-21）。

    protection 不进 generated/、不进版本快照、不进数据转换路径。
*/
enum class Protection { Allow, Ask, Deny };

// 与 JSON 中的 "allow" / "ask" / "deny" 互转；非法值抛 std::invalid_argument。
char const* to_string(Protection p);
Protection  protection_from_string(std::string_view s);

// 单个字段。fields 的顺序就是生成到 C++ struct 里的成员顺序。
struct FieldRecord {
    std::string name;
    std::string type;
    std::string defaultValue;
    // true 表示 type / defaultValue 是任意 C++ 原文，工具原样输出、不做结构化解释
    bool        opaqueCpp = false;
    /*
        字段级稳定内部 ID（T-11）。0 = 「尚未分配」，由 normalize() 在读取/写入边界
        按「本类型内最大 id + 1」补上（见 registry.hpp 的 normalize 说明）。

        **必须追加在末尾**：test/ 里有 42 处 `FieldRecord{"name","type","def",false}`
        位置化聚合初始化，插到中间会让它们全部编译失败（Spike-04 P8 实测）。
    */
    std::uint32_t objectId = 0;
    /*
        T-20：字段级保护策略。追加在末尾并带默认成员初始化器，
        保证 test/ 里既有的位置化聚合初始化（4 元素）继续编译。
    */
    Protection protection = Protection::Allow;
};

/*
    一个类型的完整登记记录（registry/types/<key>.json）

    注意：本结构**不能用位置化聚合初始化**（已有 11 个成员且带默认成员初始化器）。
    objectId / deletedFields 追加在末尾，既有 `TypeRecord r; r.xxx = ...` 写法不受影响。
*/
struct TypeRecord {
    std::uint32_t            schemaVersion = kSchemaVersion;
    std::string              key;          // 永久逻辑身份，创建后不可修改
    std::uint32_t            typeId = 0;   // 永久数字身份（与 sp::Sz / u32 对齐），永不复用
    std::string              className;    // 当前 C++ 类名，可修改；旧名进 aliases
    std::vector<std::string> aliases;
    TypeStatus               status = TypeStatus::Active;
    std::string              sourceFile;   // 手写类型头文件路径，可为空
    std::vector<FieldRecord> fields;
    std::uint32_t            currentVersion = 1;  // 当前数据版本号
    // 墓碑原因（T11）：delete --reason 的审计线索。可选字段——老的登记文件没有它，
    // 空字符串表示未记录，序列化时省略。
    std::string              deletedReason;
    /*
        类型级稳定内部 ID（T-11）。由 key 派生（registry.cpp 的 derive_type_object_id），
        因此是「输入内容的纯函数」：同一 key 恒得同一 id，不读 registry/ids.json，
        不给并行分支留撞号空间。0 = 未分配，读/写边界由 normalize() 补上。
    */
    std::uint32_t            objectId = 0;
    /*
        字段墓碑（T-11）。`field remove` 不再把字段从历史里抹掉，而是搬到这里：
        保留 name / type / defaultValue / opaqueCpp / objectId，因此该 objectId **永不复用**
        （否则删掉 tail 字段后再加一个，max+1 会算回同一个号）。

        - 墓碑**不参与**生成（generator 只读 fields）、不参与版本快照、不参与 diff。
        - 空时不序列化，因此没有删过字段的旧文件字节不变。
        - 「删除后重建同名字段」得到的是**新** objectId（重命名/重建不继承旧身份）。
        - 字段拆分/合并的身份规则不在 T-11 范围内（PM 已明确排除）。
    */
    std::vector<FieldRecord> deletedFields;
    /*
        T-20：类型级保护策略。追加在末尾，默认 Allow 且不序列化，
        因此不改变未设置策略的旧登记文件字节。
    */
    Protection protection = Protection::Allow;
};

/*
    registry/config.json 的最小集合：分配器选择 + 生成目录。
    T1 只保留字段，不做读写（config 命令属 T3，生成目属于 T5）。
*/
struct RegistryConfig {
    std::string allocator = "local";   // "local"（单用户/单 Agent）| "service"（并发）
    std::string serviceUrl;            // allocator == "service" 时使用
    std::string typesDir = "registry/types";
    std::string generatedDir = "generated";
};

} // namespace sp_type
