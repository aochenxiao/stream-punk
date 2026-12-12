# TypeScript

StreamPunk 的 TypeScript 前端：读 C++ 写入的字节、写 C++ 能读的字节、作为 SPOI 查询/被查询方。

> 命令与状态以 `generation-matrix.md` 为准。本文只补充 TS 专属细节。
> **TS 的 API 形态与 Python/Java/Go 都不同，不要跨语言类推。**

---

## 1. 两条路径，先看状态

| 路径 | 命令 | 状态 | 说明 |
|---|---|---|---|
| 直接生成 | `-t ts` | **`UNVERIFIED`** | 生成成功但产物 **100 个 TS 语法错误**（RISK-008） |
| meta 生成 | `-t ts-meta` | **`VERIFIED`** | 需 metadata；产物有重复 `Base` 需删一处（RISK-012） |

```powershell
# 占位符：<meta> 换成 metadata 文件，<out> 换成输出路径
& sp-gen -t ts-meta -p <out>.ts -m <meta>
```

**要生成自己的类型必须用 `-t ts-meta`。** `-t ts` 只输出内置 demo 类型
（`AllBasicTypes`、`MousePosition` 等），且 `-I` 是死参数改不了。

### 1.1 `-t ts` 为什么不可用

产物大量出现 `E_StreamPunkType.sp::X` 这种命名空间限定写法：

```
TS1005: ';' expected        （50 处）
TS1135: Argument expression expected （50 处）
```

共 100 个错误，`tsc --noEmit` exit=2。这是生成器缺陷（RISK-008），不是用法问题。

### 1.2 `-t ts-meta` 的一个已知坑

产物里 `export class Base` 出现**两次**：

1. 第一次：字面量 `0`
2. 第二次：`E_StreamPunkType.Base`

`tsc` 报 `TS2300: Duplicate identifier 'Base'`（2 处）。
删掉第二处后 `tsc` exit=0，产物可正常运行。

这是 RISK-012，**可见可绕过**，但不是正确性的问题。

---

## 2. 集成步骤（`-t ts-meta` 路径）

```powershell
# 1. 生成
& sp-gen -t ts-meta -p .\gen\data.ts -m <meta>

# 2. 手工删除重复的 export class Base（保留第一处，删第二处）
#    可用编辑器搜索 "export class Base"，删掉后出现的那个

# 3. 编译
& node <path-to>/tsc --target ES2020 --module CommonJS --skipLibCheck --outDir .\js .\gen\data.ts
```

第 3 步的 `tsc` 可以用仓库自带的 `node_modules/typescript`：

```powershell
& node D:\project\stream-punk\node_modules\typescript\bin\tsc --version
# 5.8.3
```

**不要用 `npx tsc`**——本环境 PATH 里没有全局 tsc。

---

## 3. 真实 API（源码核实，勿类推）

### 3.0 先分清两份 runtime：命名风格不同

TS 有两份 runtime，**API 命名风格不一样**，混用会编译不过：

| 来源 | 位置 | 读 u32 | 取字节 |
|---|---|---|---|
| 手写 runtime | `runtimes/ts/stream-punk.ts`（18818 B） | `read_u32()`（snake_case） | `to_array_buffer()` |
| **生成产物内嵌** | `-t ts-meta` 生成的 `.ts` 里 | **`readU32()`**（camelCase） | **`toBytes()`** |

**你实际用的是后者**——`-t ts-meta` 的产物会内嵌一份 runtime（`stream-punk-gen.ts` 形态，12076 B），
它的方法名是 camelCase。本文以下所有 API 都以**生成产物**为准。

同理，Go 用 `ReadU32()`（PascalCase），而 Java / Kotlin / Python / Rust
都用 `read_u32()`（snake_case）。**不要跨语言类推。**

### 3.1 导出清单

`-t ts-meta` 产物 `export` 的顶层名字共 7 个：

| 名字 | 作用 |
|---|---|
| `SpStdArray` | `std::array` 映射 |
| `SpRef` | `std::shared_ptr` 映射（带 `value` / `address`） |
| `SpArray` | 变长数组容器 |
| `SpVariant` | `std::variant` 映射 |
| `Base` | 所有生成类型的基类 |
| `I` | 输入流（读） |
| `O` | 输出流（写） |

加上两个自由函数 `readObj(i)` 与 `writeObj(o, obj)`（见 3.3）。

### 3.2 `I` 的方法（读）

