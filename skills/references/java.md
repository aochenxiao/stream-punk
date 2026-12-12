# Java

StreamPunk 的 Java 前端。

> 命令与状态以 `generation-matrix.md` 为准。
> **Java 的方法是 snake_case（`read_u32`），虽然类名是驼峰——不要因为"Java 惯例驼峰"就猜错。**

---

## 1. 状态：Java 是可用性最好的语言之一

| 路径 | 命令 | 状态 | 实测 |
|---|---|---|---|
| 直接生成 | `-t java` | **`VERIFIED`** | 48833 B，`javac` 通过产出 **31 个 class** |
| meta 生成 | `-t java-meta` | **`VERIFIED`** | 15180 B，`javac` 通过 |

**Java 是唯一同时支持「免 metadata 直接生成」与「meta 生成」且两者都能编译的语言。**

### 1.1 但直接生成只给 demo 类型

```powershell
& sp-gen -t java -p <out>.java
```

生成 48833 B、能编译，但内容是内置 demo 类型，**不是你的类型**。
`-I` 是死参数改不了。

要用自己的类型必须走：

```powershell
# 占位符：<meta>、<out>
& sp-gen -t java-meta -p <out>.java -m <meta>
```

### 1.2 编译必须加 `-encoding UTF-8`

```powershell
& javac -encoding UTF-8 -d classes <out>.java
```

**不加会失败**：产物里的注释是中文，Windows 默认编码是 GBK，
`javac` 会报 `unmappable character` 或直接语法错误。这是实测踩过的坑。

---

## 2. 真实 API（源码与生成产物双重核实）

### 2.1 生成的类清单

`-t java-meta` 对 gomoku metadata 的产物包含：

| 类 | 作用 |
|---|---|
| `SpRef` | `std::shared_ptr` 映射 |
| `SpArray` | 变长数组容器 |
| `I` | 输入流（读） |
| `O` | 输出流（写） |
| `E_StreamPunkType` | 类型枚举 |
| `Base` | 所有生成类型的基类 |
| 以及你的类型（示例里是 `Stone` / `Move` / `GameState`） | |

### 2.2 `I` 的方法（36 个 public，snake_case）

以下来自 `runtimes/java/stream-punk.java` 的 `class I`：

| 类别 | 方法 |
|---|---|
| 状态 | `hasMoreData` |
| 无符号整数 | `read_u8` / `read_u16` / `read_u32` / `read_u64` |
| 有符号整数 | `read_i8` / `read_i16` / `read_i32` / `read_i64` |
| 浮点 | `read_f32` / `read_f64` |
| 字符 | `read_ch` / `read_ch8` / `read_ch16` / `read_ch32` |
| 布尔 | `read_bl` |
| 长度 | `read_sz` |
| 字节 | `read_bytes` |
| 字符串 | `read_string` / `read_u8string` / `read_u16string` / `read_u32string` / `read_std_string` |
| 指针 | `read_ptr` / `read_ptr_with_typeID` |
| 容器 | `read_array` / `read_Array` / `read_set` / `read_unordered_set` / `read_map` / `read_unordered_map` / `read_vector` / `read_deque` / `read_list` / `read_forward_list` / `read_SpArray` |

**另外**：`-t java-meta` 的**生成产物**会追加 `read_obj()`。
它不在 runtime 源码里，是生成器注入的——所以只含 runtime、不含生成代码时没有这个方法。

### 2.3 `O` 的方法（26 个 public）

以下来自 `runtimes/java/stream-punk.java` 的 `class O`：

| 类别 | 方法 |
|---|---|
| 无符号整数 | `write_u8` / `write_u16` / `write_u32` / `write_u64` |
| 有符号整数 | `write_i8` / `write_i16` / `write_i32` / `write_i64` |
| 浮点 | `write_f32` / `write_f64` |
| 字符 | `write_ch` / `write_ch8` / `write_ch16` / `write_ch32` |
| 布尔 | `write_bl` |
| 长度 | `write_sz` |
| 字符串 | `write_string` / `write_u8string` / `write_u16string` / `write_u32string` |
| 指针 | `write_ptr` / `write_ptr_with_typeID` |
| 容器 | `write_Array` / `write_set` / `write_map` |
| 取字节 | `to_bytes` |

**`-t java-meta` 的生成产物另加 `write_obj()`**（同样不在 runtime 源码里）。

### 2.4 读写严重不对称（重要）

`I` 有 36 个方法、`O` 只有 26 个。**下列项 `I` 有读方法但 `O` 没有对应写方法：**

| `I` 有 | `O` 是否有 `write_` 对应 |
|---|---|
| `read_bytes` | **无** |
| `read_array` | **无** |
| `read_SpArray` | **无** |
| `read_vector` | **无** |
| `read_deque` | **无** |
| `read_list` | **无** |
| `read_forward_list` | **无** |
| `read_unordered_map` | **无** |
| `read_unordered_set` | **无** |
| `read_std_string` | **无** |

能写容器的只有 `write_Array` / `write_set` / `write_map` 三个。

