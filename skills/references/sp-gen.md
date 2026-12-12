# sp-gen 命令行手册

- 依据 revision：`be5bb6de0cea5c1432c52fb4bc48836236b87092`
- target 清单来源：`sp-gen --help`（26 个）
- **本文件与 `generation-matrix.json` 逐项一致**；两者冲突时以 JSON 为准。

共 **26** 个 target、**6** 个选项。

---

## 1. 三个参数就够起步

```powershell
# 占位符：<target> 换成具体目标，<out> 换成输出路径
& sp-gen -t <target> -p <out>

# 需要 metadata 的目标（*-meta 与 spoi-*）再加 -m
& sp-gen -t <target> -p <out> -m <meta.bin>
```

## 2. 全部选项

| 选项 | 需参数 | 状态 | 作用 |
|---|---|---|---|
| `--help / -h` | 否 | **VERIFIED** | 打印帮助 |
| `--include / -I` | 是 | **UNVERIFIED** | **死参数**：`main.cpp:86` 赋值后从未被读取，所有 `generate_*` 签名不接收该参数；实测传不同目录产物 sha256 完全相同 |
| `--meta / -m` | 是 | **VERIFIED** | metadata 文件路径，仅 `-meta` 与 `spoi-*` target 需要 |
| `--no-embed-runtime` | 否 | **VERIFIED** | 不内嵌 runtime，改为把 runtime 文件复制到产物旁 |
| `--path / -p` | 是 | **VERIFIED** | 输出路径。多数 target 传文件；`kotlin-meta` 传**目录** |
| `--target / -t` | 是 | **VERIFIED** | 选择生成目标。合法值以 `--help` 的 Supported targets 为准，共 26 个 |

### 关于 `-I/--include`（重要的坑）

它是**死参数**：`main.cpp:86` 赋值后从未被读取，所有 `generate_*` 函数签名也不接收它。
传任何值都不生效，且**静默忽略、exit 0**——不会报错，容易误以为生效了。

实测两独立方法确认：

1. 源码：`include_dir` 只在 `main.cpp:86` 出现一次，此后无引用；
2. 行为：同 `-t ts` 分别传两个不同 `-I` 目录，产物 sha256 **完全相同**。

想改变生成器看到的类型，只能改 metadata（`-m`），不能用 `-I`。

## 3. 全部 target

按角色分四组。共 26 个，与 `--help` 完全一致。

### 3.1 数据类型生成（role = data）

生成某一语言的类型代码。注意 `reflects_user_types` 列：`False` 表示只输出内置 demo 类型。

| target | 语言 | 需要 `-m` | 反映用户类型 | 状态 | 产物 | 字节 |
|---|---|---|---|---|---|---|
| `ts` | TypeScript | 否 | False | **UNVERIFIED** | `.ts` | 43801 |
| `ts-meta` | TypeScript | 是 | True | **VERIFIED** | `.ts` | 23213 |
| `py` | Python | 否 | False | **VERIFIED** | `.py` | 43410 |
| `py-meta` | Python | 是 | UNKNOWN | **BLOCKED** | `.py` | UNVERIFIED |
| `java` | Java | 否 | False | **VERIFIED** | `.java` | 48833 |
| `java-meta` | Java | 是 | True | **VERIFIED** | `.java` | 23459 |
| `go-meta` | Go | 是 | UNKNOWN | **BLOCKED** | `.go` | UNVERIFIED |
| `rust-meta` | Rust | 是 | UNKNOWN | **BLOCKED** | `.rs` | UNVERIFIED |
| `kotlin-meta` | Kotlin | 是 | True | **VERIFIED** | `UNKNOWN` | 11087 |

### 3.2 SPOI Builder

发起方，把操作编码成指令字节流。7 种语言齐全。

| target | 语言 | 状态 | 字节 |
|---|---|---|---|
| `spoi-py` | Python | **VERIFIED** | 13603 |
| `spoi-ts` | TypeScript | **VERIFIED** | 12960 |
| `spoi-go` | Go | **VERIFIED** | 13357 |
| `spoi-rust` | Rust | **VERIFIED** | 13698 |
| `spoi-js` | JavaScript | **VERIFIED** | 11970 |
| `spoi-java` | Java | **VERIFIED** | 18532 |
| `spoi-kotlin` | Kotlin | **VERIFIED** | 14074 |

### 3.3 SPOI Executor（仅动态语言）

接收方，按类型名/字段名反射执行。**只有 3 个不是缺失**——静态语言用 accessor。

| target | 语言 | 状态 | 字节 |
|---|---|---|---|
| `spoi-py-exec` | Python | **VERIFIED** | 1085 |
| `spoi-ts-exec` | TypeScript | **VERIFIED** | 1128 |
| `spoi-js-exec` | JavaScript | **VERIFIED** | 1196 |

### 3.4 SPOI Accessor（全部 7 语言）

接收方，按字段索引零反射执行。7 种语言齐全。

