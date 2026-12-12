# SPOI 查询

用 Pipe 或 Builder 两种风格描述查询，最终发到对端执行。

> 本文只讲**查询侧**（构造与发送）。协议与执行角色见 `spoi-core.md`，
> 增量更新见 `spoi-shadow.md`。

---

## 1. 三个前提（先确认，否则写了也跑不通）

| 前提 | 说明 |
|---|---|
| **头文件** | 查询 API 在 `StreamPunkSPOIRange.hpp`（Pipe）或 `StreamPunkSPOIBuilder.hpp`（Builder）。**单独包含 `StreamPunkSPOI.hpp` 没有查询 API** |
| **类型要有 SPOI 支持** | 类型需按 `cpp-types.md` 正常注册（`UseData` + `Xt_CustomType`） |
| **查询要有一个输出流** | `sp::query(obj, os)` 的第二参是 `std::ostream&`，查询结果写入这里 |

第一条是最容易踩的：`StreamPunkSPOI.hpp` 里只有 `SpoiOp` 枚举和
`SpoiInstruction` / `SpoiStream` / `SpoiResult` 三个数据结构，
**没有任何 `.where()` / `.take()` 之类的查询方法**。

---

## 2. 入口：`sp::query`

两种风格共用一个入口：

```cpp
#include <stream-punk/StreamPunkSPOIBuilder.hpp>   // 连带引入 SPOIRange
#include <sstream>

std::ostringstream os;
auto q = sp::query(players, os);   // players 是你的容器/对象，os 接收结果
```

签名（`StreamPunkSPOIRange.hpp:155-158`）：

```cpp
template<typename T>
QueryRoot<T> query(T& ref, std::ostream& os);
```

`QueryRoot` 持有 `T&` 与 `ostream&`（`:148-153`），它本身不做任何事，
只是把两样东西绑在一起供后续适配器使用。

---

## 3. Builder 风格

面向对象写法，链式调用，末尾 `.send()` 或聚合终操作触发执行。

```cpp
#include <stream-punk/StreamPunkSPOIBuilder.hpp>

sp::builder(players, os)
    .where([](auto& p) { return p.hp < 50; })
    .select([](auto& p) { return std::tie(p.name, p.hp); })
    .take(10)
    .send();
```

### 全部 15 个方法（`StreamPunkSPOIBuilder.hpp`）

| 方法 | 源码行 | 作用 | 是否触发执行 |
|---|---|---|---|
| `where(pred)` | 46 | 条件筛选 | 否 |
| `select(proj)` | 57 | 字段投影（单字段或 `std::tie` 多字段） | 否 |
| `sort(keyFn, ascending=true)` | 67 | 按 key 排序 | 否 |
| `reverse()` | 75 | 反转 | 否 |
| `take(n)` | 83 | 取前 n 个 | 否 |
| `drop(n)` | 89 | 跳过前 n 个 | 否 |
| `distinct()` | 97 | 去重 | 否 |
| `keys()` | 105 | 取 map 的 keys | 否 |
| `values()` | 111 | 取 map 的 values | 否 |
| `join(memberFn)` | 119 | 展平嵌套容器 | 否 |
| `enumerate(start=0)` | 127 | 带索引枚举 | 否 |
| `chunk(size)` | 133 | 按 size 分块 | 否 |
| `slide(size)` | 139 | 滑动窗口 | 否 |
| `stride(step)` | 145 | 按步长取样 | 否 |
| `adjacent()` | 152 | 相邻元素对 | 否 |

**关键行为**（`StreamPunkSPOIBuilder.hpp:21-24` 的原话）：

- 每个方法返回**新的 Builder（按值）**，所以链式调用是安全的；
- `where` / `select` / `sort` 等中间操作**不触发 send**，必须显式 `.send()`
  或调用聚合终操作（`count` / `any` / `all` / `find`）；
- Builder 是对 Pipe 适配器的**薄封装**，不引入额外开销。

漏写 `.send()` 是静默失败：查询构造好了但一个字节都没发出去。

---

## 4. Pipe 风格

用 `|` 串联适配器，末尾同样是 `sp::send`。

```cpp
#include <stream-punk/StreamPunkSPOIRange.hpp>

sp::query(players, os)
    | sp::filter([](auto& p) { return p.hp < 50; })
    | sp::transform([](auto& p) { return std::tie(p.name, p.hp); })
    | sp::take(10)
    | sp::send();
```

### 19 个适配器（`StreamPunkSPOIRange.hpp`）

每个适配器由一对结构体组成：`XxxAdaptor`（持有参数、`apply()` 执行）
与 `XxxFn`（可调用对象，`operator()` 返回对应的 Adaptor）。

