# X 宏在 StreamPunk 中的用法

> **本文严格区分两类内容**：
> - **通用 C++ 技巧**：X 宏本身的性质，任何项目都适用，与 StreamPunk 无关；
> - **StreamPunk 当前实现**：本仓库实际定义了哪些宏、展开成什么，逐条附源码位置。
>
> 混淆这两类是旧文档最严重的问题——把"X 宏能做到"当成"StreamPunk 已经做了"。

---

## 1. 通用 C++ 技巧（与 StreamPunk 无关）

X 宏是一种用**一张表驱动多段代码**的预处理技术。核心是：

```cpp
#define MEMBERS(X) \
    X(int,    id,   0) \
    X(double, score, 0.0)

// 用法 1：生成结构体字段
#define AS_FIELD(t, n, d) t n = d;
struct S { MEMBERS(AS_FIELD) };
#undef AS_FIELD

// 用法 2：生成序列化调用
#define AS_SERIALIZE(t, n, d) os << s.n;
MEMBERS(AS_SERIALIZE)
#undef AS_SERIALIZE
```

### 通用性质（这些是 C++ 的，不是 StreamPunk 的）

| 性质 | 说明 |
|---|---|
| 表是纯文本 | 宏展开发生在预处理期，无类型信息 |
| 每用一次要重定义展开宏 | 通常 `#define X_NAME(...)` → 用 → `#undef X_NAME` |
| 参数个数固定 | 表中每行的参数个数必须与展开宏签名一致（变参需 `...`） |
| 不能调试 | 展开后的代码在调试器里看不到宏本身 |
| 与模板可组合 | 展开结果可以是模板实例化，这是 StreamPunk 用它的关键原因 |

### 通用缺点（选型时要权衡）

| 缺点 | 后果 |
|---|---|
| 编译错误难定位 | 报错指向展开后的行，宏定义处不出现 |
| IDE 支持弱 | 跳转、补全、重命名常失效 |
| 展开体积膨胀 | 每用一次就复制一份代码 |
| 与 `#include` 顺序耦合 | 展开宏必须在使用点之前定义（StreamPunk 的 `custom_type.hpp` 就是这个约束的产物） |

**如果只用一两次，不值得引入 X 宏；三处以上重复才划算。**

---

## 2. StreamPunk 当前定义的全部 X 宏族

以下是本仓库**实际存在**的宏，按源码位置排列。每条都标了展开成什么。

### 2.1 类型清单族（`StreamPunk.hpp:168-258`）

| 宏 | 源码行 | 展开成 |
|---|---|---|
| `Xt_CustomType(X__)` | 168 | **默认为空**（未注册任何自定义类型） |
| `Xt_BasicType(X__)` | 196 | 内置基础类型清单 |
| `Xt_template(X__)` | 213 | 模板容器清单（vector/map 等） |
| `Xt_Data_options(X__)` | 234 | 编译期开关选项 |
| `Xt_Type(X__)` | 240 | **合并上面全部**，并按顺序赋 `SpToken` 值 |

**关键点**：`Xt_Type` 的顺序**直接决定** `SpToken` 数值（`StreamPunk.hpp:240-258`）。
往 `Xt_BasicType` 中间插入一个类型会导致其后所有 `SpToken` 值偏移，
破坏已生成代码与已有数据的兼容性。**只能在末尾追加。**

实测 `SpToken` 值（三方交叉验证）：

| 类型 | SpToken |
|---|---|
| `u8` | 26 |
| `u32` | 28 |
| `i32` | 32 |
| `f64` | 35 |
| `ch` | 36 |
| `vector` | 7 |
| `string` | 9 |
| `map` | 16 |

> 旧文档写 `i32=1`、`f64=3`、`string=50`，**全错**。以本节实测值为准。

### 2.2 展开宏族（消费类型清单）

| 宏 | 源码行 | 展开成 |
|---|---|---|
| `X_enumMember(type, name, ...)` | 256 | `name ,` → 枚举项 |
| `X_using(oldName, newName)` | 260 | `using newName = oldName;` |
| `X_using_struct(oldName, newName)` | 261 | `using newName = struct oldName;` |
| `X_DEF_TypeID_kind(type, newName, kind__)` | 474 | `TypeID_t` 特化骨架 |
| `X_DEF_TypeID_basic(type, newName)` | 480 | `kind = Base` |
| `X_DEF_TypeID_custom(type, newName)` | 481 | `kind = e_customType` |

