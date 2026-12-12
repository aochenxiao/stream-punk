# Kotlin

StreamPunk 的 Kotlin 前端。

> 命令与状态以 `generation-matrix.md` 为准。
> **Kotlin 的 `-p` 传目录（唯一如此的目标），且必须先把 runtime 放到 CWD。**

---

## 1. 状态与三步用法

| 路径 | 命令 | 状态 | 实测 |
|---|---|---|---|
| 直接生成 | `-t kotlin` | **`NOT SUPPORTED`** | CLI 无此 target |
| meta 生成 | `-t kotlin-meta` | **`VERIFIED`** | CWD 有 runtime 时 11087 B，单文件编译成功产出 20905 B jar |

### 1.1 三步，缺一不可

```powershell
# 第 1 步：把 runtime 复制到 CWD
Copy-Item runtimes/kotlin/stream-punk.kt -Destination .

# 第 2 步：-p 传**目录**（唯一如此的目标）
& sp-gen -t kotlin-meta -p .\gen\ -m <meta>

# 第 3 步：只编译生成的那一个文件
& kotlinc .\gen\stream-punk-data.kt -d out.jar
```

### 1.2 每一步都不能省

| 漏掉 | 后果 |
|---|---|
| 第 1 步（CWD runtime） | 产物只有 **2214 B**，编译报 `unresolved reference 'Base'` |
| 第 2 步传文件而非目录 | `-p` 语义不同，产物落到意料外的位置 |
| 第 3 步多编译 `stream-punk.kt` | **`error: redeclaration: class SpRef`**，exit=1 |

第 3 步的坑特别值得说：产物**已经内嵌了 runtime**，
所以单独编译它就够。再把 `stream-punk.kt` 一起编译，两个文件都定义 `SpRef`，冲突。

### 1.3 根因（RISK-015）

`tools/sp-gen/kotlin_generator.cpp:36`：

```cpp
std::ifstream runtime("stream-punk.kt");   // CWD 相对路径
```

打开成功就 `outfile << runtime.rdbuf()` 内嵌进产物，失败则只警告
`runtime code not included` 并继续——所以**不报错，只是产物缺半**。

这是典型的"静默降级"：exit=0，看不出问题，直到编译失败。

同一文件 `:48` 还硬编码了 `const val Base = 0`，埋下 typeID 不匹配的隐患
（见第 4 节）。

---

## 2. 真实 API（源码核实）

`runtimes/kotlin/stream-punk.kt`（225 行）。23 个读方法、23 个写方法。

### 2.1 命名：snake_case 为主，少数驼峰

| 风格 | 方法 |
|---|---|
| **snake_case**（主体） | `read_u8` / `read_u32` / `read_string` / `write_u32` / … |
| camelCase（少数） | `hasMoreData` / `readString` / `writeString` / `toBytes` |
| 混合 | `read_ptr_with_typeID` / `read_u8string`（下划线 + 驼峰） |

**三种命名混在一份文件里。** 与其他语言对照：

| 语言 | 读 u32 | 取字节 |
|---|---|---|
| **Kotlin** | **`read_u32()`** | **`toBytes()`** |
| JavaScript | `read_u32()` | `to_array_buffer()` |
| TypeScript（生成产物） | `readU32()` | `toBytes()` |
| Go | `ReadU32()` | `Bytes()` |
| Java / Python / Rust | `read_u32()` | `to_bytes()` |

### 2.2 `I` 的方法（23 个）

| 类别 | 方法 |
|---|---|
| 状态 | `hasMoreData` |
| 无符号整数 | `read_u8` / `read_u16` / `read_u32` / `read_u64` |
| 有符号整数 | `read_i8` / `read_i16` / `read_i32` / `read_i64` |
| 浮点 | `read_f32` / `read_f64` |
| 字符 | `read_ch` / `read_ch8` / `read_ch16` / `read_ch32` |
| 布尔 | `read_bl` |
| 长度 | `read_sz` |
| 字符串 | `read_string` / `read_u8string` / `read_u16string` / `read_u32string` / `readString` |
| 指针 | `read_ptr_with_typeID` |

**注意：Kotlin 的 `I` 没有容器方法**（无 `read_array` / `read_map` / `read_vector` 等）。
容器能力靠生成代码实现，不在 runtime 里。

### 2.3 `O` 的方法（23 个）

| 类别 | 方法 |
|---|---|
| 无符号整数 | `write_u8` / `write_u16` / `write_u32` / `write_u64` |
| 有符号整数 | `write_i8` / `write_i16` / `write_i32` / `write_i64` |
| 浮点 | `write_f32` / `write_f64` |
| 字符 | `write_ch` / `write_ch8` / `write_ch16` / `write_ch32` |
| 布尔 | `write_bl` |
| 长度 | `write_sz` |
| 字符串 | `write_string` / `write_u8string` / `write_u16string` / `write_u32string` / `writeString` |
| 指针 | `write_ptr_with_typeID` |
| **取字节** | **`toBytes()`** |

生成产物还会追加 `read_obj` / `write_obj`（不在 runtime 源码里）。