以下清单来自 **`-t ts-meta` 实际产物**（SPK-057 实测的 `data_nodup.ts`，55 个方法），
方法名是**小驼峰**：

| 类别 | 方法 |
|---|---|
| 状态 | `hasMoreData` |
| 定位 | `at` / `set` / `skip` |
| 对象 | `from` / `to` |
| 无符号整数 | `readU8` / `readU16` / `readU32` / `readU64` |
| 有符号整数 | `readI8` / `readI16` / `readI32` / `readI64` |
| 浮点 | `readF32` / `readF64` |
| 字符 | `readCh` / `readCh8` / `readCh16` / `readCh32` |
| 布尔 | `readBl` |
| 长度 | `readSz` |
| 字符串 | `readString` / `readU8String` / `readU16String` / `readU32String` |
| 位集 | `readBitset` |
| 变体 | `readVariant` |
| 时间 | `readTime` |
| 取字节 | **`toBytes()`**（在 `O` 上） |

**注意：生成产物没有 `readBytes` / `readArray` / `readSet` / `readMap` /
`readPtr` / `readPtrWithTypeID`。** 手写 runtime（`runtimes/ts/stream-punk.ts`）
有 `read_bytes` 等 snake_case 版本，但那份不用于生成产物。

**容器读写在生成产物里由具体类型的 `from`/`to` 直接展开**，不调用通用容器方法。
这正是 `RISK-013`（容器元素错位）出现的位置——展开逻辑不对称。

**对照表（易错点）**：

| 语言 | 读 u32 的写法 | 风格 |
|---|---|---|
| TypeScript（生成产物） | `i.readU32()` | camelCase |
| Go | `i.ReadU32()` | PascalCase |
| Java | `i.read_u32()` | **snake_case** |
| Python | `i.read_u32()` | snake_case |
| Kotlin | `i.read_u32()` | snake_case |
| Rust | `i.read_u32()` | snake_case |

**不要从一门语言类推到另一门。** 甚至同一门语言的两份 runtime 也可能不同（见 3.0）。
Java 虽然用驼峰类名，但方法仍是 `read_u32`——不要因为"Java 惯例是驼峰"就猜错。

### 3.3 写：`O` 与 `writeObj`

```typescript
// 生成类型的写出
const o = new O();
writeObj(o, obj);          // 注意签名：writeObj(o, obj)，不是 writeObj(obj)
const bytes = o.toBytes(); // 取出字节
```

**签名必须记准**：`writeObj(o: O, obj: Base)`。
实测把参数顺序写反会得到 `Cannot read properties of undefined (reading 'constructor')`。

`O` 内部把数据累积到 `o._buffers`，用 `toBytes()` 取出。

### 3.4 读：`I` 与 `readObj`

```typescript
// 必须是真实 ArrayBuffer，不能是 Node 的 Buffer
const ab = nodeBuf.buffer.slice(nodeBuf.byteOffset, nodeBuf.byteOffset + nodeBuf.byteLength);
const i = new I(ab);
const obj = readObj(i);
```

**`new I(buf)` 传入 Node `Buffer` 会报错**：

```
TypeError: First argument to DataView constructor must be an ArrayBuffer
```

因为 `I` 的构造函数内部用了 `DataView`，只接受 `ArrayBuffer`。
上面那行 slice 是把 `Buffer` 的**实际数据区间**转成 `ArrayBuffer` 的标准做法。

---

## 4. 一个完整往返

```typescript
import { O, I, writeObj, readObj } from "./gen/data";

// 写
const obj = new Stone();
obj.row = 5;
obj.col = 6;
obj.player = 2;

const o = new O();
writeObj(o, obj);
const bytes = o.toBytes();
// 16 字节：47,0,0,0 | 5,0,0,0 | 6,0,0,0 | 2,0,0,0
//         typeID    row      col      player

// 读
const i = new I(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength));
const back = readObj(i);
// { row: 5, col: 6, player: 2 }
```

这是实测通过的（`SPK-057`）：**标量成员的往返完全正确**，
写出 16 字节、读回精确一致。

---

## 5. 容器类型：当前有严重缺陷（RISK-013）

**含自定义类型容器成员的聚合根类型，往返会静默错位。**

实测 Case：`GameState { stones: Stone[] }`

写出 40 字节，字节结构**完全正确**：

```
[0]  49   GameState typeID
[4]  1    stones 元素数
[8]  47   Stone typeID      ← writeObj 写的
[12] 5    row
[16] 6    col
[20] 2    player
```