**`X_using_struct` 是红线 1 的根源**：它展开成 `using newName = struct oldName;`，
所以 `Xt_CustomType` 的第一参必须是**能出现在 `struct` 后面的类型名**，
不能是字符串字面量。见 `cpp-types.md` 红线 1。

### 2.3 类型描述族

| 宏 | 源码行 | 展开成 |
|---|---|---|
| `X_CustomTypeDesc(type, name)` | 1672 | `template<> struct TypeDesc<name> {...}` **对每个注册类型自动生成** |

**这条是红线 4 的依据**：既然 `X_CustomTypeDesc` 已为每个注册类型生成了
`TypeDesc<T>` 特化，你再手写一次就是**重复显式特化** → 编译错误
（`redefinition of template specialization`）。见 `cpp-types.md` 红线 4。

### 2.4 成员清单展开族（`StreamPunk.hpp:1726-1734`）

这一族消费的是 `UseData(TypeName)` 里的**成员表**（即 `Xt_TypeName`），
每个宏把同一张表展开成不同代码：

| 宏 | 源码行 | 展开成 |
|---|---|---|
| `X_classMember(type__, name__, default__, ...)` | 1726 | `type__ name__ = default__;`（结构体字段） |
| `X_enumClassMember(type__, name__, ...)` | 1728 | `e_##name__,`（成员枚举项） |
| `X_tupleMember(type__, name__, ...)` | 1729 | `decltype(name__),`（tuple 类型表） |
| `X_leftShiftName(type__, name__, ...)` | 1730 | `<< name__`（输出） |
| `X_rightShiftName(type__, name__, ...)` | 1731 | `>> name__`（输入） |
| `X_deepCopyFrom(type__, name__, ...)` | 1732 | `deepCopy(dc, name__, v.name__);`（深拷贝） |
| `X_comma_decltypeName(type__, name__, ...)` | 1733 | `, decltype(name__)` |
| `X_memberNameStr(type__, name__, ...)` | 1734 | `#name__ ,`（成员名字符串） |

### 2.5 `UseData` 的展开时机

`StreamPunk.hpp:1766`：

```cpp
#define UseData(TypeName__) UseDataXtBase(TypeName__, Xt_##TypeName__, Base)
```

**这解释了为什么成员表的宏名必须与类型名一致**：
`UseData(Player)` 会去找 `Xt_Player` 这张表。写成 `Xt_player`（小写）就找不到。

### 2.6 成员表实际生成的四样东西

上面 8 个宏是"零件"，`UseDataXtBase`（`StreamPunk.hpp:1740-1760`）把它们组装成：

| 产出 | 生成方式 | 源码行 | 举例（成员表 `name/level/health`） |
|---|---|---|---|
| **成员索引枚举** `E_idx` | `DEC_MemberEnum(E_idx, Xt__)` | 1743 | `enum E_idx { e_name, e_level, e_health, e_maxCount }` |
| **类型描述符** `_desc` | `TypesDesc<Base__ , decltype(...)...>::v` | 1750 | 聚合各成员类型，供反射/元数据提取 |
| **成员名数组** `_membersName` | `X_memberNameStr` | 1755 | `{"name", "level", "health"}` |
| **成员数量** | `E_idx::e_maxCount` | 1757 | `getMemberCount()` 直接返回它 |

两个关键宏的定义：

```cpp
// StreamPunk.hpp:1727
#define DEC_MemberEnum(name__, Xt__, ...) \
    enum name__ { Xt__(X_enumClassMember) e_maxCount };

// StreamPunk.hpp:1677
template<typename... Types>
struct TypesDesc { static inline constexpr auto v = detail::concat_array_v<Types...>; };
```

**`E_idx::e_maxCount` 是"哨兵成员"**：它恒等于成员数量，所以
`getMemberCount()` 能在编译期拿到准确值，不需要运行期计数。这也是为什么
`X_enumClassMember` 展开后要留一个尾随逗号——`e_maxCount` 要接在最后一项后面。

