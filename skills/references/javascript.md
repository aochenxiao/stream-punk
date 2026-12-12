# JavaScript

StreamPunk 的 JavaScript 前端。

> 命令与状态以 `generation-matrix.md` 为准。
> **JS 的 I/O 方法绝大多数是 snake_case（`read_u32`），取字节是 `to_array_buffer()`。**

---

## 1. 没有 `-t js`

**CLI 里不存在 `-t js`。**

```powershell
$ sp-gen -t js -p out.js
Error: Unsupported target language: js
exit=1
```

这是**设计决定**，不是缺陷：TypeScript 是 JS 的超集，维护两套生成器没有意义。

### 1.1 设计路径：`-t ts` → `tsc` → `.js`

```powershell
# 1) 生成 TS
& sp-gen -t ts -p <out>.ts
# 2) 编译成 JS
& node <repo>/node_modules/typescript/bin/tsc --target ES2020 --module CommonJS <out>.ts
```

### 1.2 但这条路径当前不通

`-t ts` 的产物有 **100 个 TS 语法错误**（RISK-008）：

```
TS1005: ';' expected                    （50 处）
TS1135: Argument expression expected    （50 处）
```

`tsc` exit=2，产不出 `.js`。

**所以：JavaScript 当前没有可用的代码生成路径。** 这是 `RISK-008` 直接影响到的能力。

---

## 2. 那 JavaScript 还能做什么

| 场景 | 状态 |
|---|---|
| 生成 JS 类型代码 | **不可用**（RISK-008） |
| 直接使用 `runtimes/js/stream-punk.js` 手写类型 | **可用** |
| SPOI Builder（`-t spoi-js`） | **`VERIFIED`**（1196 B） |
| SPOI Executor（`-t spoi-js-exec`） | **`VERIFIED`** |
| SPOI Accessor（`-t spoi-js-accessor`） | **`VERIFIED`**（14619 B） |

**关键区分**：SPOI 的三个 target 是独立的，不依赖 `-t ts`。
它们能正常生成 JS 文件。

---

## 3. 真实 API（源码核实）

`runtimes/js/stream-punk.js`（16200 B，637 行）。

### 3.1 先说命名：77 个 snake_case + 4 个 camelCase

**JS runtime 的方法命名是混杂的**，这是最容易写错的地方：

| 风格 | 数量 | 例子 |
|---|---|---|
| **snake_case** | **77** | `read_u32` / `write_u32` / `read_string` / `to_array_buffer` |
| camelCase | 4 | `hasMoreData` / `writeElement` / `writeKey` / `writeValue` |

**只有这 4 个是驼峰**，其余全部下划线。

所以：

```javascript
i.read_u32()      // ✅ 存在
i.readU32()       // ❌ 不存在（这是 TS 生成产物的写法）
i.hasMoreData()   // ✅ 存在（少数驼峰之一）
o.to_array_buffer()  // ✅ 存在
o.toBytes()          // ❌ 不存在
```

**不要按"JS 惯例就是驼峰"去猜——这里反过来了。**

### 3.2 `I`（读）——41 个方法，snake_case

| 类别 | 方法 |
|---|---|
| 状态 | `hasMoreData`（罕见的驼峰） |
| 定位 | `align` |
| 无符号整数 | `read_u8` / `read_u16` / `read_u32` / `read_u64` |
| 有符号整数 | `read_i8` / `read_i16` / `read_i32` / `read_i64` |
| 浮点 | `read_f32` / `read_f64` |
| 字符 | `read_ch` / `read_ch8` / `read_ch16` / `read_ch32` |
| 布尔 | `read_bl` |
| 长度 | `read_sz` |
| 字节 | `read_bytes` |
| 字符串 | `read_string` / `read_u8string` / `read_u16string` / `read_u32string` |
| 指针 | `read_ptr` / `read_ptr_with_typeID` |
| 容器 | `read_array` / `read_Array` / `read_set` / `read_unordered_set` / `read_map` / `read_unordered_map` / `read_vector` / `read_deque` / `read_list` / `read_forward_list` / `read_SpArray` |
| 其他 | `read_optional` / `read_bitset` / `read_variant` / `read_std_string` / `read_stream_punk_time` |

### 3.3 `O`（写）——41 个方法

| 类别 | 方法 |
|---|---|
| 无符号整数 | `write_u8` / `write_u16` / `write_u32` / `write_u64` |
| 有符号整数 | `write_i8` / `write_i16` / `write_i32` / `write_i64` |
| 浮点 | `write_f32` / `write_f64` |
| 字符 | `write_ch` / `write_ch8` / `write_ch16` / `write_ch32` |
| 布尔 | `write_bl` |
| 长度 | `write_sz` |
| 字符串 | `write_string` / `write_u8string` / `write_u16string` / `write_u32string` |
| 指针 | `write_ptr` |
| 容器 | `write_array` / `write_Array` / `write_set` / `write_unordered_set` / `write_map` / `write_unordered_map` / `write_vector` / `write_deque` / `write_list` / `write_forward_list` / `write_SpArray` |
| 其他 | `write_optional` / `write_bitset` / `write_variant` / `write_uint8_array` / `write_stream_punk_time` |
| **取字节** | **`to_array_buffer()`** |

**注意一处读写不对称**：`I` 有 `read_ptr` 与 `read_ptr_with_typeID` 两个，
但 `O` **只有 `write_ptr`**，没有 `write_ptr_with_typeID`。
需要写带 typeID 的指针时无处可调——这属于能力边界。

