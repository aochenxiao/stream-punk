# 项目合规检查

检查一个 StreamPunk 项目是否合规。

> **核心原则：grep 只能证明"存在"，不能证明"正确"。**
> 本文把检查分为四个等级，每一级都标明它能证明什么、不能证明什么。
> **绝不用 L1 的结果宣称语义正确。**

---

## 1. 检查等级：先说清楚能证明什么

| 等级 | 方法 | 能证明 | **不能**证明 | 成本 |
|---|---|---|---|---|
| **L1 静态搜索** | grep / 正则 | 某段文本存在或不存在 | 语义是否正确、是否真的被调用 | 秒级 |
| **L2 编译链接** | 构建 | 语法正确、符号齐全、类型匹配 | 运行期行为、数据正确性 | 分钟级 |
| **L3 运行往返** | 实际执行 | 数据在字节层面正确 | 边界条件、并发、异常路径 | 分钟级 |
| **L4 语义验证** | 与预期值逐项比对 | 该场景下行为正确 | 其它场景 | 视覆盖面 |

### 1.1 什么情况下 L1 就够了

L1 **可以**给出确定结论的场景只有一类：**"存在性"判断**。

| 可判定（L1 够） | 不可判定（必须 L2+） |
|---|---|
| `custom_type.hpp` 是否存在 | 该文件的 `Xt_CustomType` 是否覆盖了所有类型 |
| 是否出现了 `DataView` 字样 | 客户端是否真的在用手写解析 |
| 是否 include 了某头文件 | 该头文件是否被实际使用 |
| 是否有 `fromJsonStream` 定义 | 该定义是否为合法桩 |

### 1.2 什么情况下 L1 绝不能作为结论

| 问题 | 为什么 grep 不行 |
|---|---|
| "序列化顺序正确吗" | 顺序取决于 X 宏展开，grep 看不到展开结果 |
| "字段类型映射对吗" | `u32` → Java 是 `long` 不是 `int`，需查生成产物 |
| "往返数据正确吗" | 必须实际跑，`RISK-013` 就是编译通过但数据错 |
| "所有类型都注册了吗" | grep 只能看到宏里写了几个，看不到是否遗漏 |

---

## 2. 检查清单（按 L1 → L4 顺序）

每项都标了**最低等级**。声明"通过"前必须达到该等级。

### 2.1 L1 静态检查（存在性）

| # | 检查什么 | 方法 | 结论强度 |
|---|---|---|---|
| 1 | `custom_type.hpp` 存在 | 找文件 | 存在/不存在（确定） |
| 2 | `Xt_CustomType` 非空 | 读文件看宏体 | 非空/空（确定） |
| 3 | 有无 `TypeDesc` 手写特化 | grep | 有/无（确定，但需人工判断是否与自动生成冲突） |
| 4 | 有无 `fromJsonStream` 定义 | grep | 有/无（确定） |
| 5 | 有无 `INIT_StreamPunk()` 调用 | grep | 有/无（确定） |
| 6 | include 了哪些 StreamPunk 头 | grep | 列出（确定） |

**到 L1 为止只能填"存在/不存在"，不能填"正确"。**

### 2.2 L2 编译链接（语法与符号）

| # | 检查什么 | 方法 | 判据 |
|---|---|---|---|
| 7 | 项目能编译 | 构建服务 | `build_id` + `status=success` |
| 8 | 没有 `undefined reference` | 看链接输出 | 无该错误 |
| 9 | 没有 `redefinition of template specialization` | 看编译输出 | 无该错误 |
| 10 | 生成的目标语言代码能编译 | `tsc` / `javac` / `kotlinc` / `cargo` | exit=0 |

**L2 通过 ≠ 可用。** 见 `RISK-013`：tsc 通过、运行不报错、数据错位。

### 2.3 L3 运行往返（数据正确性）

| # | 检查什么 | 方法 | 判据 |
|---|---|---|---|
| 11 | 标量类型往返 | 写→读→逐字段比对 | 全部相等 |
| 12 | 容器类型往返 | 同上 | 全部相等（**注意 RISK-013/014**） |
| 13 | 跨语言往返 | C++ 写 → 目标语言读 | 同上 |
| 14 | `INIT_StreamPunk()` 真的生效 | 不调用时是否报错 | 应报错（证明它有用） |

