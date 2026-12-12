# SPOI 总览

SPOI（StreamPunk Operation Instruction）是字段级的增量操作协议：
你不用把整个对象传过去，只需描述"把第 3 个元素的 `name` 改成 X"。

> **先读这页判断你需不需要 SPOI。** 大多数项目不需要。
> 需要时再进 `spoi-core.md`（协议与实现）、`spoi-query.md`（查询）、
> `spoi-shadow.md`（增量同步）、`spoi-cross-language.md`（跨语言）。

---

## 1. 要不要用 SPOI

| 你的场景 | 建议 |
|---|---|
| 每次同步完整对象就够了 | **不需要**。用普通序列化，简单可靠 |
| 对象很大、每次只改几个字段、带宽敏感 | 适合用 SPOI |
| 要按条件筛选/投影/排序后再取结果（类似 SQL 的 `select ... where`） | 适合用 Pipe/Builder 查询 |
| 服务端要执行客户端发来的修改指令 | 需要 SPOI executor |

### 对象级增量 vs SPOI 字段级增量的差别

```
【伪代码，不可直接执行】

对象级：每次都发整个对象
  发 → {id:1, name:"A", pos:{x:0,y:0}, tags:[...100项...]}
  改一个 name 也要重发全部

字段级：只发操作
  发 → SET path=[0].name value="B"
  接收方在原对象上就地应用
```

差别在**带宽**与**接收方是否需要持有原对象**。若接收方每次都是新建对象、
没有可增量应用的基础状态，SPOI 就没有意义。

---

## 2. 四个角色

SPOI 链路上有四种角色，分清你的代码处于哪一端：

| 角色 | 做什么 | target 后缀 | 语言覆盖 |
|---|---|---|---|
| **Builder** | 发起方，把操作编码成指令字节流 | 无（`spoi-<lang>`） | 7 种语言全部 |
| **Executor** | 接收方，按**类型名/字段名**反射执行 | `-exec` | 仅动态语言：py / ts / js |
| **Accessor** | 接收方，按**字段索引**零反射执行 | `-accessor` | 7 种语言全部 |
| **Shadow** | 服务端侧记录字段变更，生成增量 | 无（C++ 头文件能力） | C++ |

### Executor 只有 3 个不是缺失

静态语言（Go/Java/Kotlin/Rust）没有运行时反射，无法按字符串字段名查表，
所以它们用 **Accessor**——由生成器预先烧好字段索引，运行期零反射。

两者处于链路**两端**，不可互替：

```
Builder（任何语言）
     ↓  指令字节流
     ├─→ Executor（动态语言，按名字找字段）
     └─→ Accessor（静态语言，按索引直达）
```

实测 target 数量：Builder 7 / Executor 3 / Accessor 7。
完整清单与状态见 `generation-matrix.md`。

---

## 3. 当前可用性（先看这个再动手）

**SPOI 的代码生成全部可用，但端到端链路当前不通。**

| 环节 | 状态 | 说明 |
|---|---|---|
| 17 个 `spoi-*` target 生成 | `VERIFIED` | 全部产出非空文件（1196 B ~ 22313 B） |
| Builder → Executor 端到端执行 | **`BLOCKED`** | 线格式不对称，见下 |

### 线格式不对称（关键阻断）

Builder 与 Executor 对**路径段长度**的编码方式不一致：

| 侧 | 编码方式 | 源码 |
|---|---|---|
| C++ Builder | `u32` 小端长度前缀 | `StreamPunkSPOIBuilder.hpp` |
| JS Builder | `writeU32` | `runtimes/js/spoi_builder.js:127-128` |
| JS Executor | `readVarint` | `runtimes/js/spoi_executor.js:118-124` |

同一套 JS 里，builder 写 `u32`、executor 读 `varint`，**同语言内也不通**。
TS 与 Python 运行时存在完全相同的缺陷。

实测证据：17 个 spoi target 全部能生成代码（`VERIFIED`），
但构造 builder→executor 的端到端执行会因该不对称直接失败。

**所以：现在可以用 SPOI 生成代码、可以使用 Shadow 记录变更，
但不要把 builder 产出的字节流交给 executor 执行。**

---

## 4. 头文件划分

| 头文件 | 提供什么 |
|---|---|
| `<stream-punk/StreamPunkSPOI.hpp>` | 操作码枚举 `SpoiOp`、Pipe/Builder 查询 API |
| `<stream-punk/StreamPunkSPOIBuilder.hpp>` | 指令构造 |
| `<stream-punk/StreamPunkSPOIRange.hpp>` | Range 适配（注意：缺 `#include <cstring>`，需自行先包含，见 `project-check.md`） |
| `<stream-punk/StreamPunkSPOIShadow.hpp>` | Shadow 增量跟踪 |

用哪个就包含哪个，不要全量包含。最小用法只需 `StreamPunkSPOI.hpp`。

---

## 5. 分册导航

| 你要做的事 | 读哪个 |
|---|---|
| 用 Pipe 风格查询（`.filter().sort().take()`） | `spoi-query.md` |
| 用 Builder 风格构造查询 | `spoi-query.md` |
| 服务端执行客户端发来的指令 | `spoi-core.md` 的 Executor 一节 |
| 静态语言侧接收指令 | `spoi-core.md` 的 Accessor 一节 |
| 记录字段变更、生成增量广播 | `spoi-shadow.md` |
| 跨语言对接（C++ ↔ JS/TS/Python…） | `spoi-cross-language.md` |
| 查操作码全表 | `spoi-core.md` 第 4 节 |

---

## 6. 操作码总数

**36 个**（`0x00`–`0x23`）。

> 旧文档写 35 个，是错的——`e_move`（`0x23`）加入后未更新。
> 测试文件 `test/test_spoi.cpp:26-27` 与 `test_spoi_gen.cpp:3204`
> 也断言 `kSpoiOpCount == 35`，会失败。
> 权威来源：`include/stream-punk/StreamPunkSPOI.hpp:69-79` 的 `Xt_SPOI_ops` 宏，
> 实际计数 36。

完整清单见 `spoi-core.md` 第 4 节。

---

## 7. 常见误区

| 误区 | 实际 |
|---|---|
| 「SPOI 能让传输变小，所以我该用」 | 前提是接收方持有可增量应用的原对象。每次新建对象的场景没有收益 |
| 「静态语言没有 executor，是功能缺失」 | 是设计。静态语言用 accessor，能力等价 |
| 「Shadow 是"把整个对象存两份"」 | 不是。Shadow 记录的是**变更集**，用于生成增量 |
| 「Pipe 和 Builder 是两套不兼容的 API」 | 两者最终都产出操作序列，只是书写风格不同 |
| 「操作码是 35 个」 | 是 36 个。见上节 |