| 适配器 | 源码行 | 作用 |
|---|---|---|
| `filter` | 176 / 189 | 条件筛选 |
| `transform` | 199 / 216 | 字段投影 |
| `take` | 225 / 237 | 取前 n 个 |
| `drop` | 243 / 255 | 跳过前 n 个 |
| `sort` | 262 / 283 | 排序（`desc()` 降序） |
| `reverse` | 290 | 反转 |
| `count` | 300 | 计数（聚合终操作） |
| `any` | 312 / 326 | 存在性检查（聚合终操作） |
| `all` | 334 / 348 | 全量检查（聚合终操作） |
| `find` | 356 / 372 | 查找第一个匹配（聚合终操作） |
| `distinct` | — | 去重 |
| `keys` | — | map keys |
| `values` | — | map values |
| `join` | — | 展平嵌套容器 |
| `enumerate` | — | 带索引枚举 |
| `chunk` | — | 分块 |
| `slide` | — | 滑动窗口 |
| `stride` | — | 步长取样 |
| `adjacent` | — | 相邻元素 |

`sp::send` 定义在 `:526-533`（`SendFn` / `inline constexpr SendFn send`）。

**两种风格等价。** Builder 的 `where` 就是 `sp::filter`，
`select` 就是 `sp::transform`（见 `StreamPunkSPOIBuilder.hpp:47` / `:58` 的实现）。

---

## 5. 聚合终操作会自己执行

`count` / `any` / `all` / `find` 属于聚合操作，**不需要再调 `.send()`**。

```cpp
// 聚合终操作：直接拿结果
auto n = sp::query(players, os) | sp::count();
auto has = sp::query(players, os) | sp::any([](auto& p) { return p.hp == 0; });
```

依据：`StreamPunkSPOI.hpp:261-263` 的 `isTerminalOp` 把
`e_exec` 与所有聚合操作视为终态操作。

---

## 6. 字段投影的两种写法

`select` / `transform` 的返回类型决定投影形态：

```cpp
// 单字段：返回裸值
.select([](auto& p) { return p.name; })

// 多字段：用 std::tie 打包
.select([](auto& p) { return std::tie(p.name, p.hp); })
```

依据：`StreamPunkSPOIBuilder.hpp:54-55` 的注释，以及
`StreamPunkSPOIRange.hpp:166-170` 的两个 `extractSelectIndices` 重载
（一个吃 `std::tuple`，一个吃单个 `QueryField`）。

---

## 7. 构建与执行的角色划分

```
你的代码（Builder 或 Pipe）
    ↓  构造出 SPOIRange / 指令序列
sp::send()
    ↓  写入 ostream（SPOI 字节流）
    ↓  传输（网络 / 同进程）
对端 Executor 或 Accessor
    ↓  解析并就地执行
结果
```

**查询侧只负责"描述 + 序列化"**，不负责执行。执行在对端，见 `spoi-core.md` 第 3 节。

这一点决定了：你可以只用查询侧生成字节流，而不在本进程执行它。

### 7.1 客户端侧：各语言的 Builder 类

C++ 侧的 `sp::query` 只在本进程用。**非 C++ 客户端**用 `sp-gen -t spoi-<lang>`
生成的 Builder 类，类名与方法集因语言而异：

| 语言 | 查询 Builder | 更新 Builder | 生成目标 |
|---|---|---|---|
| C++ | `sp::query()` / `SPOIQueryBuilder` | — | 无需生成 |
| Go | `SpoiQuery` | `SpoiUpdate` | `spoi-go` |
| TypeScript | `SpoiQuery` | `SpoiUpdate` | `spoi-ts` |
| JavaScript | `SpoiQuery` | `SpoiUpdate` | `spoi-js` |
| Python | `SpoiQuery` | `SpoiUpdate` | `spoi-py` |
| Java | `SpoiQuery` | `SpoiUpdate` | `spoi-java` |
| Kotlin | `SpoiQuery` | `SpoiUpdate` | `spoi-kotlin` |
| Rust | `SpoiQuery` | `SpoiUpdate` | `spoi-rust` |

**这 7 个 `spoi-*` 目标的当前状态**（完整依据见 `generation-matrix.md`）：
`spoi-go` / `spoi-ts` / `spoi-js` / `spoi-py` / `spoi-java` / `spoi-kotlin` / `spoi-rust`
的**生成**均为 `VERIFIED`（能产出代码）。

但它们的**执行端**分两类：

| 目标 | 状态 | 说明 |
|---|---|---|
| `spoi-<lang>-exec` | `NOT SUPPORTED`（动态语言外的 Kotlin/Rust/Go）或 `VERIFIED` | 仅 py/ts/js 有 exec；Go/Rust/Kotlin/Java 用 accessor |
| `spoi-<lang>-accessor` | `VERIFIED` | 作为被查询方，全部 7 语言可用 |

**关键**：生成 `VERIFIED` 不等于链路可用——见下方 RISK-009。

**Go 端的实际定义**见 `runtimes/go/spoi_builder.go`：

- `SpoiQuery` — `:247` 起，构造函数 `NewSpoiQuery()`
- `SpoiUpdate` — `:159` 起，构造函数 `NewSpoiUpdate()`

