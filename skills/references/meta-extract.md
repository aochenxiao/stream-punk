# Metadata 提取与消费

`sp-gen` 生成"你自己的类型"时需要的 `.bin` 元数据文件。

> **一句话**：StreamPunk **没有**通用 meta 提取工具。
> 你要在自己的工程里写一个 extractor，它的产物就是生成器的输入。

---

## 1. 先分清两条路径（这是最容易踩错的地方）

| 路径 | target | 需要 `-m`？ | 类型来源 | 反映你的类型 |
|---|---|---|---|---|
| **直接生成** | `-t ts` / `-t py` / `-t java` | **否** | 生成器编译期内置的 demo 类型 | **否** |
| **meta 生成** | `-t *-meta` | **是** | 运行期读 `-m` 指定的 `.bin` | **是** |
| **SPOI** | `spoi-*` | **是** | 运行期读 metadata | **是** |

**纯 C++ 项目不需要这条链路。** 只做 C++ 内部序列化时，类型定义 + `UseData` 就够了
（见 `cpp-types.md`），完全不碰 metadata。

只有当你需要**生成其它语言的代码**、且要让那些代码认识**你自己的类型**时，
才需要 metadata。想用 `-t ts` 免 metadata 生成自己的类型是行不通的——
它只输出 `AllBasicTypes`、`MousePosition` 这类内置 demo 类型，且 `-I` 参数是死参数改不了。

---

## 2. 前置依赖（按路径区分）

### 直接生成（`-t ts` / `-t py` / `-t java`）

**无前置。** 不需要 metadata，不需要 runtime。

### meta 生成（`-t ts-meta` / `-t java-meta`）

需要：一个 `.bin` 元数据文件（第 3 节生成的）。

### meta 生成中的"需要 CWD runtime"子集（重要）

以下 4 个 target **额外**要求先把对应 runtime 文件复制到**执行 `sp-gen` 时的 CWD**：

| target | 需要的 runtime 文件 | 源码位置 |
|---|---|---|
| `py-meta` | `runtimes/py/stream-punk.py` | `python_generator.cpp:115` 硬编码 `std::ifstream input("stream-punk.py")` |
| `kotlin-meta` | `runtimes/kotlin/stream-punk.kt` | `kotlin_generator.cpp:36` `std::ifstream runtime("stream-punk.kt")` |
| `go-meta` | （永远失败） | `go_generator.cpp:104-105` 找 `tools/sp-gen/stream-punk.go`，该文件从未存在 |
| `rust-meta` | （永远失败） | `rust_generator.cpp:22-23` 用 `__FILE__` 少跳两层，找不存在的文件 |

**实测状态**（详见 `generation-matrix.md`）：

| target | 状态 | 实测结果 |
|---|---|---|
| `ts-meta` | `VERIFIED` | 15425 B（gomoku meta），去重 `Base` 后 tsc 通过 |
| `java-meta` | `VERIFIED` | 15180 B，javac 通过 |
| `kotlin-meta` | `VERIFIED` | CWD 有 runtime 时 11087 B（内嵌），单文件编译成功产出 20905 B jar |
| `py-meta` | `BLOCKED` | CWD 有 runtime 可生成，但产物含 RISK-014 缺陷 |
| `go-meta` | `BLOCKED` | 0 字节 |
| `rust-meta` | `BLOCKED` | 0 字节 |

所以：**6 个 meta target 里只有 ts / java / kotlin 三个实际可用。**

---

## 3. 二进制格式（与代码一致）

依据 `include/stream-punk/MetaData.hpp`。所有整数**小端**。

### 3.1 头部

| 偏移 | 类型 | 字段 | 值 |
|---|---|---|---|
| 0 | u32 | magic | `0x53504D44` |
| 4 | u32 | version | `1` |
| 8 | u32 | type_count | 类型条目数 |

**关于 magic 的 ASCII 呈现**：数值是 `0x53504D44`，源码注释写 `"SPMD"`
（`MetaData.hpp:40`）。但按小端落盘后，字节序列是 `44 4D 50 53`，
用文本查看器看到的是 **`DMPS`**，不是 `SPMD`。

实测两个真实文件都是：

```
444d5053  →  ASCII "DMPS"  →  u32 0x53504D44
```

如果你在 hex 里找 `SPMD` 会找不到。以数值 `0x53504D44` 或字节 `44 4D 50 53` 为准。

### 3.2 每个类型条目

| 类型 | 字段 |
|---|---|
| u32 | typeID |
| u16 + bytes | className（u16 长度前缀 + UTF-8） |
| u16 + bytes | baseName |
| u16 | member_count |

### 3.3 每个成员条目

| 类型 | 字段 |
|---|---|
| u16 + bytes | name（u16 长度前缀 + UTF-8） |
| u16 | typeDesc 元素个数 N |
| N × u32 | typeDesc（每个元素是一个 `SpToken`） |

**字符串一律是 u16 长度前缀**（`MetaData.hpp:71` 的 `writeStr`）。
不是 u32、不是 varint。

### 3.4 typeDesc 编码

`typeDesc` 是一串 `SpToken` 值，描述成员的嵌套结构。实测例子（gomoku）：

| 成员声明 | typeDesc | 解读 |
|---|---|---|
| `int32 row` | `[32]` | 单个 i32 |
| `Stone[] stones` | `[7, 47]` | vector(7) of typeID=47(Stone) |
| `string name` | `[9]` | string |

