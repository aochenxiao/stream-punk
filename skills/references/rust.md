# Rust

StreamPunk 的 Rust 前端。

> 命令与状态以 `generation-matrix.md` 为准。
> **Rust 全是 snake_case，取字节是 `to_bytes()`；但 `-t rust-meta` 当前产出 0 字节。**

---

## 1. 状态：生成器不可用

| 路径 | 命令 | 状态 | 实测 |
|---|---|---|---|
| 直接生成 | `-t rust` | **`NOT SUPPORTED`** | CLI 中不存在此 target |
| meta 生成 | `-t rust-meta` | **`BLOCKED`** | **产物 0 字节** |

### 1.1 `-t rust` 不存在

```powershell
$ sp-gen -t rust -p out.rs
Error: Unsupported target language: rust
exit=1
```

Rust 没有"免 metadata 直接生成"的路径。只有 `rust-meta`。

### 1.2 `-t rust-meta` 产出 0 字节

```powershell
# 占位符：<meta> 换成 metadata 文件
& sp-gen -t rust-meta -p <out>.rs -m <meta>
# → 产物 0 B
```

根因（源码级）：

```
tools/sp-gen/rust_generator.cpp:22-23
    auto srcDir = fs::path(__FILE__).parent_path();   // 只跳 1 层
    然后去找 srcDir / "stream-punk.rs"
```

`__FILE__` 是 `tools/sp-gen/rust_generator.cpp`，只跳一层得到 `tools/sp-gen/`，
而 runtime 实际在 `runtimes/rust/stream-punk.rs`——**需要跳三层**。

而且即使跳对层级，`tools/sp-gen/stream-punk.rs` 这个文件**从未存在过**。

这与 Go 的缺陷是同一个模式（`go_generator.cpp:104-105`），
对照 `ts_generator_2.cpp:286/305` 的三次 `parent_path()` 是正确写法。

### 1.3 这意味着什么

| 想做的事 | 现在能否做 |
|---|---|
| 让 Rust 读 C++ 写的字节 | **不能**（无生成代码） |
| 让 Rust 写 C++ 能读的字节 | **不能**（无生成代码） |
| 使用 SPOI 的 Rust Builder/Accessor | **能生成**（见第 5 节） |
| 直接用 `runtimes/rust/stream-punk.rs` 手写类型 | **可以做，但很繁琐**（见第 4 节） |

**结论：Rust 的"数据类型代码生成"这条路径当前完全不可用。**
这不是配置问题，修不了——除非改生成器源码。

---

## 2. Rust runtime 是这批里质量较好的

`runtimes/rust/stream-punk.rs`（12276 B，482 行）虽然是"手写 runtime"，
但方法覆盖较全：

| 指标 | 值 |
|---|---|
| 读方法（`impl I`） | **33** |
| 写方法（`impl O`） | **27** |
| `SpVariant` 方法 | 3（`new` / `read_variant` / `write_variant`） |
| 顶层函数 | `read_obj` / `write_obj` |

对比其他语言运行时（读方法数）：

| 语言 | 读方法 | 写方法 | 取字节 |
|---|---|---|---|
| JS | 41 | 41 | `to_array_buffer()` |
| **Rust** | **33** | **27** | **`to_bytes()`** |
| Python | 40 | 38 | `to_bytes()` |
| Java | 36 | 26 | `to_bytes()` |
| Kotlin | 23 | 23 | `toBytes()` |
| TS（生成产物） | — | — | `toBytes()` |

Rust 的覆盖面超过 Java/Kotlin。

---

## 3. 真实 API（源码核实）

### 3.1 命名：全部 snake_case

Rust 的 61 个方法**没有一个是 camelCase**，全是 snake_case。

```rust
i.read_u32()      // ✅
i.readU32()       // ❌ 不存在
o.to_bytes()      // ✅
o.toBytes()       // ❌ 不存在
```

这是这批语言里最一致的——符合 Rust 惯例。

### 3.2 `I`（读）——33 个方法

| 类别 | 方法 |
|---|---|
| 构造 | `new` |
| 状态 | `has_more_data` |
| 定位 | `skip_bytes` |
| 无符号整数 | `read_u8` / `read_u16` / `read_u32` / `read_u64` |
| 有符号整数 | `read_i8` / `read_i16` / `read_i32` / `read_i64` |
| 浮点 | `read_f32` / `read_f64` |
| 字符 | `read_ch` / `read_ch8` / `read_ch16` / `read_ch32` |
| 布尔 | `read_bl` |
| 长度 | `read_sz` |
| 字符串 | `read_string` / `read_u8string` / `read_u16string` / `read_u32string` / `read_std_string` |
| 指针 | `read_ptr` / `read_ptr_with_typeID` |
| 容器 | `read_Array` / `read_set` / `read_map` / `read_vector` / `read_deque` / `read_list` / `read_forward_list` |

### 3.3 `O`（写）——27 个方法

| 类别 | 方法 |
|---|---|
| 构造 | `new` |
| 无符号整数 | `write_u8` / `write_u16` / `write_u32` / `write_u64` |
| 有符号整数 | `write_i8` / `write_i16` / `write_i32` / `write_i64` |
| 浮点 | `write_f32` / `write_f64` |
| 字符 | `write_ch` / `write_ch8` / `write_ch16` / `write_ch32` |
| 布尔 | `write_bl` |
| 长度 | `write_sz` |
| 字符串 | `write_string` / `write_u8string` / `write_u16string` / `write_u32string` |
| 指针 | `write_ptr` / `write_ptr_with_typeID` |
| 容器 | `write_Array` / `write_set` / `write_map` |
| **取字节** | **`to_bytes()`** |

