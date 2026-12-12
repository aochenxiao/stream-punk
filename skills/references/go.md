# Go

StreamPunk 的 Go 前端。

> 命令与状态以 `generation-matrix.md` 为准。
> **Go 用 PascalCase 导出的方法（`ReadU32`），与 TS/Python/Java 都不同，不要类推。**

---

## 1. 当前状态：生成器不可用

| 路径 | 命令 | 状态 | 实测 |
|---|---|---|---|
| 直接生成 | `-t go` | **`NOT SUPPORTED`** | CLI 中不存在此 target |
| meta 生成 | `-t go-meta` | **`BLOCKED`** | **产物 0 字节** |

### 1.1 `-t go` 不存在

```
$ sp-gen -t go -p out.go
Error: Unsupported target language: go
exit=1
```

Go 没有"免 metadata 直接生成"的路径。只有 `go-meta`。

### 1.2 `-t go-meta` 产出 0 字节

```powershell
# 占位符：<meta> 换成 metadata 文件
& sp-gen -t go-meta -p <out>.go -m <meta>
# → 产物 0 B
```

根因（源码级）：

```
tools/sp-gen/go_generator.cpp:104-105
    auto srcDir = fs::path(__FILE__).parent_path();   // 只跳 1 层
    然后去找 srcDir / "stream-punk.go"
```

但 `__FILE__` 是 `tools/sp-gen/go_generator.cpp`，只跳一层得到 `tools/sp-gen/`，
而 runtime 实际在 `runtimes/go/stream-punk.go`——**需要跳三层**。

而且即使跳对了层级，`tools/sp-gen/stream-punk.go` 这个文件**从未存在过**。

对照：同文件的 `ts_generator_2.cpp:286/305` 用了三次 `parent_path()`，
是正确写法。

### 1.3 这意味着什么

| 想做的事 | 现在能否做 |
|---|---|
| 让 Go 读 C++ 写的字节 | **不能**（无生成代码） |
| 让 Go 写 C++ 能读的字节 | **不能**（无生成代码） |
| 使用 SPOI 的 Go Builder/Accessor | **能生成**（见第 5 节） |
| 直接用 `runtimes/go/stream-punk.go` 手写类型 | **可以做，但很繁琐**（见第 3 节） |

**结论：Go 的"数据类型代码生成"这条路径当前完全不可用。**
这不是配置问题，修不了——除非改生成器源码。

---

## 2. 替代路径：直接用手写 runtime

如果你现在就需要 Go 侧能力，唯一可行的路是**自己照着 runtime 手写类型代码**。

`runtimes/go/stream-punk.go`（9289 B，486 行）是完整可用的基础 runtime，
它提供 `I`（读）与 `O`（写），你只需为每个类型手写 `Read`/`Write`。

这条路可行但成本高：字段增删都要手改，且容易与 C++ 侧偏移。
**只有在你不得不现在就用 Go 时才选它。**

---

## 3. 真实 API（源码核实）

### 3.1 导出清单

`runtimes/go/stream-punk.go` 的公开 API（PascalCase）：

| 类别 | 内容 |
|---|---|
| 指针/容器构造 | `NewSpRef` / `NewSpArray` / `NewSpVariant` |
| `SpArray` 方法 | `At` / `Set` / `Size` |
| `SpVariant` 方法 | `WriteVariant`，配合 `ReadVariant` |
| 输入流构造 | `NewI` / `NewIOffset` |
| 输出流构造 | `NewO` |

### 3.2 `I` 的读方法

| 方法 | 读什么 |
|---|---|
| `HasMoreData` | 是否还有数据 |
| `ReadU8` / `ReadU16` / `ReadU32` / `ReadU64` | 无符号整数 |
| `ReadI8` / `ReadI16` / `ReadI32` / `ReadI64` | 有符号整数 |
| `ReadF32` / `ReadF64` | 浮点 |
| `ReadCh` / `ReadCh8` / `ReadCh16` / `ReadCh32` | 字符 |
| `ReadBl` | bool |
| `ReadSz` | 长度前缀 |
| `ReadBytes` | 原始字节 |
| `ReadString` / `ReadU8String` / `ReadU16String` / `ReadU32String` | 字符串各编码 |
| `ReadPtr` / `ReadPtrWithTypeID` | 指针 |
| `ReadArray` / `ReadSet` / `ReadMap` / `ReadSpArray` | 容器 |

### 3.3 `O` 的写方法

`O` 提供 `WriteU8` / `WriteU16` / `WriteU32` … 与对应的容器/字符串方法，
以及 `Bytes()` 取出结果。

### 3.4 命名风格对照（最容易踩的坑）

| 语言 | 读 u32 | 说明 |
|---|---|---|
| **Go** | **`i.ReadU32()`** | PascalCase（Go 的导出规则） |
| TypeScript（生成产物） | `i.readU32()` | camelCase |
| Java | `i.readU32()` | camelCase |
| Python | `i.read_u32()` | snake_case |

