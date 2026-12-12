# C++ 类型定义

定义自己的数据类型并注册到 StreamPunk 类型系统。

> 状态：本文件中的每一条约束都标注了来源（源码位置或测试结果）。
> 未标注来源的说法不要当结论用。

---

## 红线（违反任一条 = 项目不合格）

| # | 红线 | 依据 |
|---|---|---|
| 1 | 类型必须在 `namespace sp` 内定义，且 `Xt_CustomType` 第一参写**类型名**（如 `sp::Player`），不是字面量 | `StreamPunk.hpp:261` 展开为 `using Type = struct oldName`，第一参参与该展开 |
| 2 | 工程须**自备** `custom_type.hpp`（提供 `Xt_CustomType`），它被 `StreamPunk.hpp:166` 无条件 `#include` | `StreamPunk.hpp:166`；该文件**不在** `include/` 内 |
| 3 | 须提供 `void sp::Base::fromJsonStream(JsonStreamReader&) {}` 桩，否则**链接失败** | `StreamPunk.hpp:453` 只有纯虚声明而无定义 |
| 4 | 不要手写 `TypeDesc<T>` 特化 | `StreamPunk.hpp:1672-1675` 已为每个注册类型生成 `template<> struct TypeDesc<name>`；再写一次是**重复显式特化**，C++ 规定为编译错误 |

### 关于红线 1 的常见误解

`Xt_CustomType` **不是**用来"给类型起个字符串别名"的。它的第一参必须能出现在
`using Type = struct <第一参>` 这个展开里，所以只能是类型名。

```
X__(sp::Player, Player)
     ↑ 类型名        ↑ 生成的 _className（供运行时按名查找）
```

### 关于红线 3 的完整说明

`Base` 的生命周期方法里 `fromJsonStream` 是纯虚函数（`StreamPunk.hpp:453`），
但库里没有给它提供默认实现。**即使你只做二进制序列化、完全不碰 JSON**，
链接器仍会因 vtable 需要该符号而报 `undefined reference to sp::Base::fromJsonStream`。

最小桩（放在你的 `.cpp` 里，只需一次）：

```cpp
void sp::Base::fromJsonStream(JsonStreamReader&) {}
```

---

## 完整最小示例

下面这份代码可以编译运行，是 E1B 验证过的形态。

### 文件 1：`custom_type.hpp`（工程自备）

```cpp
#pragma once
// 这个文件有两个身份，必须分清：
//   1. 工程自备的注册头 —— 被 StreamPunk.hpp:166 无条件包含；
//   2. 类型的前向声明 —— 让 Xt_CustomType 里的类型名可见。
// 它必须在 #include <stream-punk/StreamPunk.hpp> 之前生效。

#include <cstdint>
#include <string>

namespace sp {
struct Pos;
struct Player;
}  // namespace sp

#undef Xt_CustomType
#define Xt_CustomType(X__) \
    X__(sp::Pos, Pos) \
    X__(sp::Player, Player)
```

### 文件 2：`main.cpp`

```cpp
// 顺序很重要：先 custom_type.hpp，再 StreamPunk.hpp
#include "custom_type.hpp"
#include <stream-punk/StreamPunk.hpp>

#include <cstdint>
#include <string>

// 必须提供的桩（红线 3）
void sp::Base::fromJsonStream(JsonStreamReader&) {}

// 成员表：宏名必须与 Xt_CustomType 里登记的类型名对应
#define Xt_Pos(X__) \
    X__(std::int32_t, x, 0) \
    X__(std::int32_t, y, 0)

#define Xt_Player(X__) \
    X__(std::int32_t, id, 0) \
    X__(std::string, name, std::string{}) \
    X__(Pos, pos, Pos{})

namespace sp {

struct Pos {
    std::int32_t x = 0;
    std::int32_t y = 0;
    UseData(Pos);
};

struct Player {
    std::int32_t id = 0;
    std::string name;
    Pos pos;
    UseData(Player);
};

}  // namespace sp

int main() {
    INIT_StreamPunk();   // 见下文「初始化」
    // ... 序列化读写
}
```

### include 的最小集合（对应 AC2）

上面示例只 `#include` 了实际用到的：

| 头文件 | 为什么需要 |
|---|---|
| `"custom_type.hpp"` | 提供 `Xt_CustomType` 与类型前向声明（红线 2） |
| `<stream-punk/StreamPunk.hpp>` | `UseData` / `INIT_StreamPunk` / `Base` |
| `<cstdint>`、`<string>` | 示例成员的类型 |

**不要**为了"以防万一"而包含 JSON / ORM / SPOI 的头——它们各自有前置条件，
且会拖慢编译。用到再加：

