---
name: stream-punk
description: StreamPunk C++ 跨语言序列化/查询框架的使用指南。涵盖工程初始化、C++ 类型定义与注册、类型登记与数据演进（sp-type：身份/保护策略/迁移/描述符导出）、多语言代码生成（TypeScript/JavaScript/Python/Go/Java/Kotlin/Rust）、metadata 提取、SPOI 增量查询协议，以及已知缺陷与验证状态说明。当用户要新建 StreamPunk 工程、定义或注册自定义类型、管理类型登记/改名/删字段/保护策略、生成目标语言代码、排查生成失败、或使用 SPOI 时使用。
---

# StreamPunk

跨语言序列化与增量查询框架。C++ 定义类型，生成到 7 种前端语言，通过 SPOI 协议做增量字段更新。

**这份文档只是路由表。** 具体操作在 `references/` 下，按你的意图选一个首读文件。

---

## 全局规则（任何任务都适用）

### 1. 事实来源优先级

冲突时**上位覆盖下位**，并记录冲突而非静默取一个：

```
CLI 实际输出 (sp-gen --help / 实跑)   ← 最高
源码 (include/、tools/sp-gen/)
本 Skill 的 references/
旧版 Skill（已废弃）                  ← 最低
```

目标语言是否可用，**只以 `references/generation-matrix.md` 为准**。它是唯一事实源，
其余文档引它而不复制它。

### 2. 能力状态必须带四态标注

| 状态 | 含义 |
|---|---|
| `VERIFIED` | 有可复现命令 + 实际输出，实测可用 |
| `UNVERIFIED` | 代码存在但未验证 |
| `NOT SUPPORTED` | 不提供。**这是设计决定，不是缺陷** |
| `BLOCKED` | 存在但因环境/配置无法验证。**不是功能失败** |

看到能力陈述没标状态，就当作 `UNVERIFIED` 处理。

### 3. 命令写法

