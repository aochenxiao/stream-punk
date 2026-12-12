# SPOI Shadow：增量更新

在服务端跟踪对象的字段变更，只把**变了的字段**编码成 SPOI 指令发出去。

> 依据：`include/stream-punk/StreamPunkSPOIShadow.hpp`（9990 B）+
> `test/test_spoi_shadow.cpp`（34572 B，54 个用例）+ `examples/06-shadow-delta/`。
> 本文每条行为描述都能追到这两处之一。

---

## 1. 一句话区分：增量操作 vs 全量赋值

**这是本节最重要的一条。**

| 你写的代码 | 生成的指令 | 语义 |
|---|---|---|
| `shadow.hp = 100;` | `e_set` (0x04) | **全量覆盖**该字段 |
| `shadow.numbers.append(7);` | `e_append` (0x06) | **增量追加**一个元素 |
| `shadow.numbers.remove(2);` | `e_remove` (0x07) | **增量删除**索引 2 |
| `shadow.opt = std::nullopt;` | `e_reset` (0x0A) | 清空 optional |
| `shadow.ptr = nullptr;` | `e_setnull` (0x0B) | 指针置空 |

依据：`StreamPunkSPOIShadow.hpp:47-85`（赋值走 `e_set`/`e_reset` 分支）、
`:88-186`（容器与字符串的增量方法）。

**关键推论**：`shadow.field = someVector;` 是**整体替换**，不是增量。
想表达"追加一个元素"必须用 `.append()`，不能用赋值。
这是最容易写错的地方——语法上两者都合法，语义完全不同。

---

## 2. 数据结构

```cpp
template<typename FieldType>
struct SPOIShadowField {
    std::vector<SpoiInstruction>& _buf;   // 共享指令缓冲区
    std::vector<u32>              _path;  // 从根到该字段的路径
};
```

（`StreamPunkSPOIShadow.hpp:42-45`）

三个要点：

1. **`_buf` 是引用**——所有 Shadow 字段共享同一个指令缓冲区。
   一个对象上改十个字段，十条指令都进同一个 `vector`，无需手动合并。
2. **`_path` 是成员索引序列**——从根对象走到这个字段的路径。
   嵌套字段的 path 会更长。
3. **写操作立即入缓冲区**——`operator=` 内部就 `push_back` 了。
   没有"提交"概念，改了就进去了。

---

## 3. 标量字段：赋值即全量覆盖

```cpp
// 伪代码，不可直接执行
shadow.hp = 100;
```

展开的行为（`:70-84`）：

```
取 FieldType = decltype(hp)
序列化 val 到字节
构造 SpoiInstruction {
    op       = e_set          // 0x04
    path     = _path
    typeDesc = makeTypeDesc<FieldType>()
    operand  = 序列化后的字节
}
push_back 到 _buf
```

### optional 字段的特殊处理（`:48-69`）

| 赋值 | 生成的指令 |
|---|---|
| `shadow.opt = 42;` | `e_set`，operand 是**内部值的序列化，不含 has_value 标志** |
| `shadow.opt = std::nullopt;` | `e_reset` |

代码注释明确说明了原因（`:50`）：
"序列化内部值（不含 has_value 标志），与 Executor 的解包逻辑一致"。

如果这里写成"序列化整个 optional 对象"，接收方解包时会多读一个标志字节导致错位。
**这个细节是正确性的关键**，不要自己手写这套逻辑。

---

## 4. 容器字段：四个增量方法

仅当 `FieldType` 有 `value_type` 且不是 `std::string` 时可用
（`:89` 的 `requires` 约束）。

| 方法 | 源码行 | 生成指令 | 参数 |
|---|---|---|---|
| `append(elem)` | 90 | `e_append` | 要追加的元素 |
| `remove(idx)` | 106 | `e_remove` | 元素索引 |

```cpp
// 伪代码，不可直接执行
shadow.numbers.append(7);      // 末尾加一个 7
shadow.numbers.remove(2);      // 删索引 2
```

`remove` 之后索引会重排，连续删除要注意顺序。

---

## 5. 字符串字段：子串级操作

`std::string` 走独立的一套方法（`:136-186`），支持**子串级**增量：