| 能力 | 追加头文件 |
|---|---|
| JSON | `<stream-punk/StreamPunkJson.hpp>` |
| SPOI 查询 | `<stream-punk/StreamPunkSPOI.hpp>` |
| SPOI Shadow 增量 | `<stream-punk/StreamPunkSPOIShadow.hpp>` |
| ORM | 需要额外安装 SOCI，见 `project-check.md` |

---

## 初始化：`INIT_StreamPunk()` 必做

```cpp
INIT_StreamPunk();   // 必须在任何注册/创建调用之前
```

**这是静默失败点**：不调用它不会编译报错，但运行期查类型表会失败。
由 `test/test_explicit_type_id.cpp` 的用例 1/2/6 证实——该测试 85 项检查全部通过，
其前置就是正确调用了 `INIT_StreamPunk()`。

---

## 未注册类型的行为

如果反序列化时遇到未注册的 `typeID`：

**会抛 `SpTypeError`**，异常消息含该 `typeID` 与排查提示。

```
该 typeID 未注册创建函数：请确认类型已在 Xt_CustomType 或显式 ID 通道注册
```

- 依据：`StreamPunk.hpp:989-1001`；`test/test_explicit_type_id.cpp` 用例 3 明确验证
  「未注册 typeId 报明确错误」——抛 `SpTypeError`，**不崩溃、不越界**。
- 若你没有 `catch`，异常会向上传播并终止进程；但库本身不产生未定义行为。

**不要**以为这是"崩溃"——它是有明确消息的异常，可以捕获处理。

---

## 两条注册通道

| 通道 | 用途 | 特点 |
|---|---|---|
| `Xt_CustomType`（编译期枚举） | 常规类型注册 | typeID 由枚举顺序决定，类型名参与 `using` 展开 |
| 显式 ID 注册（运行期） | 需要固定/非连续 ID、或类型改名后旧数据仍可读 | typeID 自己指定（如 1001/1005/2000），与注册顺序无关 |

两条通道可并存。`test/test_explicit_type_id.cpp` 的用例 6 专门验证
「兼容回归：`Xt_CustomType` 枚举通道」在引入显式 ID 后行为不变。

显式 ID 通道的能力（同测试用例 1/2/4/5）：

- 非连续 ID 注册与按 typeId 创建；
- 注册顺序无关；
- 基类指针多态路由（`Base*` → 派生类），typeID/className/字段全部正确；
- 类型改名（className 变）不影响 typeId，旧字节仍可加载。

---

## 能力选择：只加你实际使用的

`UseData` 只是基础。StreamPunk 提供 5 种可叠加能力，**不需要全部启用**——
每种能力都要额外加一个宏和/或一个头文件，加了不用就是死代码。

| 你需要什么？ | 要加的宏 | 要 include 的头文件 | 要生成的 sp-gen 目标 |
|---|---|---|---|
| 二进制序列化 | `UseData` | `StreamPunk.hpp` | `sp-gen -t <lang>` |
| JSON 解析/生成 | `UseDataJson` + `REGISTER_JSON_TYPE` | `StreamPunkJson.hpp` | 同上（含在数据类型中） |
| ORM 建表 | `UseDataOrm` | `StreamPunkOrmMeta.hpp` | 同上 |
| C++ 端 SPOI 查询（`sp::query()`） | `UseSPOI` | `StreamPunkSPOIRange.hpp` | — |
| C++ 端 SPOI Shadow 增量（`sp::spoi()`） | `UseSPOIShadow` | `StreamPunkSPOIShadow.hpp` | — |
| 客户端跨语言 SPOI 查询 | — | — | `sp-gen -t spoi-<lang>` |
| 客户端作为 SPOI 被查询方 | — | — | `sp-gen -t spoi-<lang>-exec` |

### 源码依据

| 宏 | 定义位置 |
|---|---|
| `UseDataJson` / `REGISTER_JSON_TYPE` | `StreamPunkJson.hpp:681` |
| `UseDataOrm` | `StreamPunkOrmMeta.hpp:102`、`StreamPunkOrmGen.hpp:12` |
| `UseSPOI` | `StreamPunkSPOIRange.hpp:563-577` |
| `UseSPOIShadow` | `StreamPunkSPOIShadow.hpp:219-224` |

### 决策原则：只加你会在代码中实际调用的

- 不会写 `sp::query(players)` → 不要加 `UseSPOI`
- 不会写 `sp::spoi(obj, stream)` → 不要加 `UseSPOIShadow`
- 不会在客户端 `import { SpoiQuery } from './spoi_builder'` → 不要生成 `spoi-*` 目标
- 增量粒度是"整个对象"（新增一个对象就序列化整个对象发送）→ 普通二进制序列化就够，
  不需要 SPOI