Go 的方法必须**首字母大写**才能从包外访问，这是 Go 语言规则，不是 StreamPunk 的选择。
从其他语言抄代码时这里是第一个会错的地方。

---

## 4. Go 专属注意事项

### 4.1 `go.mod` 与环境

`runtimes/go/go.mod` 内容很短（33 B），是个最小模块声明。
用它编译需要设置 `GOCACHE` 与 `GOPATH`：

```powershell
$env:GOCACHE = "D:\project\stream-punk\.temp\skill-plan-workspace\toolchains\gocache"
$env:GOPATH  = "D:\project\stream-punk\.temp\skill-plan-workspace\toolchains\gopath"
& "C:\Program Files\Go\bin\go.exe" build ./...
```

不设这两个变量会因默认路径权限失败。

### 4.2 错误处理是显式的

Go 没有异常，读失败要检查 `error` 返回值。这与 Java/Python 的 try/catch、
TS 的 throw 完全不同，**不要把其他语言的错误处理模式搬过来**。

### 4.3 类型断言而非反射

Go 的 `interface{}` 需要类型断言。SPOI 的 Executor 在 Go 里不存在
（`-exec` 只有 3 个动态语言），Go 用 `-accessor` 按字段索引直达，
正是为了避开 Go 反射的性能与可预测性问题。

### 4.4 切片 vs 数组

`std::vector<T>` 映射到 Go 的切片 `[]T`，`std::array<T,N>` 映射到定长数组 `[N]T`。
两者在 Go 里是不同类型，不能互相赋值。

### 4.5 `runtimes/go` 里有测试文件

| 文件 | 行数 |
|---|---|
| `spoi_accessor_test.go` | 1453 |
| `spoi_boundary_test.go` | 2366 |
| `spoi_executor_test.go` | 1097 |
| `spoi_rigorous_test.go` | 1040 |
| `stream_punk_test.go` | 381 |

**这些测试是 Go 侧行为的权威来源。** 比你读 runtime 源码更快了解能力边界。

注意 `test_spoi_rigorous.go` 只有 97 B（2 行），而 `test_spoi_rigorous.go.bak`
是 28185 B——那是被改坏后的残留，不要使用。

---

## 5. SPOI in Go

| target | 角色 | 状态 | 命令 |
|---|---|---|---|
| `spoi-go` | Builder | **`VERIFIED`** | `& sp-gen -t spoi-go -p <out>.go -m <meta>` |
| `spoi-go-accessor` | Accessor | **`VERIFIED`** | `& sp-gen -t spoi-go-accessor -p <out>.go -m <meta>` |
| `spoi-go-exec` | — | **`NOT SUPPORTED`** | 不存在 |

### 为什么没有 `spoi-go-exec`

Go 是静态语言，没有"按字符串字段名查表"的可用反射路径。
用 Accessor 由生成器预先烧好字段索引，运行期零反射直达。

**这不是缺失，是设计。** 区别只在：字段增删后必须重新生成 Accessor 代码。

### 端到端仍受线格式缺陷影响

`RISK-009`：脚本侧 builder 用 u32 写路径段长度、executor 用 varint 读。
Go 的 `spoi_builder.go` 与 `spoi_executor.go` 也在其中。

所以：

- ✅ 可以生成 Builder / Accessor 代码
- ❌ 不要把 builder 产出的字节流交给任何执行端

---

## 6. 验证

```powershell
$env:GOCACHE = "D:\project\stream-punk\.temp\skill-plan-workspace\toolchains\gocache"
$env:GOPATH  = "D:\project\stream-punk\.temp\skill-plan-workspace\toolchains\gopath"

# 编译 runtime（已验证可用）
cd D:\project\stream-punk\runtimes\go
& "C:\Program Files\Go\bin\go.exe" build ./...

# 跑测试
& "C:\Program Files\Go\bin\go.exe" test ./...
```

实测：`go build` 通过（Go 1.26.3）。**注意这是编译 runtime 本身，
不代表 `-t go-meta` 的产物可用（那个是 0 字节）。**

---

## 7. 如果你一定要用 Go（决策建议）

| 你的处境 | 建议 |
|---|---|
| 只是评估，不急着上线 | **等生成器修复**。手写成本高于等待 |
| 必须现在就用 Go 读 C++ 数据 | 照 `runtimes/go/stream-punk.go` 手写类型；先读那 5 个测试文件了解预期行为 |
| 只需要 SPOI 的 Go 侧 | 可以用 `spoi-go` / `spoi-go-accessor`（能生成），但注意线格式缺陷 |
| 可以换语言 | TypeScript 或 Python 是当前可用性最好的两条路径 |

---

## 8. 相关文档

| 需求 | 文档 |
|---|---|
| 全部 target 状态 | `generation-matrix.md` |
| metadata 从哪来 | `meta-extract.md` |
| 定义 C++ 类型 | `cpp-types.md` |
| SPOI 协议与角色 | `spoi-core.md` |
| 跨语言链路限制 | `spoi-cross-language.md` |