### 7.2 比较运算符常量（Go）

`runtimes/go/spoi_builder.go:52` 起定义了 6 个 `uint8` 常量：

| 常量 | 值 | 含义 |
|---|---|---|
| `CmpEQ` | 0 | `==` |
| `CmpNE` | 1 | `!=` |
| `CmpLT` | 2 | `<` |
| `CmpGT` | 3 | `>` |
| `CmpLE` | 4 | `<=` |
| `CmpGE` | 5 | `>=` |

其他语言用各自的命名习惯（如 Rust 用 `CmpOp::Eq` 风格、Python 用
`filter_str` 这类便捷函数），**不要照 Go 的名字套用**——以该语言生成的
`spoi_builder` 文件为准。

### 7.3 Go 端的两个 Builder 方法集

`SpoiQuery` 的常用方法：

| 方法 | 说明 |
|---|---|
| `Filter(field, cmpOp, value)` | 条件筛选 |
| `Select(fields ...uint32)` | 字段投影 |
| `Sort(field, ascending)` | 排序 |
| `Take(count)` / `Drop(count)` | 取前 N / 跳过前 N |
| `Distinct()` | 去重 |
| `Count()` | 计数 |
| `Any/All/Find(field, cmpOp, value)` | 聚合查询 |
| `Build()` | 生成 SPOI 指令字节流 `[]byte` |

`SpoiUpdate` 的常用方法（写操作侧）：

| 方法 | 说明 |
|---|---|
| `SetStr(field, value)` | 设置字符串字段 |
| `SetBool/SetU32/SetF64(...)` | 设置各标量字段 |
| `AddI32(field, delta)` | 数值增量 |
| `Erase(field)` | 删除字段 |
| `Build()` | 生成更新指令 `[]byte` |

> ⚠️ **注意 RISK-009**：这些 Builder 产出的字节流**当前无法被任何 Executor 解析**
> （builder 写 u32 段长度，executor 按 varint 读）。见第 8 节与 `spoi-core.md`。
> 长度 < 128 字节时两者恰好一致，所以小例子看起来能跑通——**不要据此认为链路可用**。

---

## 8. 当前限制

| 限制 | 影响 | 状态 |
|---|---|---|
| 端到端 builder→executor 不通 | 生成的字节流无法被同语言 executor 解析 | RISK-009（线格式不对称） |
| `StreamPunkSPOIRange.hpp` 缺 `#include <cstring>` | 直接包含会报编译错误 | 需先 `#include <cstring>` |

第一条意味着：**查询 API 本身可用（能构造、能序列化），
但"发给对端让它执行"这条链路当前不通。**
如果你只在 C++ 内部用查询（比如配合自写的消费端），不受影响。

第二条的变通：

```cpp
#include <cstring>                                  // 必须先包含
#include <stream-punk/StreamPunkSPOIRange.hpp>
```

---

## 9. 最小可跑示例

```cpp
#include <cstring>                                  // 规避 SPOIRange 的缺失 include
#include <stream-punk/StreamPunkSPOIBuilder.hpp>

#include <sstream>
#include <vector>

struct Player {                       // 简化示意，真实类型见 cpp-types.md
    std::string name;
    int hp = 0;
};

void buildQuery(std::vector<Player>& players, std::ostream& out) {
    sp::builder(players, out)
        .where([](auto& p) { return p.hp < 50; })
        .select([](auto& p) { return std::tie(p.name, p.hp); })
        .take(10)
        .send();                      // 漏这句就什么都没发
}

int main() {
    std::vector<Player> players{{"a", 100}, {"b", 10}};
    std::ostringstream os;
    buildQuery(players, os);
    // os.str() 现在是 SPOI 字节流
}
```

> 上面是**查询构造**的示意，`Player` 未按 `cpp-types.md` 完整注册。
> 真实工程请先按那份文档定义类型，否则投影拿不到字段索引。

---

## 10. 常见错误

| 症状 | 原因 |
|---|---|
| 编译报"没有 member named 'where'" | 只包含了 `StreamPunkSPOI.hpp`，没包含 SPOIBuilder.hpp |
| 查询构造了但没输出 | 漏了 `.send()`（中间操作不自动发） |
| 编译报 `memcpy` 未声明 | 未在 SPOIRange 之前 `#include <cstring>` |
| `select` 返回多字段时结果不对 | 多字段必须用 `std::tie` 打包，不能返回 `std::vector` |
| 字节流发出去对端解析失败 | RISK-009，当前链路不通，不是你的用法错 |

---

## 11. 相关文档

| 需求 | 文档 |
|---|---|
| 协议、Builder/Executor/Accessor 角色 | `spoi-core.md` |
| 增量更新（Shadow） | `spoi-shadow.md` |
| 跨语言对接 | `spoi-cross-language.md` |
| 类型必须先怎么定义 | `cpp-types.md` |