> **反例**：白板应用只需"每次新增一笔画就序列化这个 `Stroke` 对象发送"，
> 这是对象级增量，不需要 SPOI。加了 `UseSPOI` + `UseSPOIShadow` + 生成 `spoi-*`
> 只会产生未使用的死代码。

### 一个完整的多能力类型

```cpp
#include <stream-punk/StreamPunk.hpp>
#include <stream-punk/StreamPunkJson.hpp>        // UseDataJson + REGISTER_JSON_TYPE
#include <stream-punk/StreamPunkSPOIRange.hpp>   // UseSPOI

#define Xt_Player(X__) \
X__(std::string, name, "") \
X__(i32, level, 1)

namespace sp {
struct Player : Base {
    std::string name;
    i32 level = 1;
    UseData(Player);
    UseDataJson(Player);        // 只在需要 JSON 时加
    // UseDataOrm(Player);      // 只在需要 ORM 时加
    // UseSPOIShadow(Player);   // 只在需要增量更新时加
};
}
#define Xt_CustomType(X__) X__(sp::Player, Player)
// UseSPOI 放在 Xt_CustomType 之后（它需要 QueryProxy 的类型已可见）
```

---

## 指针与容器：当前有限制

### 指针

用 `SpRef<T>` 表达引用语义。具体形态见 `spoi-core.md` 的说明。

### 容器（重要限制）

**含自定义类型容器成员的往返当前不可靠**，这是已登记的源码级缺陷，不是用法问题：

| 语言 | 缺陷 | 表现 | 状态 |
|---|---|---|---|
| TypeScript | RISK-013 | 容器元素读侧少消费 typeID，**静默错位** | 编译通过但数据错 |
| Python | RISK-014 | 容器元素写出引用错变量名，**抛 AttributeError** | 直接报错 |

实测证据：

- TS：`Stone`（标量成员）16 字节精确还原 `{row:5,col:6,player:2}` ✓；
  但 `GameState{stones: Stone[]}` 写出 40 字节结构完全正确，读回却整体错位。
- Python：`MousePosition{x:11,y:-22}` 12 字节精确还原 ✓；
  但 `NetworkSystem.mqttInstances = [MQTT()]` 写出时抛 `AttributeError`。

**结论：标量成员类型可靠；含自定义类型容器的聚合根类型当前不可用。**
完整状态见 `generation-matrix.md` 与所列缺陷条目。

---

## 多模块注册

多个模块各自定义类型时，用 `Xt_CustomType_DEMO` 风格拼接（仓库
`examples/00-demo-types/customData.hpp` 就是这个模式）：

```cpp
// 模块 A
#define Xt_ModuleA(X__) \
    X__(sp::TypeA1, TypeA1) \
    X__(sp::TypeA2, TypeA2)

// 拼接处
#undef Xt_CustomType
#define Xt_CustomType(X__) \
    Xt_ModuleA(X__) \
    Xt_ModuleB(X__)
```

注意：拼接处必须能看到所有模块的类型**前向声明**，否则 `using` 展开失败。

---

## 反模式

### ❌ 手写 `TypeDesc<T>` 特化

```cpp
// 不要这样
template<> struct sp::TypeDesc<Tank> { ... };
```

会与 `Xt_CustomType` 自动生成的 `TypeDesc<T>` 特化冲突 → 编译报重复特化错误
（redefinition of template specialization）。走不到运行期。

### ❌ 把类型定义在 `namespace sp` 之外

`Xt_CustomType` 的展开结果在 `sp` 作用域内，类型在别处会导致 `using` 找不到。

### ❌ 忘记 `fromJsonStream` 桩

只在链接期暴露，错误信息是 `undefined reference`，容易被误判为环境问题。

### ❌ 在客户端手写二进制解析

客户端应使用 `sp-gen` 生成的代码，而不是照抄格式规范手动解析。
格式细节变化时手写实现会静默出错。

---

## 验证自己的类型定义

```powershell
# 用构建服务编译（不要本机直接跑 cmake/cl）
# 提交后应有 build_id 与 status=success 才算通过
```

编译通过后用最小往返验证：

```
【伪代码，不可直接执行】
  INIT_StreamPunk()
  obj = Player{id:1, name:"x", pos:{0,0}}
  写 obj 到字节流 → 读回 → 逐字段比对
```

标量成员应完全一致；含容器成员请先看上文「容器」一节。

---

## 相关文档

| 需求 | 文档 |
|---|---|
| X 宏成员描述的完整语法 | `xmacro.md` |
| 生成到目标语言 | `generation-matrix.md` |
| metadata 提取（自定义 extractor） | `meta-extract.md` |
| SPOI 查询与增量 | `spoi.md` |
| 工程自检 | `project-check.md` |