- 真实可跑的命令用 ```powershell 代码块
- 含占位符的命令用 `<尖括号>` 并在块首说明
- 伪代码**不用**语言标记，改用纯文本并标注「【伪代码，不可直接执行】」

### 4. 旧 Skill 已废弃

`stream-punk-cpp-types`、`stream-punk-spoi`、`stream-punk-java` 等 14 个独立 Skill 名已废弃。
不要引用、不要按旧结构查找。

---

## 任务路由

**先选意图，只读那一个首读文件。** 不要预先加载其他文件。

| 我要做什么 | 首读 | 何时再看别的 |
|---|---|---|
| 新建一个 StreamPunk 工程 | `references/project-init.md` | 要定义类型→`cpp-types.md`；选生成目标→`generation-matrix.md` |
| 定义/注册 C++ 自定义类型 | `references/cpp-types.md` | 用 X 宏描述成员→`xmacro.md` |
| 管理类型登记（改名/删字段/保护策略/迁移/描述符） | `references/sp-type.md` | 完整语义→`docs/sp-type使用指南.md` |
| 生成目标语言代码 | `references/generation-matrix.md` | 需要完整参数→`sp-gen.md` |
| 生成或消费 metadata | `references/meta-extract.md` | 查该目标状态→`generation-matrix.md` |
| 使用 SPOI（协议/查询/Shadow） | `references/spoi.md` | 深入核心→`spoi-core.md`；查询→`spoi-query.md`；增量→`spoi-shadow.md`；跨语言→`spoi-cross-language.md` |
| 查 sp-gen 有哪些 target / 参数 | `references/sp-gen.md` | 状态依据→`generation-matrix.md` |
| 校验自己的工程符合规范 | `references/project-check.md` | `generation-matrix.md` |
| 看某个目标语言的细节 | `references/<语言>.md` | 总览→`generation-matrix.md` |

### 按语言查

| 语言 | 文件 | 直接生成 | meta 生成 |
|---|---|---|---|
| TypeScript | `references/typescript.md` | `-t ts` | `-t ts-meta` |
| JavaScript | `references/javascript.md` | **无** | **无** |
| Python | `references/python.md` | `-t py` | `-t py-meta` |
| Go | `references/go.md` | **无** | `-t go-meta` |
| Java | `references/java.md` | `-t java` | `-t java-meta` |
| Kotlin | `references/kotlin.md` | **无** | `-t kotlin-meta` |
| Rust | `references/rust.md` | **无** | `-t rust-meta` |

**各语言的前提条件与失效点各不相同，不要互相推断。** 完整状态（含 `VERIFIED`/`BLOCKED`）
见 `references/generation-matrix.md`。

### 第一句话就能判断的三种情况

1. **「生成出来的代码编译不过 / 数据不对」** → 先看 `references/generation-matrix.md`
   对应行的状态。若标 `UNVERIFIED` 或带缺陷编号，那是已登记的源码缺陷，不是你的用法错。
2. **「我要生成自己的类型，不是 demo 类型」** → 只有 `-meta` 或 `spoi-*` 系列会反映你的类型；
   `-t ts` / `-t py` / `-t java` 只输出内置 demo 类型。
3. **「我要用 JavaScript」** → 没有 `-t js`。设计上要走 `-t ts` → `tsc` → `.js`，
   而该路径当前 `UNVERIFIED`。
4. **「改名/删字段被拒绝」或「check 报未签署」** → 这是类型登记的保护策略，不是生成器问题；
   看 `references/sp-type.md`。

---

## 常见错误前提（先纠正，省得走弯路）

| 常见假设 | 实际情况 |
|---|---|
| 「`-t ts` 会生成我的类型」 | 不会。只输出内置 demo 类型。要自己的类型用 `-t ts-meta` |
| 「有 `-t js`」 | 没有。见上文第 3 条 |
| 「`-I/--include` 能指定类型目录」 | 死参数。传了不生效，`sp-gen` 静默忽略并 exit 0 |
| 「Kotlin 和 Java 差不多，应该一样能用」 | 不一样。Java 两条路径都通；Kotlin 必须先把 runtime 放到 CWD，且只编译单文件 |
| 「编译通过就说明生成代码可用」 | 不等于。已有的容器类型往返缺陷是**编译通过但数据错** |
| 「`spoi-*-exec` 应该有 7 个」 | 只有 3 个（py/ts/js）。静态语言用 `-accessor`，是设计不是缺失 |
| 「meta 提取有通用工具」 | 没有。要在工程内自己写一个 extractor，参考 `examples/12-gomoku` |

---

## 参考文件清单

| 文件 | 性质 | 内容 |
|---|---|---|
| `references/generation-matrix.md` | **单一事实源** | 全部 target × 全部维度的能力矩阵 |
| `references/generation-matrix.json` | **单一事实源**（机器可读） | 同上，供校验脚本消费 |
| `references/project-init.md` | 任务文档 | 从零建立工程 |
| `references/cpp-types.md` | 任务文档 | 类型定义与注册（`UseData` / `Xt_CustomType`） |
| `references/xmacro.md` | 任务文档 | X 宏成员描述 |
| `references/meta-extract.md` | 任务文档 | metadata 的生成与消费 |
| `references/sp-gen.md` | 参考 | 命令行完整参数与全部 target |
| `references/sp-type.md` | 参考 | 类型登记 CLI：身份/保护策略/迁移/描述符导出/GUI |
| `references/spoi.md` | 任务文档 | SPOI 总览与角色划分 |
| `references/spoi-core.md` | 任务文档 | 核心协议、builder、executor、accessor |
| `references/spoi-query.md` | 任务文档 | 查询侧用法 |
| `references/spoi-shadow.md` | 任务文档 | 增量更新 |
| `references/spoi-cross-language.md` | 任务文档 | 跨语言链路与约束 |
| `references/project-check.md` | 任务文档 | 工程自检 |
| `references/typescript.md` 等 7 个语言文件 | 任务文档 | 各语言细节 |

---

## 验证

本 Skill 自带静态校验（旧 Skill ID 残留、target 全量覆盖、四态标注缺失、manifest/hash）。
流程见 `references/project-check.md`。

**注意**：该脚本的前身 `verify_skill_api.ps1` 存在「0 命中报通过」的假绿问题。
新版实现必须先保证**零覆盖即失败**。