**`TypesDesc` 是元数据提取的基础**：`sp-gen` 生成的 `-meta` target 之所以能知道
"这个类型有哪些成员、各是什么类型"，靠的就是每个 `UseData` 类型里的这个 `_desc`。
`test/cross_test/gen_meta.cpp` 通过它遍历所有注册类型的成员表。

### 2.7 为什么不能手写 `TypeDesc<T>` 特化

`StreamPunk.hpp:1672-1675` 已经为**每个** `Xt_CustomType` 注册类型生成了
`template<> struct TypeDesc<T>`。手写一份会与之重复定义，直接编译错误。
需要控制序列化行为时，改成员表或用上面 2.4 的对应宏，不要碰 `TypeDesc`。


---

## 3. 成员表语法

```cpp
#define Xt_Player(X__) \
    X__(std::int32_t, id, 0) \
    X__(std::string,  name, std::string{}) \
    X__(Pos,          pos,  Pos{})
```

每个 `X__(type, name, default)` 三元组：

| 位置 | 含义 | 必须给出 | 说明 |
|---|---|---|---|
| 1 | 成员类型 | 是 | 可以是基础类型、自定义类型、容器 |
| 2 | 成员名 | 是 | 必须是不含空格的标识符 |
| 3 | 默认值 | 是 | 用于字段初始化；`std::string{}` 不能写成 `""` |

**第三参不能省略。** `X_classMember` 展开成 `type__ name__ = default__;`，
没有默认值就展开不出合法代码。

---

## 4. 常见错误

### ❌ 成员表宏名与类型名不一致

```cpp
struct Player { ... };
#define Xt_player(X__) ...        // 小写 p
// 结果：UseData(Player) 找不到 Xt_Player → 编译报错
```

### ❌ 在 `Xt_BasicType` 中间插入类型

会使其后所有 `SpToken` 值偏移（`StreamPunk.hpp:240-258` 顺序决定数值），
破坏已生成代码与已有数据的兼容性。**只能末尾追加。**

### ❌ 手写 `TypeDesc<T>` 特化

与 `X_CustomTypeDesc` 自动生成的冲突 → 编译期重复特化错误。

### ❌ 把 `Xt_CustomType` 第一参写成字符串

```cpp
#define Xt_CustomType(X__) \
    X__("Player", Player)     // 错：会展开成 using Player = struct "Player";
```

第一参会进入 `using newName = struct oldName;`（`StreamPunk.hpp:261`），
必须是类型名。

### ❌ 以为宏参数能有类型检查

X 宏是纯文本替换，`X__(intt, id, 0)`（拼错类型名）不会在宏层面报错，
而是在展开后的代码里报——错误信息会指向很难看懂的位置。

---

## 5. 什么时候该用 X 宏（本项目视角）

| 场景 | 建议 |
|---|---|
| 你的类型只有 1-2 个成员、只做序列化 | **不用** `UseData`，手写 `to`/`from` 更直观 |
| 类型多、成员多、要同时支持序列化+JSON+SPOI+深拷贝 | 用 `UseData`，这正是它的价值 |
| 需要按成员名做运行期查表 | 必须用（X 宏是唯一能同时生成字段和名字的机制） |

X 宏的收益随"同一张表被消费的次数"线性增长。1 次消费不如手写，4 次以上明显划算。

---

## 6. 来源索引

本文所有 StreamPunk 相关结论的源码位置：

| 结论 | 源码 |
|---|---|
| 类型清单族 5 个宏 | `StreamPunk.hpp:168-258` |
| `SpToken` 值由顺序决定 | `StreamPunk.hpp:240-258` |
| 展开宏族 | `StreamPunk.hpp:256-261`, `:474-481` |
| `X_CustomTypeDesc` 自动生成特化 | `StreamPunk.hpp:1672` |
| 成员清单展开族 8 个宏 | `StreamPunk.hpp:1726-1734` |
| `UseData` → `Xt_##TypeName__` | `StreamPunk.hpp:1766` |

通用 C++ 部分（第 1 节）不含 StreamPunk 特有内容，无需源码引用。

---

## 7. 相关文档

| 需求 | 文档 |
|---|---|
| 定义与注册类型 | `cpp-types.md` |
| `SpToken` 完整枚举 | `include/stream-punk/StreamPunk.hpp:240-258` |
| 生成到目标语言 | `generation-matrix.md` |