| target | 语言 | 状态 | 字节 |
|---|---|---|---|
| `spoi-go-accessor` | Go | **VERIFIED** | 13279 |
| `spoi-java-accessor` | Java | **VERIFIED** | 18023 |
| `spoi-kotlin-accessor` | Kotlin | **VERIFIED** | 14919 |
| `spoi-py-accessor` | Python | **VERIFIED** | 15165 |
| `spoi-ts-accessor` | TypeScript | **VERIFIED** | 20785 |
| `spoi-js-accessor` | JavaScript | **VERIFIED** | 14619 |
| `spoi-rust-accessor` | Rust | **VERIFIED** | 22313 |

## 4. 按状态分组（先看这个决定能不能用）

### `VERIFIED` — 实测可用（22 个）

```
ts-meta, py, java, java-meta, kotlin-meta, spoi-py, spoi-ts, spoi-go, spoi-rust, spoi-js, spoi-java, spoi-kotlin, spoi-py-exec, spoi-ts-exec, spoi-js-exec, spoi-go-accessor, spoi-java-accessor, spoi-kotlin-accessor, spoi-py-accessor, spoi-ts-accessor, spoi-js-accessor, spoi-rust-accessor
```

### `UNVERIFIED` — 存在但产物不可用（1 个）

```
ts
```

### `BLOCKED` — 存在但产不出文件（3 个）

```
py-meta, go-meta, rust-meta
```

## 5. 已验证可用的完整命令

下面每条都实跑过，命令照抄可用（`<...>` 为占位符）。

### TypeScript（需 metadata）

```powershell
& sp-gen -t ts-meta -p <out>.ts -m <meta.bin>
# 产物会重复输出 export class Base，需删第二处后 tsc 才能通过（已登记缺陷）
& tsc --target ES2020 --module CommonJS --skipLibCheck --noEmit <out>.ts
```

### Java（需 metadata，编译必须 -encoding UTF-8）

```powershell
& sp-gen -t java-meta -p <out>.java -m <meta.bin>
& javac -encoding UTF-8 -d classes <out>.java
```

不加 `-encoding UTF-8` 会因中文注释 + 系统默认 GBK 而失败。这是实测过的。

### Kotlin（三步，缺一不可）

```powershell
# 1) runtime 必须在 CWD（生成器用 CWD 相对路径找它）
Copy-Item runtimes/kotlin/stream-punk.kt -Destination .
# 2) -p 传目录（唯一如此的目标）
& sp-gen -t kotlin-meta -p .\gen\ -m <meta.bin>
# 3) 只编译生成的那一个文件（已内嵌 runtime）
& kotlinc .\gen\stream-punk-data.kt -d out.jar
```

第 3 步不要再把 `stream-punk.kt` 当源文件一起编译——两者都定义 `SpRef`，会报 `redeclaration`。

### Python（直接生成，无需 metadata）

```powershell
& sp-gen -t py -p <out>.py
```

### SPOI（任一语言 Builder）

```powershell
& sp-gen -t spoi-js -p <out>.js -m <meta.bin>
```

## 6. 失败的命令（不要照抄，会白费时间）

| 命令 | 结果 | 原因 |
|---|---|---|
| `-t py-meta` | **BLOCKED**（0 字节） | 必须先把 `runtimes/py/stream-punk.py` 复制到 CWD（`python_generator.cpp:115` 硬编码 CWD 相对路 |
| `-t go-meta` | **BLOCKED**（0 字节） | runtime 定位缺陷：`go_generator.cpp:104-105` 用 `__FILE__` 找 `tools/sp-gen/stream-punk |
| `-t rust-meta` | **BLOCKED**（0 字节） | runtime 定位缺陷：`rust_generator.cpp:22-23` 用 `__FILE__` 找 `tools/sp-gen/stream-punk |

### 不存在的 target

下面这些常被误以为存在：

| 写法 | 实际 |
|---|---|
| `-t js` | **不存在**。JS 无直接生成器，只能 `-t ts` → tsc |
| `-t kotlin` | **不存在**。只有 `-t kotlin-meta` |
| `-t rust` | **不存在**。只有 `-t rust-meta` |
| `-t go` | **不存在**。只有 `-t go-meta` |
| `-t spoi-go-exec` 等静态语言 exec | **不存在**。用 `-accessor` |

试了会得到 `Error: Unsupported target language: <name>`，exit=1。

## 7. 覆盖契约

```json
{
  "targets_total": 26,
  "targets_documented": 26,
  "undocumented": [],
  "options_total": 6,
  "options_documented": 6,
  "undocumented_options": []
}
```

规则：`targets_total == len(targets) + len(undocumented)`。
任何未收录的 target 必须进 `undocumented` 并附理由，不允许静默省略。
当前**差集为空**。

## 8. 一致性保证

本文件由 `WORKSPACE_ROOT/.helpers/spk031_spgen.py` 从 `generation-matrix.json` 自动生成，
矩阵变化后重跑即可保持同步。手工编辑本文件会造成漂移。

```powershell
python WORKSPACE_ROOT/.helpers/spk031_spgen.py <PLAN_ROOT> <WORKSPACE_ROOT>
```