| 方法 | 源码行 | 作用 |
|---|---|---|
| `append(chunk)` | 136 | 末尾追加子串 |
| `insert(pos, chunk)` | 145 | 在 pos 处插入 |
| `erase(pos, len=1)` | 155 | 从 pos 起删除 len 个字符 |
| `replace(pos, len, chunk)` | 165 | 替换 |
| `move(fromPos, len, toPos)` | 175 | 移动片段 |

依据 `e_move` 的定义注释（`StreamPunkSPOI.hpp:79`）：
"移动片段（当前支持 std::string 子串搬移）"。

**这是 SPOI 相比"整字段替换"的核心优势场景**：
一个 10KB 的字符串改一个字符，只需发几个字节的位置与内容，
而不是重发整段字符串。

---

## 6. 数值字段：专用类型

```cpp
template<typename FieldType>
struct SPOIShadowNumField : SPOIShadowField<FieldType> { ... };
```

（`:187-210`）

数值字段继承普通字段并增加数值语义（对应 `e_add` 增量加法）。
具体可用方法见该结构体定义；**不要假设它支持所有算术操作**，以源码为准。

---

## 7. 完整用法骨架

```
【伪代码，不可直接执行】

// 1. 准备指令缓冲区
std::vector<SpoiInstruction> buf;

// 2. 把对象包装成 Shadow 根
auto shadow = sp::shadow(obj, buf);

// 3. 改字段 —— 改什么就生成什么指令
shadow.hp = 100;                  // e_set
shadow.numbers.append(7);         // e_append
shadow.name.append("_v2");        // 字符串子串追加

// 4. buf 里现在是指令序列，可以序列化发出去
```

**注意**：`sp::shadow(...)` 的确切签名以 `StreamPunkSPOIShadow.hpp:211-230`
的 `SPOIRoot` 定义为准。上面是结构示意。

### 7.1 前置条件：必须先用 `UseSPOIShadow` 注册类型

`sp::shadow(obj, buf)` 能工作，前提是该类型已经加了 `UseSPOIShadow` 宏。
这个宏为类型生成 `SPOIShadowField<T>` 与 `SPOIRoot<T>` 所需的特化；
**不加就编译不过**（找不到对应模板特化）。

```cpp
#include <stream-punk/StreamPunkSPOIShadow.hpp>
#include <stream-punk/StreamPunk.hpp>

#define Xt_Player(X__) \
X__(std::string, name, "") \
X__(i32, hp, 100)

namespace sp {
struct Player : Base {
    std::string name;
    i32 hp = 100;
    UseData(Player);
    UseSPOIShadow(Player);      // ← 必需，否则 sp::shadow 不可用
};
}
#define Xt_CustomType(X__) X__(sp::Player, Player)
```

宏定义在 `StreamPunkSPOIShadow.hpp:219-224`：

```cpp
#define UseSPOIShadow(TypeName__, Xt__) \
    ...  // 生成 SPOIShadowField<TypeName__> 与 SPOIRoot 相关特化
```

**三个要点**：

1. `UseSPOIShadow` 放在 `UseData` **之后**（它依赖 `UseData` 已生成的成员信息）
2. 只需在**被增量的那一侧**注册；纯读方不需要
3. 不用增量更新就别加——它会生成额外特化，增加编译时间。

### 7.2 同理：C++ 端查询需要 `UseSPOI`

如果要在 C++ 里写 `sp::query(obj, os) | sp::filter(...)`，
类型必须先加 `UseSPOI`（`StreamPunkSPOIRange.hpp:563-577`），它生成
`QueryProxy` 与 `QueryRoot` 特化。不加则 `sp::query` 找不到适配。

完整的能力-宏对照见 `cpp-types.md`「能力选择」一节。

---

## 8. 行为依据：54 个测试用例

`test/test_spoi_shadow.cpp` 是行为规格的权威来源。按主题分组：

### 8.1 Shadow 基础（用例 1-30）