---

## 3. Kotlin 专属注意事项

### 3.1 `-p` 传目录，不是文件

**`kotlin-meta` 是唯一这样处理的目标。** 其他所有目标 `-p` 都是文件路径。

```powershell
& sp-gen -t kotlin-meta -p .\gen\ -m <meta>    # ✅ 目录
& sp-gen -t kotlin-meta -p out.kt -m <meta>    # ❌ 会误解
```

### 3.2 必须先把 runtime 放到 CWD

见第 1.2 节。这是 Kotlin 独有的前置要求
（`py-meta` 也有类似要求，见 `python.md`）。

### 3.3 只编译生成的单文件

产物已内嵌 runtime。把 `stream-punk.kt` 一起编译会 `redeclaration`。

### 3.4 需要 `JAVA_HOME`

`kotlinc` 依赖 JDK：

```powershell
$env:JAVA_HOME = "C:/Users/Administrator/.jabba/jdk/openjdk@1.11.0-2"
& "D:/env/kotlin/kotlinc/bin/kotlinc.bat" .\gen\stream-punk-data.kt -d out.jar
```

实测环境：kotlinc 2.3.21 + openjdk 1.11.0-2。

### 3.5 `stream-punk.kt` 与 `stream-punk.ts` 不同

Kotlin 的 runtime 只有 225 行（7 KB 级），比 TS 的 637 行小得多。
功能覆盖面也窄（无容器方法）。**不要假设它有 TS 那样的完整能力。**

### 3.6 typeID 硬编码隐患

`kotlin_generator.cpp:48` 硬编码 `const val Base = 0`。
若你的 metadata 里 Base 的 typeID 不是 0，生成的 Kotlin 代码会有 typeID 错配。

---

## 4. 完整用法

```powershell
# 准备
Copy-Item runtimes/kotlin/stream-punk.kt -Destination .
$env:JAVA_HOME = "C:/Users/Administrator/.jabba/jdk/openjdk@1.11.0-2"

# 生成（-p 是目录）
New-Item -ItemType Directory -Force .\gen
& sp-gen -t kotlin-meta -p .\gen\ -m <meta>

# 编译（只编生成的那个文件）
& "D:/env/kotlin/kotlinc/bin/kotlinc.bat" .\gen\stream-punk-data.kt -d out.jar
# 期望：exit=0，产出 20905 B 级 jar
```

### 4.1 但运行期的容器往返未验证

本次只验证了**编译成功**。含容器成员的类型是否能正确往返，
未做字节级测试，标 `UNVERIFIED`。

考虑到 TS（RISK-013）与 Python（RISK-014）都在容器上有缺陷，
**Kotlin 的容器行为应视为未知，用前必须实测。**

---

## 5. SPOI in Kotlin

| target | 角色 | 状态 | 尺寸 |
|---|---|---|---|
| `spoi-kotlin` | Builder | **`VERIFIED`** | — |
| `spoi-kotlin-accessor` | Accessor | **`VERIFIED`** | 14919 B |
| `spoi-kotlin-exec` | — | **`NOT SUPPORTED`** | 不存在 |

```powershell
& sp-gen -t spoi-kotlin -p <out>.kt -m <meta>
& sp-gen -t spoi-kotlin-accessor -p <out_acc>.kt -m <meta>
```

**`spoi-kotlin` 的 `-p` 也是传目录吗？** 不确定——只有 `kotlin-meta` 确认是目录。
SPOI 相关 target 用文件路径更安全，但仍需实测确认。

### 端到端不通

`RISK-009`：脚本侧 builder 写 u32、executor 读 varint。Kotlin 侧也受影响。

---

## 6. 验证

```powershell
# 1. 确认产物大小合理（应 > 10000 B，否则 runtime 没内嵌）
(Get-Item .\gen\stream-punk-data.kt).Length

# 2. 编译
& "D:/env/kotlin/kotlinc/bin/kotlinc.bat" .\gen\stream-punk-data.kt -d out.jar

# 3. 运行期验证（本次未做，需自行补）
```

**第 1 步是最快的成功判据**：2214 B = runtime 没内嵌走错了；11087 B = 正常。

---

## 7. 决策建议

| 你的处境 | 建议 |
|---|---|
| 需要 JVM 上的 StreamPunk | **优先用 Java**（可用性更好、无 CWD 前置要求、读写方法更全） |
| 必须用 Kotlin | 严格按第 1 节三步走；运行前务必实测容器往返 |
| 只看编译是否通过 | 2214 B 的产物会编译失败，是明确信号；11087 B 才是对的 |

**结论：Kotlin 可用但前提条件最苛刻（3 个前置步骤），Java 是 JVM 上更省事的选择。**

---

## 8. 相关文档

| 需求 | 文档 |
|---|---|
| 全部 target 状态 | `generation-matrix.md` |
| Java（JVM 上更推荐） | `java.md` |
| metadata 从哪来 | `meta-extract.md` |
| SPOI 协议与角色 | `spoi-core.md` |
| 跨语言链路限制 | `spoi-cross-language.md` |
