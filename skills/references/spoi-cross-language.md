# SPOI 跨语言

- 依据 revision：`be5bb6de0cea5c1432c52fb4bc48836236b87092`
- **本文件的语言支持情况全部来自 `generation-matrix.json`**，不另行推断。
- 两者冲突时以 JSON 为准。

---

## 1. 支持矩阵：每语言三种角色

| 语言 | Builder | Executor | Accessor |
|---|---|---|---|
| TypeScript | `spoi-ts` **VERIFIED** | `spoi-ts-exec` **VERIFIED** | `spoi-ts-accessor` **VERIFIED** |
| JavaScript | `spoi-js` **VERIFIED** | `spoi-js-exec` **VERIFIED** | `spoi-js-accessor` **VERIFIED** |
| Python | `spoi-py` **VERIFIED** | `spoi-py-exec` **VERIFIED** | `spoi-py-accessor` **VERIFIED** |
| Go | `spoi-go` **VERIFIED** | **NOT SUPPORTED**（无此 target） | `spoi-go-accessor` **VERIFIED** |
| Java | `spoi-java` **VERIFIED** | **NOT SUPPORTED**（无此 target） | `spoi-java-accessor` **VERIFIED** |
| Kotlin | `spoi-kotlin` **VERIFIED** | **NOT SUPPORTED**（无此 target） | `spoi-kotlin-accessor` **VERIFIED** |
| Rust | `spoi-rust` **VERIFIED** | **NOT SUPPORTED**（无此 target） | `spoi-rust-accessor` **VERIFIED** |

### 这张表直接回答两个问题

**Q1：我这种语言能当发起方吗？** 看 Builder 列——7 种语言全部有 target 且 `VERIFIED`。

**Q2：我这种语言能当接收方吗？** 看 Executor 或 Accessor 列：

| 你的语言 | 能当接收方吗 | 用哪个 |
|---|---|---|
| TypeScript / JavaScript / Python | **能** | Executor（有反射，按名查字段）或 Accessor（按索引） |
| Go / Java / Kotlin / Rust | **能** | **只能用 Accessor**（无适用反射） |

**Executor 只有 3 个不是能力缺失。** 静态语言用 Accessor 等价实现，
区别只在「字段增删后是否必须重新生成代码」——Accessor 必须重生成。

## 2. 无支持证据的 executor 不得写成可用

本文件严格区分三种「没有」：

| 情况 | 表述 | 依据 |
|---|---|---|
| CLI 里**不存在**该 target | `NOT SUPPORTED`（设计决定） | 矩阵无此行，`--help` 无此项 |
| 存在但**未验证** | `UNVERIFIED` | 矩阵 status |
| 存在但有缺陷**产不出文件** | `BLOCKED` | 矩阵 status + 实测报告 |

本矩阵中 17 个 spoi target 全部为 `VERIFIED`（有实跑证据）。
**不存在把未验证 executor 写成可用的条目。**

## 3. 跨语言链路的真实状态

必须分清两层：**代码能生成** vs **字节流能互通**。

| 层 | 状态 | 证据 |
|---|---|---|
| 17 个 spoi target 生成代码 | **`VERIFIED`** | SPK-060 实跑 17/17，产出 1196 B ~ 22313 B |
| Builder → Executor 跨语言执行 | **`BLOCKED`** | RISK-009 线格式不对称 |
| C++ Shadow → C++ Executor 同进程 | **可用** | SPK-035，54 个测试用例覆盖 |

### 3.1 线格式为什么不通（RISK-009）

**路径段长度的编码方式两侧不一致：**

| 侧 | 编码 | 源码 |
|---|---|---|
| C++ Builder | `u32` 小端长度前缀 | `StreamPunkSPOIBuilder.hpp` |
| JS Builder | `writeU32` | `runtimes/js/spoi_builder.js:127-128` |
| JS Executor | `readVarint` | `runtimes/js/spoi_executor.js:118-124` |

**同一套 JS 运行时里，builder 写 u32、executor 读 varint。**
所以不只是跨语言不通，**同语言内也不通**。

TS 与 Python 运行时存在完全相同的缺陷：

| 运行时 | Builder 侧 | Executor 侧 |
|---|---|---|
| JS | `spoi_builder.js:127-128` `writeU32` | `spoi_executor.js:118-124` `readVarint` |
| TS | `spoi_builder.ts:127-128` `writeU32` | `spoi_executor.ts:118-122` `readVarint` |
| Python | `spoi_builder.py:120-122` `writeU32` | `spoi_executor.py:130-133` `readVarint` |