| 分组 | 用例号 | 覆盖内容 |
|---|---|---|
| 基本赋值与回放 | 1-8 | 单字段赋值、指令入流、Executor 应用、多字段、复合赋值、string 字段、往返 |
| 嵌套结构体 | 9, 10, 16, 17, 30 | 整体赋值、Executor 往返、路径验证、复合赋值 |
| 容器操作 | 11, 12, 20, 23, 24, 28 | append/remove、交错操作、空 vector、清空再填充、单元素擦除 |
| optional | 13 | set 与 reset |
| 压力测试 | 14, 19, 22, 29 | 50 次连续修改、100 次 append、容器操作、200 次交错 |
| 会话与边界 | 25, 26 | 两次连续会话、空流无操作 |

### 8.2 Executor 侧（用例 31-54，24 个）

这部分验证**接收端**的每种操作，覆盖容器类型：

| 操作 | 用例号 | 覆盖容器 |
|---|---|---|
| Insert | 31, 32 | vector（中间/开头） |
| Replace | 33 | vector |
| Add | 34, 35, 36 | 算术类型（正/负 delta）、string |
| Append | 37-41 | deque / list / forward_list / set / unordered_set |
| Remove | 42-50 | deque（索引/pop_back）、list、forward_list（索引/pop_front）、set / unordered_set（按值）、map / unordered_map（按 key） |
| Reset | 51-53 | optional / shared_ptr / unique_ptr |
| SetNull | 54 | shared_ptr |

**这 24 个用例是"哪些容器支持哪个操作"的直接依据。**
比读源码更可靠——源码有 `if constexpr` 分支，测试是实际跑通的路径。

---

## 9. 与 Executor 的配合

Shadow 生成指令 → Executor 应用指令。这条链路在**同进程内是通的**：

```cpp
// 伪代码，不可直接执行
// 发送端
std::vector<SpoiInstruction> buf;
auto shadow = sp::shadow(a, buf);
shadow.hp = 100;

// 接收端（同进程）
sp::SpoiExecutor exec(b);
for (auto& inst : buf) exec.apply(inst);
// b.hp == 100
```

测试用例 1/3/8/10/15/18/20/25/27 都是这类"Shadow → Executor 往返"验证，
**全部通过**。

### 但跨语言仍然不通

`RISK-009`：脚本侧 builder 用 u32 写路径段长度、executor 用 varint 读，
同语言内也不一致。所以：

| 场景 | 状态 |
|---|---|
| C++ Shadow → C++ Executor（同进程） | **可用**（54 个用例覆盖） |
| C++ Shadow → JS/TS/Python Executor | **不通**（线格式不对称） |
| 脚本 Shadow → 任何 Executor | **不通** |

**这是 SPOI 里唯一已实测可用的完整链路**，因为它不跨序列化边界。

---

## 10. `examples/06-shadow-delta`（完整可跑示例）

| 文件 | 大小 |
|---|---|
| `CMakeLists.txt` | 363 B |
| `main.cpp` | 2655 B |

这是官方提供的端到端示例，比本文的骨架更完整。
建议先读它再动手。

注意：该示例受 `BUILD_EXAMPLES` 门控，而编译服务的固定 configure 里
是 `-DBUILD_EXAMPLES=OFF`，所以**无法通过编译服务构建**。
要看它的行为，读 `main.cpp` + 上面的 54 个测试用例。

---

## 11. 常见错误

| 症状 | 原因 |
|---|---|
| 接收端值不对但还是"成功"了 | 用了 `shadow.vec = newVec`（全量覆盖）而非 `.append()`（增量） |
| optional 字段接收端错位 | 手写了 optional 序列化（多写了 has_value 标志）。必须让 Shadow 自己做 |
| `append` 编译报错 | 字段类型没有 `value_type`（不是容器），或字段是 `std::string`（走字符串专用方法） |
| 删了元素后索引错乱 | 连续 `remove` 未考虑索引重排 |
| 指令缓冲区为空 | 只读了字段没写；Shadow 只记录**写**操作 |

---

## 12. 与其他分册的关系

| 需求 | 文档 |
|---|---|
| 协议、操作码全表、Builder/Executor/Accessor | `spoi-core.md` |
| 查询侧（读） | `spoi-query.md` |
| 跨语言链路限制 | `spoi-cross-language.md` |
| 类型定义（Shadow 字段来自类型的成员表） | `cpp-types.md` |