**不要假设读写对称。** 写之前先查 `class O` 到底有什么。
若你的 C++ 类型含 `std::deque` / `std::list` / `std::unordered_map` 等，
Java 侧可能写不出来——这属于**能力边界**，不是用法错。

### 2.4 命名风格对照

| 语言 | 读 u32 | 风格 |
|---|---|---|
| **Java** | **`i.read_u32()`** | snake_case |
| TypeScript（生成产物） | `i.readU32()` | camelCase |
| Go | `i.ReadU32()` | PascalCase |
| Python / Kotlin / Rust | `i.read_u32()` | snake_case |

**Java 是最容易猜错的一门**：类名 `SpRef` / `SpArray` 是驼峰，
方法是 snake_case。两套风格混在一份文件里。

---

## 3. 完整往返

```java
// 写
Stone s = new Stone();
s.row = 5; s.col = 6; s.player = 2;

O o = new O();
o.write_obj(s);                 // 注意是 write_obj，不是 writeObj
byte[] data = o.to_bytes();     // 16 字节

// 读
I i = new I(data);
Base back = i.read_obj();
// back 是 Stone，{row:5, col:6, player:2}
```

`write_obj` 会先写 4 字节 typeID 再写字段，与 C++ 侧行为一致。

---

## 4. 类型映射

C++ → Java 的常见映射：

| C++ | Java |
|---|---|
| `std::int32_t` / `i32` | `int` |
| `std::int64_t` / `i64` | `long` |
| `std::uint32_t` / `u32` | `long`（Java 无无符号，用宽类型装） |
| `float` / `f32` | `float` |
| `double` / `f64` | `double` |
| `std::string` | `String` |
| `bool` | `boolean` |
| `std::vector<T>` | `SpArray` 或 `ArrayList` |
| `std::shared_ptr<T>` | `SpRef<T>` |

**注意 `u32` → `long`**：Java 没有无符号整数，`read_u32()` 返回 `long`
（源码 `stream-punk.java:87` 确认 `public long read_u32()`）。
如果按 `int` 接收会丢精度或编译失败。

---

## 5. SPOI in Java

| target | 角色 | 状态 | 命令 |
|---|---|---|---|
| `spoi-java` | Builder | **`VERIFIED`** | `& sp-gen -t spoi-java -p <out>.java -m <meta>` |
| `spoi-java-accessor` | Accessor | **`VERIFIED`** | `& sp-gen -t spoi-java-accessor -p <out>.java -m <meta>` |
| `spoi-java-exec` | — | **`NOT SUPPORTED`** | 不存在 |

### 为什么没有 `spoi-java-exec`

Java 虽有反射，但 StreamPunk 选择用 Accessor 而非 Executor：

- Accessor 把字段索引在**生成期**烧进代码，运行期零反射；
- Executor 需要在运行期按字符串查字段，性能与可预测性都差。

**这是设计决定，不是缺失。** 代价是字段增删后必须重新生成。

### 端到端仍受线格式缺陷影响

`RISK-009`：`runtimes/java/spoi_builder.java` 用 u32 写路径段长度，
`spoi_executor.java` 用 varint 读。同语言内也不兼容。

---

## 6. Java 专属注意事项

### 6.1 `javac` 必须 `-encoding UTF-8`

见第 1.2 节。这是最高频的失败原因。

### 6.2 类名驼峰、方法 snake_case

见第 2.4 节。写代码时两套风格并存，不要想着"统一"。

### 6.3 无无符号整数

`read_u32()` 返回 `long`，`read_u64()` 也返回 `long`（可能溢出）。
若你的 C++ 类型用了 `u64` 且值超过 `Long.MAX_VALUE`，Java 侧会得到负数。

### 6.4 `SpArray` 而非原生数组

生成代码用 `SpArray` 包装容器，不是 `T[]`。
`SpArray` 提供 `at(int)` / `set(int, T)` / `size()`。

### 6.5 编译产物是多个 .class

一次 `javac` 会产出多个 `.class`（实测 `-t java-meta` 的 15180 B 源文件
编译出 31 个 class）。打包时要全部包含，不能只取一个。

### 6.6 Java 版本

实测环境：openjdk 1.11.0-2（`C:/Users/Administrator/.jabba/jdk/openjdk@1.11.0-2`）。
生成代码用 Java 11 语法，更高版本应也能编译。

---

## 7. 验证

```powershell
# 1. 编译（必须 -encoding UTF-8）
& javac -encoding UTF-8 -d classes <out>.java
# 期望：exit=0，classes/ 下出现多个 .class

# 2. 真实往返（更强）
& java -cp classes YourTest
```

**第 1 步通过不代表数据正确**——RISK-013 那类缺陷就是编译通过但数据错位。
Java 侧的容器行为本次未做字节级验证，标 `UNVERIFIED`。

---

## 8. 相关文档

| 需求 | 文档 |
|---|---|
| 全部 target 状态 | `generation-matrix.md` |
| metadata 从哪来 | `meta-extract.md` |
| 定义 C++ 类型 | `cpp-types.md` |
| SPOI 协议与角色 | `spoi-core.md` |
| 跨语言链路限制 | `spoi-cross-language.md` |
| Kotlin（同为 JVM，前提条件不同） | `kotlin.md` |