**这是唯一能证明"数据正确"的等级。**

### 2.4 L4 语义验证（场景覆盖）

| # | 检查什么 | 方法 |
|---|---|---|
| 15 | 边界值（0 / 负数 / 极大值） | 逐项测 |
| 16 | 空容器 / 单元素 / 多元素 | 逐项测 |
| 17 | optional 的空与有值 | 逐项测 |
| 18 | 字符串（空 / 中文 / 超长） | 逐项测 |

---

## 3. 每项检查的具体做法

### 3.1 检查 1–2：类型注册（L1）

```bash
# 找注册文件
grep -rln "Xt_CustomType" --include="*.hpp" --include="*.h"
```

然后**必须打开文件人工看**，而不是只看 grep 有无输出。

判据：
- 文件存在 → 通过
- 宏体非空（不是 `/* 空：未注册自定义类型 */`）→ 通过

**L1 到此为止。** "所有类型都注册了"需要 L2 编译验证——
未注册的类型在运行期反序列化时会抛 `SpTypeError`（见 `cpp-types.md`），
所以真正的判据是 L3 的往返测试能过。

### 3.2 检查 3：`TypeDesc` 手写特化（L1）

```bash
grep -rn "struct TypeDesc<" --include="*.hpp" --include="*.h"
```

**注意**：`StreamPunk.hpp:1672-1675` 的 `X_CustomTypeDesc` 宏**会自动生成**
`template<> struct TypeDesc<name>`。所以：

- grep 到的是**你的代码**里的特化 → 有问题（会编译报重复特化）
- grep 到的是**宏定义处**的 `template<> struct TypeDesc<name>` → 正常

**必须区分这两者。** 只看 grep 计数会得出错误结论。

判据：L2 编译无 `redefinition of template specialization` 才算真通过。

### 3.3 检查 4：`fromJsonStream` 桩（L1 + L2）

```bash
grep -rn "fromJsonStream" --include="*.cpp" --include="*.hpp"
```

- 只看到 `virtual ... fromJsonStream(...)` 声明 → **缺桩**
- 看到 `void sp::Base::fromJsonStream(JsonStreamReader&) {}` → 有桩

真正的判据是 L2：链接期是否有 `undefined reference to sp::Base::fromJsonStream`。

### 3.4 检查 5：`INIT_StreamPunk()`（L1 + L3）

```bash
grep -rn "INIT_StreamPunk" --include="*.cpp"
```

有调用 → L1 通过。

**但"调用了"不等于"在正确位置调用"。** 必须在任何注册/创建调用之前。
真正的判据是 L3：不调用时会失败，调用后能成功。

### 3.5 检查 6：未使用的头文件（L1，只能给线索）

```bash
grep -rn "StreamPunkJson.hpp\|StreamPunkSPOI\|StreamPunkSPOIShadow" --include="*.hpp" --include="*.cpp"
```

grep 只能列出**包含了哪些**，无法判断**是否使用**。

判据链：
1. L1：列出所有 StreamPunk 头引用
2. 人工核对：每个头是否对应实际用到的能力（见 `project-init.md` 第 5 节）
3. **不能仅凭 grep 就宣称"有未使用头文件"**

### 3.6 检查 7：客户端手写二进制解析（L1 有大量误报）

```bash
grep -rn "DataView\|getFloat64\|getInt32\|readUint32" client/src/
```

**这条路误报率很高**：

| grep 命中 | 实际含义 |
|---|---|
| `DataView` | 可能是**生成的代码**在内部使用（TS 运行时就用它） |
| `getUint32` | 同上 |
| `readU32` | 可能是生成代码的正常 API |

**必须区分「手写」与「生成」**。做法：

1. 看该文件是否由 `sp-gen` 生成（生成产物通常有头部注释标注）
2. 看该调用是否在 `runtimes/` 的 runtime 里（那是官方实现，不算手写）

**没有这两步判断，grep 结果不能作为结论。**

