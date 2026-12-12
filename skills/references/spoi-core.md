# SPOI 核心：协议、Builder、Executor、Accessor

SPOI 的指令格式与三种执行角色。总览见 `spoi.md`。

---

## 1. 指令结构

一条 SPOI 指令 = **操作码** + **路径** + **载荷**。

```
【伪代码，不可直接执行】

指令 = {
  op:   SpoiOp        // 36 个之一，见第 4 节
  path: []Segment     // 从根对象走到目标字段的路径
  args: []Value       // 该操作需要的参数
}
```

`path` 的每个 `Segment` 是一个层级跳转：

| Segment 类型 | 含义 | 对应操作码 |
|---|---|---|
| 成员索引 | 按第 N 个成员进入子对象 | `e_nav` (0x00) |
| 容器索引 | 取第 i 个元素 | `e_idx` (0x01) |
| 解引用 | 跟随指针 | `e_deref` (0x02) |
| 解包 | 取 optional 内值 | `e_unwrap` (0x03) |

---

## 2. Builder：构造指令

Builder 是**发起方**。任何语言都能当 Builder。

### C++ 侧

Builder 风格（连带引入 `StreamPunkSPOIRange.hpp`）：

```cpp
#include <stream-punk/StreamPunkSPOIBuilder.hpp>
```

只想用 Pipe 风格则包含 `<stream-punk/StreamPunkSPOIRange.hpp>`。
单独包含 `StreamPunkSPOI.hpp` **没有查询 API**，只有枚举与数据结构。

### 脚本侧（生成代码）

```powershell
# 占位符：<meta> 换成 metadata 文件，<out> 换成输出路径
& <sp-gen> -t spoi-js -p <out>.js -m <meta>
```

7 个 Builder target：`spoi-py` / `spoi-ts` / `spoi-js` / `spoi-go` /
`spoi-java` / `spoi-kotlin` / `spoi-rust`。全部 `VERIFIED`。

---

## 3. Executor 与 Accessor：执行指令

接收方分两类，取决于语言有无运行时反射。

### 3.1 Executor（动态语言：py / ts / js）

按**类型名 + 字段名**查表执行。

```powershell
# 占位符：<meta>、<out>
& <sp-gen> -t spoi-js-exec -p <out>.js -m <meta>
```

3 个 Executor target：`spoi-py-exec` / `spoi-ts-exec` / `spoi-js-exec`。

### 3.2 Accessor（全部 7 种语言）

由生成器预先烧好**字段索引**，运行期零反射直达。

```powershell
# 占位符：<meta>、<out>
& <sp-gen> -t spoi-js-accessor -p <out>.js -m <meta>
```

7 个 Accessor target：`spoi-{py,ts,js,go,java,kotlin,rust}-accessor`。

### 3.3 为什么静态语言只能用 Accessor

Go / Java / Kotlin / Rust 没有"按字符串找字段"的运行时能力
（Rust 无反射；Go 的 reflect 在生成代码里不适用；JVM 的反射性能与可预测性都不合适）。

Accessor 把这层查表从**运行期**移到**代码生成期**：
生成器读 metadata 时就知道每个字段的索引，直接烧成常量表，
运行期用整数索引一次命中。

**这不是能力缺失，是等价实现。** 区别只在约束：
字段增删后必须重新生成 Accessor 代码，不能像 Executor 那样只改 metadata。

---

## 4. 操作码全表（36 个）

权威来源：`include/stream-punk/StreamPunkSPOI.hpp:69-79` 的 `Xt_SPOI_ops` 宏，
经脚本计数为 **36**。

| # | 名称 | 码 | 作用 |
|---|---|---|---|
| 1 | `e_nav` | 0x00 | 按成员索引导航到子字段 |
| 2 | `e_idx` | 0x01 | 按容器索引访问元素 |
| 3 | `e_deref` | 0x02 | 指针解引用 |
| 4 | `e_unwrap` | 0x03 | optional 解包 |
| 5 | `e_set` | 0x04 | 覆盖值 |
| 6 | `e_add` | 0x05 | 加法增量 |
| 7 | `e_append` | 0x06 | 容器追加 |
| 8 | `e_remove` | 0x07 | 容器删除 |
| 9 | `e_insert` | 0x08 | 容器插入 |
| 10 | `e_replace` | 0x09 | 替换元素 |
| 11 | `e_reset` | 0x0A | 清空 optional |
| 12 | `e_setnull` | 0x0B | 指针置空 |
| 13 | `e_filter` | 0x0C | 条件筛选 |
| 14 | `e_select` | 0x0D | 字段投影 |
| 15 | `e_sort` | 0x0E | 排序 |
| 16 | `e_reverse` | 0x0F | 反转 |
| 17 | `e_take` | 0x10 | 取前 N 个 |
| 18 | `e_drop` | 0x11 | 跳过前 N 个 |
| 19 | `e_takewhile` | 0x12 | 条件截取 |
| 20 | `e_dropwhile` | 0x13 | 条件跳过 |
| 21 | `e_distinct` | 0x14 | 去重 |
| 22 | `e_count` | 0x15 | 计数 |
| 23 | `e_any` | 0x16 | 存在性检查 |
| 24 | `e_all` | 0x17 | 全量检查 |
| 25 | `e_find` | 0x18 | 查找第一个匹配 |
| 26 | `e_keys` | 0x19 | map keys |
| 27 | `e_values` | 0x1A | map values |
| 28 | `e_join` | 0x1B | 展平嵌套容器 |
| 29 | `e_enumerate` | 0x1C | 枚举 `std::views::enumerate` |
| 30 | `e_chunk` | 0x1D | 分块 `std::views::chunk` |
| 31 | `e_slide` | 0x1E | 滑动窗口 `std::views::slide` |
| 32 | `e_stride` | 0x1F | 步长 `std::views::stride` |
| 33 | `e_adjacent` | 0x20 | 相邻元素 `std::views::adjacent` |
| 34 | `e_exec` | 0x21 | 执行并返回结果 |
| 35 | `e_pipe` | 0x22 | 管道连接（链式） |
| 36 | `e_move` | 0x23 | 移动片段（当前支持 `std::string` 子串搬移） |