常用 `SpToken` 值见 `generation-matrix.md` 相邻的格式常量说明；
完整枚举在 `include/stream-punk/StreamPunk.hpp:240-258`（`Xt_Type` 枚举）。

---

## 4. 真实文件长什么样

用仓库里的两个真实文件作参照：

### `examples/12-gomoku/temp/stream-punk-meta.bin`（217 B）

```
magic: 444d5053 (DMPS / 0x53504D44)
version: 1
type_count: 3

typeID=47  Stone      base=Base  members=3
    row    [32]        col    [32]        player [32]
typeID=48  Move       base=Base  members=2
    row    [32]        col    [32]
typeID=49  GameState  base=Base  members=5
    stones [7,47]  currentPlayer [32]  winner [32]  player1Id [32]  player2Id [32]
```

### `test/golden/spoi/meta.bin`（1019 B，9 类型）

含 `OrderItem` / `Order` / `TableInfo` / `MenuItem` / `InventoryItem` /
`KitchenTask` / `ServiceTask` / `RestaurantState` / `ActionRequest`，
typeID 从 47 起连续分配。

这两个文件可以直接拿来试生成器：

```powershell
# 占位符：<sp-gen> 换成 sp-gen 可执行文件路径
& <sp-gen> -t ts-meta -p out.ts -m test/golden/spoi/meta.bin
```

---

## 5. 怎么生成自己的 metadata

**没有通用工具**。真实模式是：每个工程自带一个 extractor。
仓库里的实例：

| 工程 | extractor 位置 |
|---|---|
| `examples/12-gomoku` | `meta_extractor.cpp` |
| `examples/14-tank-battle` | `meta_extractor.cpp` |
| `examples/15-restaurant` | `meta_extractor.cpp` |
| `examples/16-collab-editor` | `meta_extractor.cpp` |
| `test/cross_test` | `gen_meta.cpp`（硬编码 demo 类型） |

自己写一个的最小结构：

```
【伪代码，不可直接执行】
  构建 MetaFile:
    for 每个要导出的类型:
      typeID    = TypeID_t<T>::id
      className = T::_className
      baseName  = "Base"
      members   = 逐成员 { name, typeDesc }
  调 sp_meta::writeMetaFile(ofs, metaFile)
```

`MetaFile` 与 `writeMetaFile` 在 `include/stream-punk/MetaData.hpp:32-230`（`namespace sp_meta`）。

**注意**：仓库里 `examples/14-tank-battle/meta_minimal.cpp` 与 `meta_test.cpp` 是**孤立残留**——
它们调用 `sp_meta::extractTypeMeta<T>()`，而该函数在 `include/` 中**没有定义**，
且没有任何 `CMakeLists.txt` 引用它们。不要照抄这两个文件。

---

## 6. 消费 metadata：完整命令

```powershell
# 占位符：<meta> 换成你的 .bin，<out> 换成输出路径
# 1) TypeScript（已验证可用）
& <sp-gen> -t ts-meta -p <out>.ts -m <meta>

# 2) Java（已验证可用，编译时必须 -encoding UTF-8）
& <sp-gen> -t java-meta -p <out>.java -m <meta>
& javac -encoding UTF-8 -d classes <out>.java
```

Kotlin 的三步（缺一不可）：

```powershell
# 1) 把 runtime 复制到 CWD（否则产物只有 2214 B 且编译失败）
Copy-Item runtimes/kotlin/stream-punk.kt -Destination .
# 2) -p 传**目录**（唯一如此的目标）
& <sp-gen> -t kotlin-meta -p .\gen\ -m <meta>
# 3) 只编译生成的那一个文件（它已内嵌 runtime）
& kotlinc .\gen\stream-punk-data.kt -d out.jar
```

**第 3 步的坑**：不要再把 `stream-punk.kt` 当源文件一起编译，
两者都定义了 `SpRef`，会报 `redeclaration: class SpRef`（实测 exit=1）。

---

## 7. 已知问题

| 问题 | 影响 | 状态 |
|---|---|---|
| `ts-meta` 产物重复输出 `export class Base` | tsc 报 TS2300，需删第二处 | RISK-012，可见可绕过 |
| `ts-meta` 容器类型往返错位 | 含 vector 的聚合根类型数据错误 | RISK-013，**静默数据损坏** |
| `py-meta` 容器写出抛 AttributeError | 含自定义类型容器无法写出 | RISK-014 |
| `go-meta` / `rust-meta` 0 字节 | 完全不可用 | RISK-005 |
| uint16 截断风险 | 成员数或 typeDesc 长度 > 65535 时会静默截断 | `MetaData.hpp:87`/`:144` |

`uint16 截断` 值得单独提醒：`writeU16(os, static_cast<uint16_t>(t.members.size()))`
在成员数超过 65535 时静默截断，不报错。实际项目很少到这个量级，但生成器读到的是错误值。

---

## 8. 相关文档

| 需求 | 文档 |
|---|---|
| 定义自己的 C++ 类型 | `cpp-types.md` |
| 全部 target 的状态与前提 | `generation-matrix.md` |
| SPOI 使用 metadata 的方式 | `spoi.md` |
| 命令行完整参数 | `sp-gen.md` |