### 3.4 取字节 API 全语言对照（最易错）

| 语言 | 取字节 | 风格 |
|---|---|---|
| **JavaScript** | **`to_array_buffer()`** | snake_case |
| TypeScript（生成产物） | `toBytes()` | camelCase |
| Kotlin | `toBytes()` | camelCase |
| Python / Java / Rust | `to_bytes()` | snake_case |

**同一个概念，三种写法。** JS 和 TS 尤其容易混——都是 `to` 开头，
一个下划线一个驼峰。

---

## 4. 读 u32 的全语言对照（终版）

| 语言 | 写法 | 风格 |
|---|---|---|
| **JavaScript** | **`i.read_u32()`** | snake_case |
| TypeScript（生成产物） | `i.readU32()` | camelCase |
| Go | `i.ReadU32()` | PascalCase |
| Java / Kotlin / Python / Rust | `i.read_u32()` | snake_case |

**6 门语言、3 种风格。** 唯一规律是：**只有 Go 用 PascalCase、
只有 TS 生成产物用 camelCase，其余全是 snake_case。**

---

## 5. 手写类型代码（当前唯一可走的路）

如果必须现在用 JS 读写 C++ 数据，只能照 runtime 手写。

```javascript
// 伪代码，不可直接执行（需按你的类型手写）
const { O, I } = require('./stream-punk');

// 写
const o = new O();
o.write_u32(47);      // typeID   ← snake_case
o.write_i32(5);       // row
o.write_i32(6);       // col
o.write_i32(2);       // player
const buf = o.to_array_buffer();   // ← snake_case

// 读
const i = new I(buf);
const typeID = i.read_u32();
const row = i.read_i32();
```

**这条路可行但成本高**：字段增删都要手改，且容易与 C++ 侧偏移。
只有在你不得不现在就用 JS 时才选它。

---

## 6. SPOI in JavaScript

| target | 角色 | 状态 | 尺寸 |
|---|---|---|---|
| `spoi-js` | Builder | **`VERIFIED`** | 1196 B |
| `spoi-js-exec` | Executor | **`VERIFIED`** | — |
| `spoi-js-accessor` | Accessor | **`VERIFIED`** | 14619 B |

```powershell
# 占位符：<meta>、<out>
& sp-gen -t spoi-js -p <out>.js -m <meta>
& sp-gen -t spoi-js-exec -p <out_exec>.js -m <meta>
& sp-gen -t spoi-js-accessor -p <out_acc>.js -m <meta>
```

### 6.1 但端到端不通（RISK-009 最典型的一处）

JS 是这个问题最容易看清的地方，因为**同一套运行时内两侧都在**：

| 侧 | 文件 | 编码 |
|---|---|---|
| Builder | `spoi_builder.js:127-128` | `writeU32` |
| Executor | `spoi_executor.js:118-124` | `readVarint` |

```javascript
// spoi_builder.js:127-128 —— 写 4 字节小端
writeVarint(len);
writeU32(seg);

// spoi_executor.js:118-124 —— 读变长
const pathLen = readVarint();
const seg = readVarint();
```

**同一个包里，builder 写 u32、executor 读 varint。**

### 6.2 为什么这个缺陷特别阴

长度 < 128 时，u32 的低字节恰好等于该长度，varint 读出来的值**也是对的**。
所以：

- 小用例（路径段短）**看起来能用**
- 路径段长度 ≥ 128 时**立刻错位**

这类"大多数测试都过、偶发数据错"的缺陷最难排查。

---

## 7. JavaScript 专属注意事项

### 7.1 没有 `-t js`，别浪费时间试

见第 1 节。想生成 `.js` 只能走 `-t ts` → `tsc`，而 `-t ts` 当前有 100 个错误。

### 7.2 方法是 snake_case，不是驼峰

见第 3.1 节。82 个方法里 77 个下划线。这是最反直觉的一点。

### 7.3 取字节是 `to_array_buffer()`

见第 3.4 节。

### 7.4 数值精度

JS 的 `number` 是 IEEE 754 双精度。超过 2^53 的整数会丢精度。
`read_u64()` / `write_u64()` 对超大值不可靠。

### 7.5 `require` vs `import`

`runtimes/js/` 是 CommonJS（`require`）。生成产物用 ESM 还是 CommonJS
取决于 `tsc` 的 `--module` 选项。混用会报错。

### 7.6 无类型检查

JS 没有编译期检查。**「能跑」不等于「数据对」**——
RISK-009 那类缺陷在 JS 里会静默产生错误数据，不抛异常。

---

## 8. 决策建议

| 你的处境 | 建议 |
|---|---|
| 想用 JS 读写 C++ 数据 | **用 TypeScript**（`-t ts-meta` 可用），编译成 JS |
| 必须用纯 JS | 手写类型代码（第 5 节），或等 RISK-008 修复 |
| 只需要 SPOI | 可以用三个 spoi-js target，但注意线格式缺陷 |
| 前端浏览器环境 | TS 路线更稳（有类型检查，能在编译期发现问题） |

**结论：JavaScript 当前不是推荐的直接路径。TypeScript 是更实际的选择。**

---

## 9. 相关文档

| 需求 | 文档 |
|---|---|
| 全部 target 状态 | `generation-matrix.md` |
| TypeScript（推荐的替代路径） | `typescript.md` |
| metadata 从哪来 | `meta-extract.md` |
| SPOI 协议与角色 | `spoi-core.md` |
| 跨语言链路限制 | `spoi-cross-language.md` |