### 3.4 读写不对称（6 处）

`I` 有 33 个、`O` 有 27 个。下列项有读无写：

| `I` 有 | `O` 是否有对应 |
|---|---|
| `read_vector` | **无** |
| `read_deque` | **无** |
| `read_list` | **无** |
| `read_forward_list` | **无** |
| `read_std_string` | **无** |
| `read_Array` | **无**（只有 `write_Array`，大小写不同） |

能写容器的只有 `write_Array` / `write_set` / `write_map` 三个。

**注意 `read_Array` 与 `write_Array` 的大小写**：读侧是 `read_Array`（大写 A），
写侧是 `write_Array`——看似对称但不在同一组，容易误以为有 `read_array`。

---

## 4. 手写类型代码（当前唯一可走的路）

如果必须现在用 Rust 读写 C++ 数据，只能照 runtime 手写。

```rust
// 伪代码，不可直接执行（需按你的类型手写）
use stream_punk::{O, I};

// 写
let mut o = O::new();
o.write_u32(47);      // typeID
o.write_i32(5);       // row
o.write_i32(6);       // col
o.write_i32(2);       // player
let bytes = o.to_bytes();

// 读
let mut i = I::new(&bytes);
let type_id = i.read_u32();
let row = i.read_i32();
```

**这条路可行但成本高**：字段增删都要手改，且容易与 C++ 侧偏移。
只有在你不得不现在就用 Rust 时才选它。

---

## 5. SPOI in Rust

| target | 角色 | 状态 | 尺寸 |
|---|---|---|---|
| `spoi-rust` | Builder | **`VERIFIED`** | — |
| `spoi-rust-accessor` | Accessor | **`VERIFIED`** | 22313 B |
| `spoi-rust-exec` | — | **`NOT SUPPORTED`** | 不存在 |

```powershell
& sp-gen -t spoi-rust -p <out>.rs -m <meta>
& sp-gen -t spoi-rust-accessor -p <out_acc>.rs -m <meta>
```

`spoi-rust-accessor` 产出 22313 B，是这批 spoi target 里最大的。

### 为什么没有 `spoi-rust-exec`

Rust 没有反射。用 Accessor 由生成器预先烧好字段索引，运行期零反射直达。

**这是设计决定，不是缺失。** 代价是字段增删后必须重新生成。

### 端到端不通

`RISK-009`：脚本侧 builder 写 u32、executor 读 varint。
Rust 侧也受影响。

---

## 6. Rust 专属注意事项

### 6.1 没有 `-t rust`，别试

见第 1 节。

### 6.2 `rust-meta` 产出 0 字节

见第 1.2 节。这条路径修不了，除非改生成器源码。

### 6.3 全部 snake_case

见第 3.1 节。这是这批语言里命名最一致的。

### 6.4 `read_Array` 的怪异大小写

见第 3.4 节。读侧 `read_Array` 大写 A，写侧 `write_Array`。
没有 `read_array`（全小写）。

### 6.5 需要 `RUSTUP_HOME`

```powershell
$env:RUSTUP_HOME = "C:/Users/Administrator/.rustup"
& "D:/env/rust/cargo/bin/rustc.exe" --version
# rustc 1.98.1
```

不设会因默认路径权限失败。

### 6.6 所有权与借用

`I` / `O` 用 `&mut self`，意味着同一时刻只能有一个可变借用。
写多个类型时需要分次或传引用，不能像 Java/Python 那样随手共享。

### 6.7 `Box<dyn SpBase>` 而非裸指针

`read_obj` 返回 `Option<Box<dyn SpBase>>`，不是裸指针。
需要向下转型时用 `downcast`。

### 6.8 无 GC，注意生命周期

生成的类型若要持有 `SpRef<T>`，要考虑生命周期标注。
这与 Java/Python 的 GC 语义不同，**不要照搬其他语言的对象图设计**。

---

## 7. 验证

```powershell
$env:RUSTUP_HOME = "C:/Users/Administrator/.rustup"

# 编译 runtime（需构造 crate）
cd D:\project\stream-punk\runtimes\rust
& "D:/env/rust/cargo/bin/rustc.exe" --crate-type lib stream-punk.rs
```

实测：`rustc 1.98.1` 可用。**注意这是编译 runtime 本身，
不代表 `-t rust-meta` 的产物可用（那个是 0 字节）。**

---

## 8. 决策建议

| 你的处境 | 建议 |
|---|---|
| 只是评估，不急着上线 | **等生成器修复**。手写成本高于等待 |
| 必须现在就用 Rust | 照 runtime 手写类型；先读 `stream-punk.rs` 的 `impl I` / `impl O` 确认可用方法 |
| 只需要 SPOI 的 Rust 侧 | 可以用 `spoi-rust` / `spoi-rust-accessor`（能生成），注意线格式缺陷 |
| 可以换语言 | TypeScript 或 Java 是当前可用性最好的两条路径 |

**Rust 与 Go 的处境相同：生成器缺陷（跳错目录层级），不是配置问题。**

---

## 9. 相关文档

| 需求 | 文档 |
|---|---|
| 全部 target 状态 | `generation-matrix.md` |
| Go（同样 0 字节，同一类缺陷） | `go.md` |
| metadata 从哪来 | `meta-extract.md` |
| 定义 C++ 类型 | `cpp-types.md` |
| SPOI 协议与角色 | `spoi-core.md` |
| 跨语言链路限制 | `spoi-cross-language.md` |