### 3.7 检查 8：`sp-gen` 集成（L1 + L2）

```bash
grep -rn "sp-gen" --include="*.md" --include="*.ps1" --include="*.sh" .
```

L1 只能证明"文档里提到了 sp-gen"。

真正的判据：
1. **L1**：生成的代码文件存在（`.ts` / `.java` / `.kt`）
2. **L2**：生成代码能编译（见第 2.2 节第 10 项）
3. **L3**：生成的代码能正确往返

**注意**：不要照抄旧文档的命令。`-t js` 不存在，
`py-meta` / `go-meta` / `rust-meta` 当前 BLOCKED。权威状态见 `generation-matrix.md`。

### 3.8 检查 9：运行时文件（L1 + L2）

```bash
# 客户端目录下是否有 runtime 副本
ls client/src/ | grep -E "stream-punk\.(ts|js|py|java|kt|rs)"
```

L1：文件在不在。
L2：能否与生成代码一起编译通过。

**注意**：`-t ts-meta` 与 `-t kotlin-meta` 的产物**已内嵌 runtime**，
不需要额外副本。判据是"产物能否单独编译"。

### 3.9 检查 10：项目结构（L1）

目录结构检查是纯存在性判断，L1 足够：

```
include/custom_type.hpp      （或 customData.hpp）
include/Data.hpp
src/main.cpp
```

---

## 4. 结论分类：四种状态，不许含糊

每个检查项必须落在这四类之一。**不允许"大概没问题"这类表述。**

| 分类 | 含义 | 允许的判据 |
|---|---|---|
| **`PASS`** | 已验证通过，且达到该检查要求的等级 | L1/L2/L3/L4 对应项 |
| **`FAIL`** | 已验证不通过 | 同上 |
| **`BLOCKED`** | 想验证但环境不允许 | 缺工具、缺依赖、权限不足 |
| **`UNKNOWN`** | 无法判定 | grep 有命中但无法区分手写/生成；未达到所需等级 |

### 4.1 什么时候必须标 `UNKNOWN`

| 情况 | 为什么是 UNKNOWN |
|---|---|
| grep 到 `DataView` 但分不清手写还是生成 | 需要看文件来源，L1 做不到 |
| 生成代码在但没编译过 | 只有 L1，没到 L2 |
| 编译过了但没跑过往返 | 只有 L2，没到 L3 |
| 只测了一部分场景 | 覆盖面不足，L4 不完整 |

### 4.2 什么时候必须标 `BLOCKED`

| 情况 | 原因 |
|---|---|
| 目标语言 `-t xxx-meta` 产 0 字节 | 生成器缺陷（RISK-005） |
| 生成代码有语法错误无法编译 | RISK-008 |
| SPOI 端到端执行 | RISK-009 线格式不对称 |
| 容器往返 | RISK-013（TS 静默错位）/ RISK-014（Python 抛异常） |

**`BLOCKED` 不是项目的错，是上游缺陷。** 但也不能记为 `PASS`。

### 4.3 四种状态的真实例子

| 检查项 | 状态 | 理由 |
|---|---|---|
| `custom_type.hpp` 存在 | `PASS` | L1 可确定 |
| 项目能编译 | `PASS` | L2 有 build_id + success |
| TS 标量往返 | `PASS` | L3 实测 16 字节精确还原 |
| TS 容器往返 | **`FAIL`** | L3 实测数据错位（RISK-013） |
| Python 容器写入 | **`FAIL`** | L3 实测抛 AttributeError（RISK-014） |
| 客户端无手写解析 | **`UNKNOWN`** | grep 到 DataView 但无法区分手写/生成 |
| Go 代码生成 | **`BLOCKED`** | 0 字节（RISK-005），无产物可验 |
| 全部边界值 | **`UNKNOWN`** | 未做 L4 覆盖 |

---

## 5. 快速搜索命令（仅供参考，不是结论）

下面这些命令**只能用来定位**，不能直接作为通过/失败的依据。