### 3.2 按场景判断能不能用

| 场景 | 当前能否用 |
|---|---|
| C++ 内部：Shadow 记录变更 → Executor 就地应用 | **能**（同进程，不经序列化边界） |
| C++ 内部：Pipe/Builder 构造查询 → 本地消费 | **能**（构造与序列化可用） |
| C++ 生成字节流 → JS/TS/Python 执行 | **不能** |
| JS/TS/Python 生成字节流 → 任何执行端 | **不能** |
| 静态语言 Accessor 接收 | **生成可用，执行受同一缺陷影响** |

## 4. 常见的跨语言集成模式

下面两种是设计意图。**当前受 RISK-009 限制，执行环节不可用。**

### 模式 A：服务端生成增量，广播给客户端

```
【伪代码，不可直接执行】
  C++ 服务端：
    Shadow 跟踪字段变更 → 指令序列 → SPOI 字节流
    ↓ 通过 WebSocket 广播
  客户端（JS/TS）：
    Executor 解析 → 就地更新本地对象
```

**当前状态**：服务端生成可用（Shadow 有 54 个测试），
**客户端解析不可用**（RISK-009）。

### 模式 B：客户端发指令，服务端执行

```
【伪代码，不可直接执行】
  客户端：Builder 构造指令 → 字节流
    ↓
  C++ 服务端：Executor 执行
```

**当前状态**：客户端构造可用，**服务端接收不可用**（同一缺陷）。

### 替代方案（现在就能用）

需要立刻做跨语言同步时，用**普通序列化**传完整对象，
而不是 SPOI 增量。功能上退一步（带宽换可靠性），但链路是通的。

## 5. 消息信封（与 SPOI 载荷无关）

WebSocket 等传输层的消息类型枚举属于**应用层协议**，不由 StreamPunk 定义。
你需要自己区分「完整对象」与「SPOI 指令」。

```
【伪代码，不可直接执行】
Envelope {
  msgType: u8        // 0=全量对象, 1=SPOI 增量, 2=查询请求, 3=查询结果
  typeId:  u32       // 根对象类型
  payload: bytes     // 序列化对象 或 SPOI 字节流
}
```

StreamPunk 只负责 `payload` 的内容，`msgType` 与路由由你的应用决定。

## 6. 各语言接入命令（按矩阵结果）

### TypeScript（Builder + Executor + Accessor 齐全）

```powershell
# 占位符：<meta>、<out>
& sp-gen -t spoi-ts -p <out>.ts -m <meta>            # Builder
& sp-gen -t spoi-ts-exec -p <out>2.ts -m <meta>      # Executor
& sp-gen -t spoi-ts-accessor -p <out>3.ts -m <meta>  # Accessor
```

### JavaScript（三件齐全）

```powershell
& sp-gen -t spoi-js -p <out>.js -m <meta>
& sp-gen -t spoi-js-exec -p <out>2.js -m <meta>
& sp-gen -t spoi-js-accessor -p <out>3.js -m <meta>
```

### Python

```powershell
& sp-gen -t spoi-py -p <out>.py -m <meta>
& sp-gen -t spoi-py-exec -p <out>2.py -m <meta>
& sp-gen -t spoi-py-accessor -p <out>3.py -m <meta>
```

### Go / Java / Kotlin / Rust（**无 Executor**）

```powershell
& sp-gen -t spoi-go-accessor -p <out>.go -m <meta>
& sp-gen -t spoi-java-accessor -p <out>.java -m <meta>
& sp-gen -t spoi-kotlin-accessor -p <out>.kt -m <meta>
& sp-gen -t spoi-rust-accessor -p <out>.rs -m <meta>
```

这四门语言**只有 Accessor**。写 `-t spoi-go-exec` 会得到
`Error: Unsupported target language: spoi-go-exec`，exit=1。

## 7. 一致性保证

本文件由脚本从 `generation-matrix.json` 生成，语言支持与状态不可手工偏离。

```powershell
python WORKSPACE_ROOT/.helpers/spk036_cross.py <PLAN_ROOT> <WORKSPACE_ROOT>
```

## 8. 相关文档

| 需求 | 文档 |
|---|---|
| 协议与操作码 | `spoi-core.md` |
| 查询侧写法 | `spoi-query.md` |
| 增量更新 | `spoi-shadow.md` |
| 全部 target 状态 | `generation-matrix.md` |
| metadata 从哪来 | `meta-extract.md` |