读回却整体错位：

```json
{"stones":[{"row":47,"col":5,"player":6}, ...]}
```

`47`（本该是 typeID）被当成了 `row`，之后每 4 字节错一位。

### 根因

`tools/sp-gen/ts_generator_2.cpp` 的 serialize 与 deserialize 不对称：

| 侧 | 行号 | 做法 |
|---|---|---|
| 序列化 | `:69` | `o.writeArray({{_}}, (v) => writeObj(o, v))` —— **写了 4 字节 typeID** |
| 反序列化 | `:66` | `i.readArray(() => new Stone().from(i))` —— **不读 typeID** |

元素数为 N 时，读取侧少消费 **4N 字节**。

### 判定

- **标量成员类型：可用**（第 4 节实测）
- **含自定义类型容器的类型：不可用**（编译通过、运行不报错、数据错）

**「tsc 编译通过」不能作为「生成代码可用」的判据。** 这是最重要的教训。

---

## 6. SPOI（作为查询方 / 被查询方）

TS 有三个 spoi target：

| target | 角色 | 命令 |
|---|---|---|
| `spoi-ts` | Builder（构造指令） | `& sp-gen -t spoi-ts -p <out>.ts -m <meta>` |
| `spoi-ts-exec` | Executor（反射执行） | `& sp-gen -t spoi-ts-exec -p <out>.ts -m <meta>` |
| `spoi-ts-accessor` | Accessor（按索引执行） | `& sp-gen -t spoi-ts-accessor -p <out>.ts -m <meta>` |

三个都 `VERIFIED`（能生成非空文件）。

### 但端到端目前不通

`RISK-009`：TS 运行时里 `spoi_builder.ts:127-128` 用 `writeU32` 写路径段长度，
而 `spoi_executor.ts:118-122` 用 `readVarint` 读。**同语言内也不兼容。**

所以：

- ✅ 可以生成三件套代码
- ❌ 不要把 builder 产出的字节流交给 executor

---

## 7. 类型映射

C++ → TS 的常见映射（以生成产物为准）：

| C++ | TypeScript |
|---|---|
| `std::int32_t` / `i32` | `number` |
| `std::string` | `string` |
| `bool` | `boolean` |
| `std::vector<T>` | `T[]` 或 `SpArray` |
| `std::array<T,N>` | `SpStdArray` |
| `std::shared_ptr<T>` | `SpRef<T>` |
| `std::optional<T>` | `T \| undefined` |
| `std::variant<...>` | `SpVariant` |

具体以 `-t ts-meta` 对把你的 metadata 生成的产物为准，上表只是常见形态。

---

## 8. 注意事项（TS 专属）

| 项 | 说明 |
|---|---|
| **没有 `-t js`** | 想要 `.js` 只能 `-t ts` → `tsc`。而 `-t ts` 当前有 100 个语法错误 |
| **不要用 `npx tsc`** | PATH 无全局 tsc，用 `node <repo>/node_modules/typescript/bin/tsc` |
| **`new I(buf)` 要 ArrayBuffer** | Node `Buffer` 需 `.buffer.slice(byteOffset, byteOffset+byteLength)` |
| **`writeObj(o, obj)` 参数顺序** | 写反会报 undefined 的 constructor |
| **重复 `Base`** | `-t ts-meta` 产物必现，编译前手工删一次 |
| **容器往返错位** | 标量可用、容器不可用，见第 5 节 |

---

## 9. 验证自己的集成

```powershell
# 1. tsc 类型检查（必须 exit=0）
& node D:\project\stream-punk\node_modules\typescript\bin\tsc --noEmit --skipLibCheck .\gen\data.ts

# 2. 实际编译并运行（更强）
& node D:\project\stream-punk\node_modules\typescript\bin\tsc --outDir .\js .\gen\data.ts
& node .\js\your-test.js
```

**第 2 步不可省。** 第 1 步通过不代表运行正确（RISK-013 就是这种）。

---

## 10. 相关文档

| 需求 | 文档 |
|---|---|
| 全部 target 状态 | `generation-matrix.md` |
| metadata 从哪来 | `meta-extract.md` |
| 定义 C++ 类型 | `cpp-types.md` |
| SPOI 协议与角色 | `spoi-core.md` |
| 跨语言链路限制 | `spoi-cross-language.md` |
| JavaScript（无直接生成器） | `javascript.md` |
