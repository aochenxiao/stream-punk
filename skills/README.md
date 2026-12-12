# StreamPunk Skill

流式序列化与增量查询框架 StreamPunk 的统一 Agent Skill 包。

导入时**只导入 `stream-punk` 这一个 Skill**；入口是 `SKILL.md`，详细资料在 `references/` 里按需读取。

---

## 结构

```
stream-punk/
├── SKILL.md          唯一入口：全局规则、任务路由、渐进式加载
├── README.md         本文件：包结构、导入方式、版本说明
├── CHANGELOG.md      变更记录
└── references/       20 份按主题拆分的资料
```

---

## 导入

把整个 `stream-punk/` 目录放进平台的 skills 目录即可。

**必须保留 `SKILL.md` 与 `references/` 同级**——不要只复制 `SKILL.md`，
否则所有引用都会断链。

---

## 使用

Agent 先读 `SKILL.md`，识别任务意图后**只打开对应的那一个** `references/*.md`。

**不要预加载全部 reference。** 这个包按渐进式加载设计：
`SKILL.md` 是路由表，20 份 reference 是目的地。

---

## references 索引（20 份）

### 单一事实源（2 份）

| 文件 | 作用 |
|---|---|
| `generation-matrix.md` | **全部 target × 全部维度的能力矩阵**，目标语言可用性只以此为准 |
| `generation-matrix.json` | 同上，机器可读版，供校验脚本消费 |

这两份是唯一事实源。其余文档引用它，**不复制它**。

### 任务文档（11 份）

| 文件 | 什么时候读 |
|---|---|
| `project-init.md` | 从零建立工程（含红线与检查清单） |
| `cpp-types.md` | 定义/注册 C++ 类型（`UseData` / `Xt_CustomType`） |
| `xmacro.md` | 用 X 宏描述成员（语法与反模式） |
| `meta-extract.md` | 生成或消费 metadata |
| `sp-gen.md` | 查命令行参数与全部 target |
| `project-check.md` | 校验工程合规（L1–L4 分级检查） |
| `spoi.md` | SPOI 总览与角色划分 |
| `spoi-core.md` | 核心协议、操作码、Builder/Executor/Accessor |
| `spoi-query.md` | 查询侧用法（Pipe / Builder 两种风格） |
| `spoi-shadow.md` | 增量更新（Shadow） |
| `spoi-cross-language.md` | 跨语言链路与约束 |

### 语言文档（7 份）

| 文件 | 语言 | 直接生成 | meta 生成 |
|---|---|---|---|
| `typescript.md` | TypeScript | `-t ts` | `-t ts-meta` |
| `javascript.md` | JavaScript | **无** | **无** |
| `python.md` | Python | `-t py` | `-t py-meta` |
| `go.md` | Go | **无** | `-t go-meta` |
| `java.md` | Java | `-t java` | `-t java-meta` |
| `kotlin.md` | Kotlin | **无** | `-t kotlin-meta` |
| `rust.md` | Rust | **无** | `-t rust-meta` |

**各语言的前提条件与失效点各不相同，不要互相推断。**
有的要 CWD runtime（Python/Kotlin），有的 `-p` 传目录（Kotlin），
有的取字节叫 `to_array_buffer()`（JS）。完整状态见 `generation-matrix.md`。

---

## 能力状态用四态标注

任何能力陈述都必须带状态，没标就按 `UNVERIFIED` 处理：

| 状态 | 含义 |
|---|---|
| `VERIFIED` | 有可复现命令 + 实际输出，实测可用 |
| `UNVERIFIED` | 代码存在但未验证 |
| `NOT SUPPORTED` | 不提供。**这是设计决定，不是缺陷** |
| `BLOCKED` | 存在但因缺陷/环境无法验证。**不是功能失败** |

---

## 导入前的期望管理

这个 Skill 覆盖的框架**当前不是全部可用**。如实告知：

| 能力 | 状态 |
|---|---|
| 纯 C++ 序列化 | 可用 |
| TypeScript 标量类型生成 | 可用（`-t ts-meta`，需删重复 `Base`） |
| TypeScript 容器类型 | **有缺陷**（静默数据错位，RISK-013） |
| Java 代码生成 | 可用（编译需 `-encoding UTF-8`） |
| Kotlin 代码生成 | 可用（三步前置，运行期未验证） |
| Python 容器写入 | **有缺陷**（抛 AttributeError，RISK-014） |
| Go / Rust 代码生成 | **不可用**（产 0 字节，RISK-005） |
| JavaScript 代码生成 | **不可用**（无 `-t js`；`-t ts` 路径 100 个语法错误） |
| SPOI 端到端执行 | **不可用**（线格式不对称，RISK-009） |
| SPOI 同进程 Shadow→Executor | 可用（54 个测试用例） |

**Skill 的价值在于如实标注这些边界，让 Agent 不浪费时间走死路。**
而不是假装一切可用。

---

## 版本

当前版本与变更历史见 `CHANGELOG.md`。

---

## 目录约定的两个文件

- `SKILL.md` —— 平台识别 Skill 的入口，含 YAML front matter（`name` / `description`）
- `references/` —— 按需加载的知识库，**不含可执行代码**，只有文档与一份 JSON 矩阵

`references/` 里没有脚本。校验工具属于计划的执行工作区（ARTIFACT_ROOT），
不随 Skill 分发。
