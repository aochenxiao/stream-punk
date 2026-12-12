# 变更记录

本文件记录 StreamPunk Skill 的结构性变更。

格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)。
版本号遵循 [语义化版本](https://semver.org/lang/zh-CN/)。

---

## [2.1.0] — 2026-12-09

### 新增（Added）

| 文件 | 说明 |
|---|---|
| `references/sp-type.md` | 类型登记 CLI：身份（key/typeId/objectId）、保护策略与审批、v1→v2 迁移、描述符导出、`--json`/`--dry-run`、只读/可编辑 GUI、常见坑 |

工作区配套（不属于本包 MANIFEST）：`.trae/skills/stream-punk-sp-type/SKILL.md`，供 Agent 在类型登记任务中直接加载。

### 变更（Changed）

- `SKILL.md`：description 加入「类型登记与数据演进」；任务路由、参考清单、「第一句话判断」补充 sp-type 入口。
- 版本升至 `2.1.0`（新增 reference，向后兼容）。

---

## [2.0.0] — 2026-12-05

**这是一个破坏性变更版本。** 旧 Skill 名全部失效，目录结构完全重做。

### 变更性质

从「14 个独立 Skill」合并为「1 个统一 Skill + 20 份 reference」。

**为什么破坏性**：导入方式变了。以前导入 14 个，现在只导入 1 个。
旧的引用路径全部失效。

---

### 新增（Added）

| 文件 | 说明 |
|---|---|
| `SKILL.md` | 统一入口：全局规则、任务路由、渐进式加载 |
| `README.md` | 包结构与导入说明 |
| `CHANGELOG.md` | 本文件 |
| `references/generation-matrix.md` | **单一事实源**：全部 target × 全部维度的能力矩阵 |
| `references/generation-matrix.json` | 同上，机器可读版 |
| `references/spoi-core.md` | 从旧 `spoi.md` 拆出的核心协议（含 36 行操作码全表） |
| `references/spoi-query.md` | 查询侧用法（Pipe 19 适配器 + Builder 15 方法） |
| `references/spoi-shadow.md` | 增量更新（54 个测试用例为行为依据） |
| `references/spoi-cross-language.md` | 跨语言链路与约束 |

### 变更（Changed）

**全部 12 份 reference 已重写**，共同变化：

1. **每条结论挂来源**：源码行号、实测数据、或测试用例号。无来源的陈述不作为结论。
2. **能力状态四态标注**：`VERIFIED` / `UNVERIFIED` / `NOT SUPPORTED` / `BLOCKED`。
3. **区分「设计决定」与「缺陷」**：前者标 `NOT SUPPORTED`，后者标 `BLOCKED` 并给缺陷编号。

逐份说明：

| 文件 | 主要变更 |
|---|---|
| `project-init.md` | 516→358 行。按项目类型分流（纯 C++ / 跨语言），纯 C++ 路径不再强制 metadata；修正 `-t js` 等无效命令；`py-meta`/`go-meta`/`rust-meta` 改标 `BLOCKED` |
| `cpp-types.md` | 重写。修正两处错误结论：反序列化未注册类型是**抛 `SpTypeError`** 不是崩溃；手写 `TypeDesc` 是**编译期重复特化错误**不是静默丢失。补充 `custom_type.hpp` 须工程自备、`fromJsonStream` 桩必须提供 |
| `meta-extract.md` | 重写。明确「没有通用提取器」；纠正 magic ASCII 为 `DMPS`（非 `SPMD`）；6 个 meta target 逐个标状态；指出 `examples/14-tank-battle` 的 extractor 是孤立残留 |
| `sp-gen.md` | 重写。由脚本从矩阵生成，保证逐项一致；`-I` 死参数附两独立证据；21 个 `VERIFIED` target 全部实跑验证 |
| `spoi.md` | 从 349 行拆分为总览 + 核心两册，21 个旧标题逐一给出新位置，无静默丢弃 |
| `xmacro.md` | 重写。严格区分「通用 C++ 技巧」与「StreamPunk 当前实现」；20 个宏逐个核对定义行号；纠正 `SpToken` 值（`i32=1`→`32`、`f64=3`→`35`、`string=50`→`9`） |
| `project-check.md` | 174→370 行。建立 L1 静态/L2 编译/L3 运行/L4 语义四级检查，grep 降级为「仅供参考，不是结论」；含 `UNKNOWN`/`BLOCKED` 分类 |
| `typescript.md` | 重写。区分手写 runtime 与生成产物的命名差异；`RISK-013` 容器静默错位给出 40 字节逐字节分析 |
| `javascript.md` | 重写。`-t js` 不存在（真实 CLI 证据）；纠正命名风格为 snake_case（82 个方法中 77 个） |
| `python.md` | 重写。`RISK-014` 根因展开到生成代码形态；指出 I/O 并非完全对称 |
| `go.md` | 重写。0 字节产物如实标记，根因到源码行号；Go 专属注意事项 9 项 |
| `java.md` | 重写。区分 runtime 与生成产物（`read_obj`/`write_obj` 是注入的）；读写不对称 10 项逐条列出 |
| `kotlin.md` | 重写。三步前置缺一不可，含产物大小判据（2214 B 失败 / 11087 B 正常） |
| `rust.md` | 重写。0 字节产物与 Go 同一缺陷模式；61 个方法全 snake_case |

### 移除（Removed）

**14 个旧 Skill 名称全部废弃**，不再作为独立 Skill 存在：

| 旧 Skill 名 | 迁移到 |
|---|---|
| `stream-punk-cpp-types` | `references/cpp-types.md` |
| `stream-punk-go` | `references/go.md` |
| `stream-punk-java` | `references/java.md` |
| `stream-punk-js` | `references/javascript.md` |
| `stream-punk-kotlin` | `references/kotlin.md` |
| `stream-punk-meta-extract` | `references/meta-extract.md` |
| `stream-punk-project-check` | `references/project-check.md` |
| `stream-punk-project-init` | `references/project-init.md` |
| `stream-punk-py` | `references/python.md` |
| `stream-punk-rust` | `references/rust.md` |
| `stream-punk-sp-gen` | `references/sp-gen.md` |
| `stream-punk-spoi` | `references/spoi.md` + `spoi-core.md` + `spoi-query.md` + `spoi-shadow.md` + `spoi-cross-language.md` |
| `stream-punk-ts` | `references/typescript.md` |
| `stream-punk-xmacro` | `references/xmacro.md` |

**注意 `stream-punk-spoi` 被拆成 5 份**：原文件 349 行涵盖协议、查询、增量、跨语言四类内容，
混在一起导致每次都全量加载。现在按用途拆开，按需读一份。

**兼容说明**：如果你有外部脚本或笔记引用了旧 Skill 名，请按上表替换为
`stream-punk` Skill 内的对应 reference 路径。旧名字不会再被识别。

### 修正（Fixed）

本次重写修正了旧文档中的**实质性错误结论**（不是排版问题）：

| 旧文档的结论 | 实际情况 | 依据 |
|---|---|---|
| 反序列化未注册类型会崩溃 | **抛 `SpTypeError`**，不崩溃不越界 | 源码 + 实测 |
| 手写 `TypeDesc` 会静默丢失 | **编译期重复特化错误**，走不到运行期 | 编译实测 |
| metadata magic 的 ASCII 是 `SPMD` | **`DMPS`**（小端落盘后） | 两个真实文件字节验证 |
| `SpToken` 值 `i32=1` / `f64=3` / `string=50` | **`32` / `35` / `9`** | 按 `Xt_Type` 展开顺序计算 + 真实 meta.bin 交叉验证 |
| SPOI 操作码 35 个 | **36 个**（`0x00`–`0x23`） | `Xt_SPOI_ops` 宏提取 |
| 存在 `-t js` | **不存在**，exit=1 | CLI 实测 |
| `-I/--include` 可指定类型目录 | **死参数**，静默忽略 exit 0 | 源码 + 两个不同 `-I` 产物 sha256 相同 |
| 只 include `StreamPunkSPOI.hpp` 就能查询 | **没有查询 API**，须用 SPOIRange/SPOIBuilder | 源码验证 |
| `py-meta`/`go-meta`/`rust-meta` 可用 | 三个全 **`BLOCKED`** | 实测 0 字节/不可用产物 |

### 已知限制（Known Limitations）

本版本如实记录了 5 个阻塞发布的源码缺陷，全部**无法通过文档修复**：

| 编号 | 严重度 | 说明 |
|---|---|---|
| `RISK-005` | critical | 6 个 meta target 中 3 个产 0 字节（`py-meta`/`go-meta`/`rust-meta`），`kotlin-meta` 依赖 CWD runtime |
| `RISK-008` | critical | `-t ts` 产物有 100 个 TS 语法错误 |
| `RISK-009` | critical | SPOI 线格式不对称：builder 写 u32、executor 读 varint（同语言内也不兼容） |
| `RISK-013` | critical | TS 容器元素 `writeObj` 写 typeID 而 `from(i)` 不读，静默数据错位 |
| `RISK-014` | critical | Python `PyMemberInfoImpl.hpp:30` 硬编码 `value` 无占位符，容器写入抛 AttributeError |

另有 11 条中高severity 缺陷，完整清单见计划的 `ARTIFACT_ROOT:residual-risks.json`。

### 发布等级

**PREVIEW**（不是 FORMAL）。

理由：5 个 `blocks_release: true` 的缺陷全部是上游源码问题，
本次工作范围是 Skill 文档重构，不含修复生成器源码。

Skill 本身的质量（结构、来源可追溯性、边界标注）已达到可发布标准；
但从「用户能否用它顺利完成任务」的角度，Go/Rust/JS 三条路径当前不可用，
TS/Python 的容器能力有缺陷，必须在文档里如实标注而非假装可用。

---

## 旧版本

本 CHANGELOG 从 2.0.0 开始记录。

1.x 时期为 14 个独立 Skill，无统一变更记录。旧内容已通过 git 历史保留：
`skills/stream-punk-*/SKILL.md`（已删除，见 `Removed` 节）。