```bash
# 定位注册文件
grep -rln "Xt_CustomType" --include="*.hpp" --include="*.h"

# 定位可能的 TypeDesc 手写特化
grep -rn "struct TypeDesc<" --include="*.hpp" --include="*.h"

# 定位 fromJsonStream
grep -rn "fromJsonStream" --include="*.cpp" --include="*.hpp"

# 定位 INIT_StreamPunk
grep -rn "INIT_StreamPunk" --include="*.cpp"

# 列出 StreamPunk 头引用
grep -rn "StreamPunk" --include="*.hpp" --include="*.cpp" | grep "#include"

# 定位客户端可能的二进制解析
grep -rn "DataView\|getFloat64\|getInt32" --include="*.ts" --include="*.js" client/
```

**用法**：用这些命令**缩小范围**，然后打开文件人工判断，
或用 L2/L3 验证。

---

## 6. 检查报告模板

```markdown
# StreamPunk 项目合规检查报告

项目：<名称>
检查时间：<日期>
检查者：<谁>

## 检查结果

| # | 检查项 | 最低等级 | 实际等级 | 状态 | 证据 |
|---|---|---|---|---|---|
| 1 | custom_type.hpp 存在 | L1 | L1 | PASS | 路径 |
| 2 | Xt_CustomType 非空 | L1 | L1 | PASS | 宏体 |
| 3 | 无 TypeDesc 手写特化 | L2 | L2 | PASS | build_id |
| 4 | fromJsonStream 桩 | L2 | L2 | PASS | 链接无报错 |
| 5 | INIT_StreamPunk | L3 | L3 | PASS | 往返成功 |
| 6 | 无未使用头文件 | L1 | L1 | PASS | 人工核对 |
| 7 | 客户端无手写解析 | L1 | L1 | UNKNOWN | grep 命中无法区分 |
| 8 | sp-gen 集成 | L2 | L2 | PASS | tsc exit=0 |
| 9 | runtime 文件 | L2 | L2 | PASS | 编译通过 |
| 10 | 项目结构 | L1 | L1 | PASS | 目录 |
| 11 | 标量往返 | L3 | L3 | PASS | 16 字节精确 |
| 12 | 容器往返 | L3 | L3 | FAIL | RISK-013 错位 |
| 13 | 跨语言往返 | L3 | — | BLOCKED | RISK-009 |
| 14-18 | 边界场景 | L4 | — | UNKNOWN | 未覆盖 |

## 汇总

- PASS：8
- FAIL：1
- BLOCKED：1
- UNKNOWN：2

## 结论

**不可交付**。原因：
1. 容器往返失败（RISK-013，上游缺陷）
2. 跨语言链路 BLOCKED（RISK-009，上游缺陷）
3. 2 项 UNKNOWN 需补充验证

## 待办
- [ ] 容器往返：等 RISK-013 修复，或改用标量类型
- [ ] 客户端手写解析：人工核对 client/src/ 下每个文件的来源
- [ ] 边界场景：补 L4 测试
```

---

## 7. 常见错误

| 错误做法 | 为什么错 | 正确做法 |
|---|---|---|
| grep 到 `DataView` 就判"手写解析" | 生成代码内部也用 DataView | 先区分文件来源 |
| grep 无输出就判 PASS | 只能证明"没有该字符串"，不能证明"正确" | 补 L2/L3 |
| 编译通过就判全部 PASS | `RISK-013` 编译通过但数据错 | 必须跑 L3 |
| 把 `BLOCKED` 记为 `PASS` | 违背检查的意义 | 如实标 BLOCKED |
| 用"看起来没问题"下结论 | 无判据 | 必须落到四类之一 |
| 照抄旧文档的 `-t js` / `-t py-meta` | 命令无效或 BLOCKED | 查 `generation-matrix.md` |

---

## 8. 相关文档

| 需求 | 文档 |
|---|---|
| 全部 target 的权威状态 | `generation-matrix.md` |
| 初始化流程与红线 | `project-init.md` |
| 类型定义检查要点 | `cpp-types.md` |
| 各语言具体限制 | `typescript.md` / `python.md` / `go.md` / `java.md` / `kotlin.md` / `rust.md` / `javascript.md` |
| 缺陷登记 | `residual-risks.json`（见 ARTIFACT_ROOT） |