### 关于「35 个」的更正

| 位置 | 写的是 | 实际 |
|---|---|---|
| 旧 `spoi.md` 标题 | 35 个 | 36 |
| `test/test_spoi.cpp:26-27` | `CHECK(kSpoiOpCount == 35)` | **断言失败** |
| `test/test_spoi_gen.cpp:3204` | 同上 | **断言失败** |
| 3 处旧文档 | 35 | 36 |

`e_move`（`0x23`）是最后加入的，加入后未同步更新计数。

**改这处断言时注意**：不是"把 35 改成 36"就完事，应先确认新增 `e_move`
的语义是否需要在各语言的 executor 里实现——当前 36 个码是枚举层面的，
运行期支持度可能不足。

---

## 5. 头文件架构

| 头文件 | 依赖 | 用途 |
|---|---|---|
| `StreamPunkSPOI.hpp` | 无（基础） | `SpoiOp` 枚举、`SpoiInstruction`/`SpoiStream`/`SpoiResult` 数据结构 |
| `StreamPunkSPOIRange.hpp` | SPOI.hpp | **Pipe 风格适配器**（`sp::filter` / `sp::take` 等） |
| `StreamPunkSPOIBuilder.hpp` | SPOIRange.hpp | **Builder 风格**（`sp::builder(...).where().select()`），是对适配器的薄封装 |
| `StreamPunkSPOIExecutor.hpp` | SPOI.hpp | 执行器接口与实现 |
| `StreamPunkSPOIShadow.hpp` | SPOI.hpp | 变更跟踪 |

**注意**：`StreamPunkSPOI.hpp` 单独只有枚举与数据结构，
**不含任何查询 API**。要用查询必须额外包含 `StreamPunkSPOIRange.hpp`（Pipe）
或 `StreamPunkSPOIBuilder.hpp`（Builder，它会连带引入 SPOIRange）。

```cpp
// Builder 风格（连带引入 SPOIRange）
#include <stream-punk/StreamPunkSPOIBuilder.hpp>

// 或只用 Pipe 风格
#include <stream-punk/StreamPunkSPOIRange.hpp>
```

### `StreamPunkSPOIRange.hpp` 的编译问题

该文件使用 `std::memcpy` 但**没有** `#include <cstring>`，直接包含会报错
（实测 11 个编译错误）。变通：

```cpp
#include <cstring>   // 必须先包含
#include <stream-punk/StreamPunkSPOIRange.hpp>
```

这是头文件缺陷，不是用法错。已记录在 `project-check.md`。

---

## 6. 端到端执行的当前状态

**`BLOCKED`**，原因：线格式不对称。

| 侧 | 路径段长度编码 |
|---|---|
| C++ Builder | `u32` 小端 |
| JS Builder | `writeU32`（`spoi_builder.js:127-128`） |
| JS Executor | `readVarint`（`spoi_executor.js:118-124`） |

同一套 JS 运行时里 builder 写 u32、executor 读 varint，**同语言内也不兼容**。
TS 与 Python 运行时存在相同缺陷。

所以：

- ✅ 可以生成 Builder / Executor / Accessor 代码（17 个 target 全 `VERIFIED`）
- ✅ 可以用 Shadow 记录变更（见 `spoi-shadow.md`）
- ❌ **不能**把 Builder 产出的字节流交给 Executor 执行

若你要做端到端验证，需要先等该缺陷修复，或在两侧使用**同一种编码**
（都用 C++ 侧，或都改写为 varint）。

---

## 7. 最小可用路径

如果你只是想在 C++ 内部用查询能力，不需要跨语言：

```cpp
// 查询 API 在 SPOIRange / SPOIBuilder 里，不在 StreamPunkSPOI.hpp
#include <stream-punk/StreamPunkSPOIBuilder.hpp>
// Builder 与 Pipe 两种写法见 spoi-query.md
```

这条路不涉及字节流序列化，因此**不受线格式缺陷影响**。

---

## 8. 相关文档

| 需求 | 文档 |
|---|---|
| 总览与角色判断 | `spoi.md` |
| Pipe / Builder 查询写法 | `spoi-query.md` |
| Shadow 增量 | `spoi-shadow.md` |
| 跨语言对接 | `spoi-cross-language.md` |
| 全部 target 状态 | `generation-matrix.md` |
