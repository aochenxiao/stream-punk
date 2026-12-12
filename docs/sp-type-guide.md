# sp-type 使用指南

适用版本：`sp-type 0.1.0`（集成基线 `integration/sp-type-core` @ `76c7023`）

本文所有命令、参数、退出码均已用真实 `sp-type --help` / `sp-type <命令> --help` 输出核对过；
运行时刻的事实（ctest 结果、生成物内容）取自实际构建目录，不是推测。

---

## 1. 它解决什么问题

一句话：**`sp-type` 是类型身份与字段结构的登记与代码生成工具，让「类型 ID」「类名」「字段布局」和「版本历史」在 Git 里有一份可审阅的真源。**

它负责三件事：

1. **类型登记**——给每个业务类型分配一个永不复用的 `typeId`，并记住它的 C++ 类名与字段清单；
2. **版本声明**——把字段布局的变化冻结成不可变的版本快照，声明「删了什么字段、改了什么类型」；
3. **代码生成**——把登记表渲染成 `TypeID_t` / `TypeDesc` / 字段 X 宏片段，供手写 C++ 类型 `#include`。

### 与 `sp-migrate` 的分工

| | `sp-type` | `sp-migrate` |
|---|---|---|
| 管什么 | 类型登记、版本声明、代码生成 | 字节级数据转换 |
| 产物 | `registry/**`（手写真源）+ `generated/**`（生成物） | 迁移后的字节流 / 转换结果 |
| 会不会动数据 | **不会**。`--convert` 只是声明「这里有个转换规则名」，不执行任何转换 | 会，这正是它的职责 |

两者不重叠：`sp-type` 只回答「这个字段的类型从 A 变成 B，需要一条叫 `IntToFloat` 的规则」，
真正把旧字节按这条规则搬过去的是 `sp-migrate`。

---

## 2. 身份模型

一个类型有四个身份，语义完全不同，混淆任何两个都会毁数据。

| 身份 | 字段 | 可变性 | 用途 |
|---|---|---|---|
| `key` | 登记文件名 / 命令参数 | **永久，不可改** | 逻辑身份。目录名、生成物文件名都基于它 |
| `typeId` | `TypeID_t<T>::id` | **永久，永不复用** | 数字身份。写进二进制数据头部，决定反序列化走哪个 creator |
| `className` | `game::Player` | 可改 | C++ 类名。改名时旧名自动进 `aliases` |
| `objectId` | 类型级 + 字段级稳定内部 ID | **落盘后不可改** | 对象身份。让保护策略与变更历史在改名 / 改类型 / 调序后仍指向同一对象 |

### 关于 `objectId`（类型级 + 字段级）

`objectId` 是 `schemaVersion 2` 引入的稳定内部身份，唯一用途是**跟随对象身份**，
不参与任何面向数据的语义。

- **类型级 `objectId`**：由 `key` 派生（纯函数，不读 `registry/ids.json`），同一 `key` 恒得同一 ID，
  并行分支之间不会有撞号空间。
- **字段级 `objectId`**：取「本类型内最大 ID + 1」。字段墓碑（`deletedFields`）参与取值，
  因此 `field remove` 删掉的 ID **永不复用**——否则删末尾字段后再 `field add` 复用了同一个号，
  保护策略会把新字段误当成旧字段。
- **在哪里能看到**：`sp-type show <key>` 显示类型级 `objectId`；`sp-type field list <key>`
  的最后一列显示字段级 `objectId`（需要机器读取时改用 `--json`）。
- **不变量（务必记住）**：`objectId` **不进生成物**（`generated/**`）、**不进数据转换路径**、
  **不进协议**、**不进 `list` 的快速浏览输出**。
  版本快照是一个例外：为了让 `export-meta` 能确认相邻版本的改名，快照字段会保存
  **可选** `objectId`（`> 0` 才写；旧快照没有该键时读作 0）。它仍不进 `versions.dat`。
  除此之外它只是登记表内部的身份锚点。

### `schemaVersion 2`

登记文件当前格式版本是 **2**（`schemaVersion` 字段）。相比 v1：

- 新增类型级 / 字段级 `objectId`；
- 新增字段墓碑 `deletedFields`（`field remove` 不再从记录里抹掉字段）。

兼容策略是「方案 B」：**读 v1 + v2，写总是 v2**（惰性迁移）。老文件照常可读，
任意一次写盘都会把 `"schemaVersion": 1` 改写成 `2`。需要一次性批量升级时用
`sp-type migrate`（见 §12）。

### 为什么「改名不迁移数据」

数据里存的是 `typeId`（数字），不是类名。`rename` 只做两件事：

```text
className: "game::Player"  ->  "game::Avatar"
aliases:   []              ->  ["game::Player"]
key / typeId               不变
```

于是磁盘上已有的存档里那个 `1102` 依然能路由到正确的 creator（creator 由 `typeId` 决定），
只是源码里的类型叫 `Avatar` 了。**旧数据一个字节都不用动。**

`delete` 同理：只写墓碑（`status: "deleted"` + 原因），文件保留、`typeId` 保留占位。
墓碑类型不再出现在生成物里，但它的号永远不被重新发出——因为「号被复用」意味着
旧存档会被解析成另一个类型，这是静默的数据损坏。

---

## 3. 仓库布局

命令里的相对路径都相对**当前工作目录**解析（`sp-type` 不向上找项目根，直接取 `current_path`）。

```text
registry/config.json                    ← 配置（init 创建，已存在则不覆盖）
registry/types/<key>.json               ← 每个类型一个文件【人/AI 可编辑的真源】
registry/versions/<key>/<N>.json        ← 版本快照，只追加【人/AI 可编辑】
registry/ids.json                       ← 本地分配器高水位【工具维护，见 §8】
registry/policy-signatures.json         ← 保护策略签署【工具签名，见 §11】
registry/.proposals/<id>.json           ← ask 策略待批提案【工具维护，不入库】
generated/registry.gen.hpp              ← 注册列表 + SP_GEN_INIT【生成物】
generated/<key>.typeid.inc              ← TypeID_t 显式特化【生成物】
generated/<key>.typedesc.inc            ← TypeDesc 显式特化【生成物】
generated/<key>.fields.inc              ← 字段 X 宏片段【生成物】
```

### 哪些能手改，哪些绝对不能

| 路径 | 手改？ | 说明 |
|---|---|---|
| `registry/types/*.json` | ✅ 可以 | 类型登记的真源。字段名、类型、默认值都能直接编辑（也可走 `field *` 命令） |
| `registry/versions/<key>/<N>.json` | ⚠️ 只在 `version publish` 之外补写历史时 | 约定只追加、不覆盖 |
| `registry/config.json` | ✅ 可以 | 但优先用 `config set`，避免格式不一致 |
| `registry/ids.json` | ❌ 不要手改 | 分配器状态。改坏会重发号（工具检测到文件损坏会直接抛异常，不退化成「登记表最大值 +1」） |
| `registry/policy-signatures.json` | ⚠️ 由工具签署 | 保护策略签署（见 §11）。手改策略后跑 `ratify`，不要手改本文件 |
| `registry/.proposals/<id>.json` | ❌ 不要手改 | `ask` 策略的待批提案，`.gitignore` 已忽略，不入库 |
| `generated/` 下**全部** | ❌ 禁止 | 全部是生成物，文件头第一行就是 `// 自动生成，禁止手工编辑`。`render` 会覆盖并清理它们 |

`render` 只清理**它自己命名规则**内的文件（`registry.gen.hpp` / `*.typeid.inc` / `*.typedesc.inc` / `*.fields.inc`），
不会碰你的手写 `.hpp`。

### 配置项默认值

`registry/config.json` 缺省（文件不存在时按这组默认值工作）：

```json
{
  "allocator": "local",
  "serviceUrl": "",
  "typesDir": "registry/types",
  "generatedDir": "generated"
}
```

`registry/ids.json` 的位置不是固定写死 `registry/`，而是 **`typesDir` 的父目录**。默认 `typesDir = registry/types`，
所以落在 `registry/ids.json`；若把 `typesDir` 改成别处，高水位文件会跟着走。

---

## 4. 快速上手

最短跑通路径（假设在项目根执行，`sp-type` 已在 PATH 里）：

```bash
# 1) 初始化：建 registry/config.json、registry/types/、registry/versions/、generated/
sp-type init

# 2) 登记类型：自动分配 typeId（空表从 1001 开始），并指定 C++ 类名与源文件
sp-type add player --class game::Player --file include/game/Player.hpp

# 3) 加字段（字段顺序 = 生成到 C++ struct 的成员顺序）
sp-type field add player name  --type std::string --default '""'
sp-type field add player level --type sp::i32      --default 0

# 4) 生成 TypeID_t / TypeDesc / 字段片段
sp-type render

# 5) 自检：登记表合法性 + 生成物是否最新（有问题是退出码 3）
sp-type check

# 6) 冻结版本 1（字段编辑本身不升版本，必须显式 publish）
sp-type version publish player --version 1
```

之后手写 `Player.hpp` 按 §5 的顺序包含生成物即可编译。

常用查看命令：

```bash
sp-type list                              # 默认只列 active
sp-type show player                       # 类型详情
sp-type field list player                 # 字段清单
sp-type version list player               # 已发布版本
sp-type version preview player --from 1   # 看「从版本 1 到当前工作字段」会怎样
```

---

## 5. 生成物与手写类型如何配合（最容易踩坑的一节）

**这一节是全文重点。7 条规则全部来自实测，不是约定俗成。**

### 5.1 标准写法（照抄即可）

以 `game::Player` 持有 `game::Inventory` 为例，可编译的完整样例见
[e2e 样例的 Inventory.hpp](<../tools/sp-type-e2e/include/game/Inventory.hpp>) 与
[Player.hpp](<../tools/sp-type-e2e/include/game/Player.hpp>)。

**被依赖方 `Inventory.hpp`**（无依赖，最简形态）：

```cpp
#pragma once
#include <string>
#include "stream-punk/StreamPunk.hpp"

namespace game {
struct Inventory;   // (1) 前置声明：TypeID_t 特化至少需要这个名字可见
}

#include "generated/inventory.typeid.inc"   // (2) 必须在 struct 定义之前

namespace game {
using namespace sp;   // UseData 展开的 Sz / O / I / Base 都是 sp 里的非限定名

struct Inventory : public sp::Base {
#include "generated/inventory.fields.inc"   // (3) 字段成员，在 struct 体内
    Inventory() = default;
    UseData(Inventory);
};
} // namespace game

#include "generated/inventory.typedesc.inc" // (4) 必须在 struct 定义之后
```

**依赖方 `Player.hpp`**（把 `Inventory` 当字段）：

```cpp
#pragma once
#include <string>
#include "game/Inventory.hpp"              // 先包含被依赖类型（其尾部已带来 TypeDesc<Inventory>）
#include "stream-punk/StreamPunk.hpp"

namespace game { struct Player; }

#include "generated/player.typeid.inc"     // 前置

namespace game {
using namespace sp;
struct Player : public sp::Base {
#include "generated/player.fields.inc"
    Player() = default;
    UseData(Player);
};
} // namespace game

#include "generated/player.typedesc.inc"   // 后置
```

### 5.2 七条规则与原因

**① `TypeID_t` 特化必须在 `struct T` 定义之前包含。**
因为 `UseData(T)` 展开的 `typeID()` 会立刻实例化 `TypeID_t<T>`；放到定义之后再特化，
编译器报 `specialization after instantiation`。

**② `TypeDesc` 特化必须在 `struct T` 定义之后、且在所有依赖方类体解析之前包含。**
因为 `_desc` 需要完整类型。注意：**提前包含不一定报错**——`TypeDescCustom` 的 SFINAE 看不见
`T::_desc` 时会**静默退化**成 `[typeID]`，依赖方的结构描述符于是不完整。
所以这条比①更阴险：编译能过，行为是错的。

**③ 包含顺序固定为：前置声明 → `.typeid.inc` → `struct` 定义 → `.typedesc.inc`。**
四步顺序都不可调整，见上面的样例。

**④ 不要把 `TypeDesc` 堆进单体 `registry.gen.hpp`。**
`registry.gen.hpp` 在设计上**只含** `SP_GEN_TYPES` / `SP_GEN_INIT`，一个特化都没有。
原因：单体文件一旦在第一个类型定义之后被包含，就会为**尚未定义**的类型生成特化，必然编译失败。
这也是为什么特化要按类型拆成 `<key>.typeid.inc` / `<key>.typedesc.inc` 两个片段。

**⑤ 类型之间有依赖时，先 include 被依赖类型的 `.hpp`。**
`Player` 依赖 `Inventory`，就先 `#include "game/Inventory.hpp"`——被依赖的 hpp 尾部会带来
`TypeDesc<Inventory>`，这正好满足②。

**⑥ 业务类型在自己的命名空间里时，必须在**该命名空间内**`using namespace sp;`。**
`UseData(T)` 展开的 `Sz` / `O` / `I` / `DeepCopier` / `TypesDesc` / `Base` 都是 `sp` 里的非限定名，
而 `struct Player` 在 `namespace game` 里，不引入就全部解析失败。
把 `using namespace sp;` 写在 `namespace game { ... }` **内部**，作用域不会污染包含方。

**⑦ 任何实例化 `sp::Base` 子类的 TU 必须 include `stream-punk/StreamPunkJson.hpp`。**
`Base` 的 key function（第一个非 inline 虚函数 `Base::fromJsonStream`）定义在这个头里，
缺了它链接期报 `vtable for sp::Base` 或 `undefined reference to Base::fromJsonStream`。

**⑧（附加，容易忽视）两个片段以及 `fields.inc` 都必须在全局作用域包含。**
片段内部自带 `namespace sp { ... }`。若写成全局限定的特化形式
`template<> struct ::sp::TypeID_t<T> {}`，GCC 15 直接报
`global qualification of class name is invalid before '{' token`。

### 5.3 `registry.gen.hpp` 怎么用

它不参与类型定义，只在 `main` 里注册：

```cpp
#include "game/Player.hpp"                  // 所有类型 .hpp 都包含完
#include "generated/registry.gen.hpp"
#include "stream-punk/StreamPunk.hpp"
#include "stream-punk/StreamPunkJson.hpp"   // Base 的 key function

int main() {
    sp::SpRegistry reg;
    INIT_StreamPunk(&reg);   // 遗留通道（Xt_CustomType）
    SP_GEN_INIT(&reg);       // 显式 ID 通道（登记表里的类型）
    // ...
}
```

生成出来的样子（真实产物，来自 e2e 构建目录）：

```cpp
#define SP_GEN_TYPES(X__) \
    X__(::game::Inventory, Inventory) \
    X__(::game::Player,    Player)

#define SP_GEN_INIT(reg) \
    ::sp::detail::sp_gen_register(reg, SP_GEN_TYPES)
```

注意：**登记类型不得同时出现在 `Xt_CustomType` 列表里**，两条通道二选一。

---

## 6. 命令速查表

### 退出码约定

| 码 | 含义 |
|---|---|
| `0` | 成功 |
| `1` | 运行期错误（IO / 登记表读写 / 分配器不可用） |
| `2` | 参数错误（未知命令、缺参数、非法取值） |
| `3` | `check` 发现问题（登记表不合法或生成物过期） |
| `4` | 命令尚未实现 |

> **注意**：`4` 在 `cli.hpp` 里定义为 `kExitNotImplemented`，但当前**没有任何命令返回它**——
> `field *` 与 `version *` 都已实现（早期版本里它们是「已规划未实现」）。
> 脚本里可以按 0–4 全量判分支，但实际只会看到 0/1/2/3。
>
> 新增错误码（`LockTimeout`、`IoRetryable`、`ProtectionDenied`、`ApprovalRequired`、
> `ApprovalMismatch` 等）**全部映射到退出码 1**——只有参数 / 用法类 `InvalidArgument` 是 2。
> 携带 `--json` 时，错误码以 CamelCase 出现在 `code` 字段（见 §9）。

### 查看帮助的正确写法

```bash
sp-type --help            # 全局命令列表
sp-type <命令> --help     # 单命令帮助，命令在前
```

**`sp-type --help <命令>`（帮助开关在前）不会给单命令帮助**，而是打印全局帮助。
这是实测行为，与「帮助开关在哪、看什么」的直觉相反，写脚本时注意。

### 命令清单

| 命令 | 用途 |
|---|---|
| `init` | 创建 `registry/config.json`、`registry/types/`、`registry/versions/`、`generated/`。已存在的文件不覆盖 |
| `check` | 校验 typeId 唯一、key 唯一、墓碑不复用、生成物与登记表一致、版本快照一致。有问题退出码 3 |
| `render` | 重新生成 `generated/` 下全部产物，并清理已无对应类型的旧生成物 |
| `config show` | 显示当前配置（含 typesDir / generatedDir 的绝对路径） |
| `config set allocator local\|service` | 选择 ID 分配方式 |
| `config set service.url <url>` | 设置分配服务地址 |
| `allocator status` | 显示分配器配置与可用性 |
| `allocator next` | 分配一个 typeId（**会消耗**该 ID） |
| `allocator reserve --count <n>` | 预约一段连续 typeId |
| `add <key> --class <CppClassName> [--file <path>]` | 新增类型，自动分配 typeId。`key` 只允许小写字母、数字、`-`、`_` |
| `list [--status active\|deleted\|all] [--json]` | 列类型，默认只列 active |
| `show <key> [--json]` | 查看类型详情 |
| `rename <key> --class <NewCppClassName>` | 改类名，`key`/`typeId` 不变，旧类名进 `aliases` |
| `delete <key> --reason <text>` | 写墓碑，不删文件，typeId 永不复用。**记得随后 `render`** |
| `field list <key> [--json]` | 列出字段 |
| `field add <key> <field> --type <CppType> [--default <CppExpr>]` | 新增字段（追加到末尾） |
| `field remove <key> <field> --allow-drop` | 删除字段。**不加 `--allow-drop` 一律拒绝** |
| `field rename <key> <oldField> --new <newField>` | 字段改名（位置不变） |
| `field set-type <key> <field> --type <CppType> [--convert <RuleName>]` | 改字段类型；`--convert` **只是声明**，不执行转换 |
| `field set-default <key> <field> --default <CppExpr>` | 改默认值 |
| `field move <key> <field> --to <index>` | 调整字段顺序，`index` 为 0-based，越界报错 |
| `version list <key>` | 列出已发布版本 |
| `version show <key> <N> [--json]` | 查看某个版本的字段快照 |
| `version diff <key> --from <A> --to <B>` | 对比两个已发布版本 |
| `version preview <key> --from <A>` | 对比已发布版本与当前工作字段 |
| `version publish <key> --version <N> [--allow-drop <F>]... [--convert <F>=<Rule>]...` | 校验并冻结版本快照 |
| `migrate [--dry-run]` | 把旧格式（`schemaVersion < 2`）登记文件批量升级到 v2（见 §12） |
| `export-meta --out <path> [--dry-run]` | 导出 sp-migrate 存档 `versions.dat`（见 §13） |
| `protect set <key> [--field <name>] allow\|ask\|deny` | 设置类型级 / 字段级保护策略（见 §11） |
| `protect show <key>` | 查看类型级与字段级保护策略 |
| `protect propose <key> [--field <name>] --op <op> [--new <值>] --reason <理由>` | 为 `ask` 策略生成变更提案（不改登记表） |
| `protect approve <id> --by <签署人>` | 批准提案，得到一次性令牌 |
| `ratify --by <签署人> [--reason <理由>]` | 全量重签保护策略（手改登记文件后必做） |

> `field add` / `field set-*` / `field remove` / `field move` **只改 `registry/types/<key>.json`，
> 不会自动升 `currentVersion`**。要冻结成版本必须显式 `version publish`。
>
> 所有写命令都支持 `--dry-run`（零写入，见 §10）；全局 `--json` 提供机器可读输出（见 §9）。

---

## 7. 版本发布与迁移声明

### 7.1 `version preview` 会告诉你什么

```text
将填默认值（新增字段）: <字段名...>
将丢弃（删除字段，需要 --allow-drop）: <字段名...>
```

- **将填默认值**：旧版本数据里没有这个字段，读旧数据时会补上当前登记的 `defaultValue`。
- **将丢弃**：该字段在旧数据里存在、新版本里没有。**必须以 `--allow-drop <字段>` 显式声明**，否则拒绝发布。

### 7.2 `version publish` 的校验规则

任一失败即拒绝，且**不写文件**：

1. **版本号必须连续**——首次发布为 `1`，之后必须是 `最新 + 1`；同版本号已存在即失败。
2. **父版本必须存在**——首次发布的 `parentVersion` 为 `0`。
3. **删字段必须声明**——相对父版本删掉的每个字段都要出现在 `--allow-drop` 中。
4. **改类型必须声明**——字段类型变化必须有内置安全转换（整数加宽），或出现在 `--convert <field>=<Rule>` 中。
5. **声明了但没发生**——`--allow-drop` / `--convert` 声明了却没有对应变化时**只警告，不失败**。
6. **改名不需要声明**——只在 diff 里把「同位置、同类型、同默认值」的旧名 → 新名记为改名候选。

> ⚠️ **名与类型同时改会退化成「删除 + 新增」**：如果某个字段既改名又改类型（或改默认值），
> 规则 6 的「同位置、同类型、同默认值」不成立，于是它被当成删一个字段 + 加一个字段，
> 需要 `--allow-drop` / `--convert`。这是改名场景最常见的意外。

### 7.3 版本快照不可变

`registry/versions/<key>/<N>.json` **只追加、不覆盖**。`publish` 成功后再改字段，只是改了
「工作副本」，历史版本不受影响；下一次 `publish` 才产生 `N+1`。

`check` 会校验 `currentVersion` 是否等于最新快照版本；工作字段相对最新快照有变化时**只提示、不算失败**
（因为「改了还没发布」是正常中间状态）。

---

## 8. 两种 ID 分配器

`typeId` 永不复用是硬约束，因此分配必须唯一。两种实现共用同一个接口，失败都**抛异常**而不是返回 0。

| | 本地（`local`，默认） | 服务（`service`） |
|---|---|---|
| 适用 | 单用户 / 单 Agent，顺序执行 | 多人 / 多 Agent 并发 |
| 怎么分配 | 每次扫 `typesDir` 下全部 `*.json` 取 `max(typeId) + 1`，墓碑也参与 | 向 `tools/sp-type-service` 发 `POST /v1/ids/allocate` |
| 起点 | 空表从 `1001` 开始 | 由服务端保证 |
| 高水位落盘 | `registry/ids.json`（`typesDir` 的父目录），随 Git 走 | 服务端 |
| 并发安全 | ❌ **无文件锁**，两个进程同时分配可能撞号 | ✅ |
| 配置 | `sp-type config set allocator local` | `sp-type config set allocator service` + `sp-type config set service.url <url>` |

### 何时切换

- 只有你一个人、或者多个 Agent 是**串行**跑的 → 保持 `local`，零依赖。
- 有并发写入（多个 Agent 并行开分支同时 `add` 类型）→ 切 `service`。

### 服务不可用时的行为

**不会静默回退本地。** 服务请求失败直接抛 `ID 分配服务不可用（<url>）: <原因>`。
这是刻意的：如果悄悄退回本地扫描，两个离线分支会拿到**同一个号**，
而冲突要等到合并后的 `check` 或 CI 才暴露——那时数据可能已经写出去了。

本地分配器的起点取三者最大值 + 1：`登记表最大 typeId`、`ids.json` 落盘高水位、`进程内高水位`。
所以 `allocator next` 之后另一个进程不会重发同一个号。`ids.json` **损坏会直接抛异常**，
不会静默当成 0（否则会退回「登记表最大值 +1」并把已发出的号重发一遍）。

---

## 9. 机器可读输出（全局 `--json`）

`--json` 是**全局开关**，放在命令前后任意位置都生效（`sp-type --json add ...` 与
`sp-type add ... --json` 等价）。`--help` / `--version` 不进入 JSON 包装。

### 原生 JSON 命令

`list` / `show` / `field list` / `version show` 本来就有 JSON 形式，`--json` 直接交给它们，
**输出结构不变**。

### 其它命令的统一摘要

其余命令成功时输出一行：

```json
{"ok":true,"command":"add","changed":true,"dryRun":false}
```

- `changed`：该命令是否会写工作区。只读命令与所有 `--dry-run` 都是 `false`。
- `dryRun`：本次是否带 `--dry-run`。

### 统一错误对象

任何失败（参数错、运行期错、保护策略拒绝、命令非异常失败）都输出一行：

```json
{"ok":false,"code":"NotFound","message":"未找到类型: player","hint":""}
```

- `code` 为 CamelCase 错误码，如 `InvalidArgument` / `NotFound` / `VersionConflict` /
  `ProtectionDenied` / `ApprovalRequired` / `ApprovalMismatch` / `LockTimeout` /
  `CommandFailed`（命令非异常失败）/ `Unknown`。
- **退出码不受 `--json` 影响**，仍是 0/1/2/3。

### `check --json`

`check` 有自己的结构，不走统一摘要包装：

```json
{"ok":false,"code":"CheckFailed","problems":["错误: ...","过期: ..."],"warnings":["提示: ..."]}
```

- `problems` 非空即退出码 3；`ok=true` 时没有 `code`。
- `warnings` 只在实际有提示 / 警告时出现（旧格式文件提示、未发布变化提示、高水位警告等）。
- 条目文本与文本模式的逐行输出一致，只是收进了数组。

---

## 10. 试运行（`--dry-run`）

**所有写命令都支持 `--dry-run`**，契约是**零写入**：

```bash
sp-type add player --class game::Player --dry-run
sp-type field add player level --type sp::i32 --default 0 --dry-run
sp-type version publish player --version 2 --dry-run
sp-type protect set player deny --dry-run
sp-type render --dry-run
sp-type migrate --dry-run
sp-type init --dry-run
sp-type config set allocator local --dry-run
```

覆盖的命令：`init`、`add`、`rename`、`delete`、`field add|remove|rename|set-type|set-default|move`、
`version publish`、`protect set|propose|approve`、`ratify`、`render`、`migrate`、`config set`、
`export-meta`。

零写入的具体含义：

- 不建目录、不写登记表 / 版本快照 / 签署 / 生成物；
- 不写分配器高水位、不消费批准令牌；
- 不获取 `registry/.lock` 写锁（`migrate --dry-run` 在空工作区连 `registry/` 都不创建）。

校验强度与真实执行一致：dry-run 走的是同一条保存规则 / 迁移预检，因此**拒绝理由与退出码和真跑相同**。
文本模式成功时末尾会补一句 `（dry-run，未写盘）`；JSON 模式用 `"dryRun":true` 表示。

### 分配器与 dry-run

- `local` 分配器可以预测号段（`peek_next`），用于 `add` / `allocator next` / `allocator reserve`。
- `service` 分配器**不支持号段预测**：`add --dry-run`、`allocator next --dry-run`、
  `allocator reserve --dry-run` 会报「service 分配器不支持 --dry-run（号段需服务端预留）」，退出码 1。
- 预测出来的 `typeId` **不写高水位**，仍可能被其它进程发出——它只是预览，不是占位。

---

## 11. 保护策略（`protect` / `ratify`）

保护策略给类型 / 字段加变更闸门。默认是 `allow`，**默认值不写盘**，
因此没设置过策略的登记文件字节不变。

### 设置与查看

```bash
sp-type protect set player deny                 # 类型级
sp-type protect set player --field level ask    # 字段级
sp-type protect show player                     # 查看类型级 + 每个字段
```

- 策略记录在 `registry/types/<key>.json` 的 `protection`（类型级）与 `fields[].protection`（字段级）。
- 策略**不进生成物、不进版本快照、不进数据转换路径**。
- `protect set` 成功后会自动重算并写入签署（`registry/policy-signatures.json`，
  `signedBy` 为 `sp-type protect set`），所以正常设置后 `check` 是绿的。
- `show` 只在策略非 `allow` 时额外打印 `protection` / `fieldProtection` 行。

### 有效策略（继承与最严优先）

- **字段**：字段级不是 `allow` 就取字段级，否则继承类型级。
- **改 className**（`rename --class`）：看类型级策略。
- **删类型**（`delete`）：取类型级与所有字段有效策略中**最严**的一个
  （`allow` < `ask` < `deny`）。

**六类受保护路径**：字段改名（`field rename`）、字段删除（`field remove`）、字段调序
（`field move`）、字段改类型（`field set-type`）、删类型（`delete`）、改 className
（`rename --class`）。其它操作（如 `field add`、`field set-default`）不受保护策略约束。

### `deny`

一律拒绝，报 `ProtectionDenied`（退出码 1）。**`--approve` 不能绕过 deny**——
deny 的语义是「这条路禁止」，不是「需要批准」。

### `ask`：提案 → 批准 → 一次性令牌

```bash
# 1) 生成提案（只接受 ask；不改登记表）
sp-type protect propose player --field level --op set-type --new sp::i64 --reason "等级改用 64 位"
# → 已生成提案 <id>（16 位十六进制）

# 2) 人工批准
sp-type protect approve <id> --by alice

# 3) 执行命令时带上令牌
sp-type field set-type player level --type sp::i64 --approve <id>
```

- `--op` 取值：`rename` / `remove` / `move` / `set-type` / `rename-class` / `delete`。
  `rename` / `move` / `set-type` / `rename-class` 需要 `--new <值>`；字段类操作需要 `--field <name>`。
- 提案存放在 `registry/.proposals/<id>.json`（`.gitignore` 已忽略，不入库）。
- 令牌**绑定具体变更**：指纹覆盖 `key / field / op / old / new / objectId / policy`，
  改动其中任何一项都对不上。
- 令牌**只能消费一次**：变更成功落盘后提案标记为 `consumed`，重复使用会被拒。
- 未带 `--approve` → `ApprovalRequired`；令牌不存在 / 未批准 / 已消费 / 指纹不符 →
  `ApprovalMismatch`。两者都是退出码 1。
- `protect propose` 只接受 `ask`：策略是 `allow` 时报参数错（退出码 2），是 `deny` 时报
  `ProtectionDenied`（退出码 1）。
- 对 `allow` 策略的变更误带 `--approve` 属误用，退出码 2。

### 手改 JSON 之后：`ratify`

直接编辑 `registry/types/*.json` 改动 `protection` 后，`check` 会报：

```text
策略变更未签署: player（运行 sp-type ratify --by <签署人>）
```

按提示执行：

```bash
sp-type ratify --by alice --reason "调整保护策略"
```

`ratify` 按当前登记表**全量重签** `registry/policy-signatures.json`。签署指纹**只覆盖策略本身**
（`key` + 所有非 `allow` 的策略），因此字段改名 / 调序 / 改类型 / 新增 `allow` 字段
不会误报「未签署」。

---

## 12. `schemaVersion 2` 与迁移

登记文件当前格式是 `schemaVersion 2`（见 §2）。兼容策略是「方案 B」：**读 v1 + v2，写总是 v2**。
因此仓库里会长期存在 v1 / v2 混合状态——`check` 会提示还有多少个文件停留在旧格式
（提示行，不影响退出码）。

需要一次性批量升级时：

```bash
sp-type migrate --dry-run   # 只报告计划，不写盘
sp-type migrate             # 把 v1 升级到 v2
sp-type render              # 更新生成物
```

迁移的保证：

- **全量预检**：迁移前校验整张登记表；登记表本来就有错时**一个文件都不写**（退出码 1），
  避免把非法登记表「洗白」。
- **幂等**：已经是 v2 的文件不重写，可以重复执行。
- **确定性**：按文件名排序扫描，输出顺序稳定。
- **零写入 dry-run**：`migrate --dry-run` 只探测，在空工作区连 `registry/` 都不创建。

---

## 13. 描述符导出（`export-meta`）

把登记表的字段类型翻译成 sp-migrate 存档使用的稳定 desc 文本，导出为 `versions.dat`。

```bash
sp-type export-meta --out versions.dat
sp-type export-meta --out versions.dat --dry-run
```

### 导出范围

- 只导出 **active** 类型，墓碑跳过。
- 存在 `registry/versions/<key>/<N>.json` → **每个快照一条**（`structVer = N`）。
- 没有快照 → 用当前记录生成一条（`structVer = max(currentVersion, 1)`）。
- `opaqueCpp = true` 的字段**跳过并计数**（任意 C++ 原文，不参与描述符与数据迁移）。

### 词汇表（严格白名单）

只接受三类，超出即明确失败，**绝不猜测、绝不降级为 `custom:0`**：

| 类别 | 内容 |
|---|---|
| 原子 | `u8/u16/u32/u64`、`i8/i16/i32/i64`、`f32/f64`、`bl`、`ch/ch8/ch16/ch32`、`string`、`path`，以及对应的 `sp::` / `std::` 别名（`int`→`i32`、`float`→`f32`、`double`→`f64`、`bool`→`bl`、`char`→`ch`、`std::uint32_t`→`u32`、`std::filesystem::path`→`path` 等） |
| 一层容器 | `vector` / `deque` / `list` / `flist` / `set` / `uset` / `opt` / `atomic` / `array` / `map` / `umap`（容器内层**不允许**再出现容器） |
| 自定义类型 | 字段 `type` 按 `className` / `aliases` 精确匹配登记表 → `custom:<typeId>` |

### 反查规则 R1–R5

- **R1** 字段类型精确匹配某类型的 `className` 或 `aliases` → `custom:<typeId>`。
- **R2** 命中多个类型 → `AmbiguousCustomType`（不得取第一个）。
- **R3** 无法匹配且不是原子 / 容器 → `UnresolvedCustomType`（已登记但 `typeId=0` 同样失败）。
- **R4** 含 `const` / `&` / `*` → `UnparsableTypeExpr`。
- **R5** 任一错误 → **不写文件**（退出码 1）；`check` 也会报告同样的错误：
  `描述符错误: <key>.<field> — <原因>`。

### renames（字段改名）

`export-meta` 会为**相邻已发布版本**推导改名，写入存档的 `renames`（旧名 → 新名）：

- 依据是版本快照里的字段 `objectId`（同一身份在两个版本里换了名字）。
- 只对相邻版本：第 N 版与第 N-1 版比较；首版没有上一版，`renames` 为空。
- 新增 / 删除 / 调序 / 改类型都**不**产生 rename；输出按旧名升序，保证存档确定性。
- **旧快照（T-42 之前发布）没有 `objectId`**：可正常读取与导出，但 `renames` 保守为空，
  不会猜测「同名位置」的变化。

### 其它约定

- `--dry-run` 只校验并输出统计，不建目录、不写文件。
- 成功输出形如：`已导出 N 个类型、M 个版本（跳过 opaque 字段 K 个）: <path>`。

---

## 14. Web GUI（`sp-type-gui`，只读浏览 + 受控写入）

```bash
sp-type-gui [--port 18081] [--root <项目根>]
```

默认 `root` = 当前目录，端口 `18081`；启动后浏览器打开 <http://127.0.0.1:18081>。

- **只监听回环** `127.0.0.1`，不对外暴露。
- 顶部「操作身份与理由」填写 `operator`（保存在 localStorage）与 `reason`。
- 每个写操作都可以先「预览」（`dryRun`，透传 CLI `--dry-run`）再「执行」。
- 写结果以 JSON 原样显示；失败信息来自 CLI 输出，不会重新翻译成另一套规则。
- 类型详情页底部有只读「版本差异」面板：选择 `from` / `to`（已发布快照或 `current`）后点击
  「查看差异」，展示新增 / 删除 / 改名 / 改类型 / 调序；无变化显示「无差异」，错误显示 reason。

### 14.1 只读路由

| 路由 | 内容 |
|---|---|
| `GET /` | 单页 UI（`text/html`） |
| `GET /api/status` | 工作区概览 |
| `GET /api/types` | 类型摘要列表 |
| `GET /api/types/<key>` | 类型详情（字段 / 版本 / 策略签署） |
| `GET /api/types/<key>/diff?from=<N>&to=<M\|current>` | 版本差异（T-44：新增 / 删除 / 改名 / 改类型 / 调序） |
| `GET /api/check` | 全量校验结果 |

- 只读路由仍只接受 `GET`；非 `GET` → 405；类型不存在 / 未知路径 → 404；JSON 单行。
- 版本差异：`from` 必填（正整数版本号），`to` 缺省或 `current` 表示当前工作字段；
  缺 `from`、版本号非法 / 不存在 → 400 (`InvalidArgument`)，未知类型 → 404 (`NotFound`)。
  改名 / 改类型 / 调序按字段 `objectId` 判定；`objectId == 0` 的旧快照退回按名字匹配且**不猜改名**
  （只报新增 / 删除）。响应形如
  `{"ok":true,"from":1,"to":2,"added":[],"removed":[],"renamed":[{"from":"a","to":"x"}],
  "typeChanged":[{"name":"gold","from":"i32","to":"i64"}],
  "reordered":[{"name":"a","fromIndex":0,"toIndex":1}]}`；`to=current` 时 `to` 为字符串 `"current"`。
- 请求日志写 stderr；`--help` 打印用法。
- 配置损坏会在开始监听**之前**失败，不会对外提供一个永远 500 的实例。

### 14.2 GUI 写操作

写接口是 CLI 的**继电器**：JSON → CLI argv → 进程内 `sp_type::run_cli()`，
因此写锁、`deny`、`ask` 提案/一次性令牌、签署、`check_save`、原子写与 CLI 完全同源。

| 路由 | 参数 | 等价 CLI |
|---|---|---|
| `POST /api/write/add` | `key`, `className` | `add key --class className` |
| `POST /api/write/rename` | `key`, `className`, `approve?` | `rename key --class className [--approve id]` |
| `POST /api/write/delete` | `key`, `reason`, `approve?` | `delete key --reason r [--approve id]` |
| `POST /api/write/field/add` | `key`, `name`, `type`, `defaultValue?`, `opaque?` | `field add key name --type t [--default v] [--opaque]` |
| `POST /api/write/field/remove` | `key`, `name`, `approve?` | `field remove key name --allow-drop [--approve id]` |
| `POST /api/write/field/rename` | `key`, `name`, `newName`, `approve?` | `field rename key name --new n [--approve id]` |
| `POST /api/write/field/set-type` | `key`, `name`, `type`, `approve?` | `field set-type key name --type t [--approve id]` |
| `POST /api/write/field/move` | `key`, `name`, `to`, `approve?` | `field move key name --to N [--approve id]` |
| `POST /api/write/protect/set` | `key`, `field?`, `level` | `protect set key [--field f] level` |
| `POST /api/write/protect/propose` | `key`, `field?`, `op`, `newValue?`, `reason` | `protect propose key [--field f] --op op [--new v] --reason r` |
| `POST /api/write/protect/approve` | `proposalId` | `protect approve id --by operator` |
| `POST /api/write/ratify` | `reason?` | `ratify --by operator [--reason r]` |
| `POST /api/write/version/publish` | `key`, `version` | `version publish key --version N` |
| `POST /api/write/render` | — | `render` |
| `POST /api/write/migrate` | — | `migrate` |

所有写请求都必须在 JSON 里带 `operator`；除 `render` / `ratify` 外还必须有 `reason`。
`"dryRun": true` 会追加 `--dry-run`。

### 14.3 安全模型

- 写接口只接受 `POST`，并必须带 `X-SP-Token`；token 在启动时随机生成（16 位十六进制），
  只嵌入本地页面 `window.SP_TOKEN`，不写日志。
- `Origin` 存在时必须等于 `http://127.0.0.1:<port>`；`curl` 无 `Origin` 时仍要求 token。
- `Content-Type` 必须是 `application/json`；请求体上限 64KB。
- 成功且非 `dryRun` 时向 `registry/.audit.jsonl` 追加
  `{ts, operator, action, key, field, reason, dryRun:false}`；失败与 `dryRun` 零审计。
- 该文件已在 `.gitignore` 中忽略，不入库。

## 15. 已知限制

照实列出，不粉饰。

| 限制 | 说明 |
|---|---|
| **GUI 写操作受 CLI 能力限制** | `sp-type-gui` 的写接口只转发到 `sp-type` 已有命令；没有对应 CLI 命令的操作无法在 GUI 完成（见 §14） |
| **`export-meta` 的 `renames` 受快照身份限制** | 只对 T-42 之后发布的快照（字段带 `objectId`）推导相邻版本改名；旧快照无身份，`renames` 保守为空（见 §13） |
| **service 分配器不支持 `--dry-run`** | 号段需服务端预留，无法离线预测（见 §10） |
| **`objectId` 不对外导出** | 不进生成物 / `versions.dat` / 数据路径；仅版本快照可选记录（`> 0` 才写），供推导 `renames`（见 §2） |
| **不做字节级转换** | 属于 `sp-migrate`。`sp-type` 只登记与生成 |
| **`--convert` 只做声明校验** | `field set-type --convert <Rule>` 与 `version publish --convert <f>=<Rule>` 都只登记「需要这条规则」，不执行任何转换 |
| **含逗号的类型名会破坏 X 宏** | 见下方说明，需用别名 |
| **`ids.json` 高水位随 Git 走** | `checkout` 到旧 commit 会让高水位倒退，可能重发号；`check` 只对「高水位 < 登记表最大 typeId」给**警告**（不计入失败），不阻止重发号 |
| **`ids.json` 无文件锁** | 真并发请改用服务分配器 |
| **MSVC 未实测** | 目前只在 MinGW g++ 15.2 上验证过 |

### 关于「含逗号的类型名」

`fields.inc` 的发射形式是：

```cpp
#define Xt_Player(X__) \
    X__(std::string, name, "") \
    X__(sp::i32, level, 0)
```

每个字段是 `X__(<type>, <name>, <default>)` 三个实参。若把 `std::map<std::string,int>`
直接写进 `--type`，类型里的逗号会把实参切成四个，预处理期就报参数个数不符。

**规避**：在登记表里用一个不含逗号的别名（如 `StringIntMap`），并在手写代码里
`using StringIntMap = std::map<std::string, int>;`。
（机理来自 `generator.cpp` 的发射形式与真实生成物；未单独构造编译反例。）

---

## 16. 排错速查

| 现象 | 原因 / 处理 |
|---|---|
| `specialization after instantiation` | `TypeID_t` 特化放在了 `struct T` 之后 → 按 §5.1 挪到前面（规则①） |
| 编译通过但结构描述符不完整 | `TypeDesc` 被提前包含了，SFINAE 静默退化 → 挪到 `struct T` 之后、依赖方之前（规则②） |
| `global qualification of class name is invalid before '{' token` | 片段没有在全局作用域包含，或手写了 `template<> struct ::sp::X` 形式 |
| `Sz` / `O` / `I` / `Base` 未声明 | 业务命名空间里缺 `using namespace sp;`（规则⑥） |
| `vtable for sp::Base` / `Base::fromJsonStream` 未定义 | 缺 `#include "stream-punk/StreamPunkJson.hpp"`（规则⑦） |
| `check` 退出码 3 且报「过期: generated/...」 | 生成物与登记表不一致，跑 `sp-type render` |
| `field remove` 被拒 | 必须显式带 `--allow-drop` |
| `version publish` 报「被删除但未声明 --allow-drop」 | 按提示补齐 `--allow-drop <字段>` |
| `ID 分配服务不可用` | `allocator=service` 但服务没起 → 起服务，或确认并发需求后切回 `local` |
| `未找到类型: <key>` | `key` 拼错，或该类型已是墓碑（墓碑仍占号，但多数编辑命令拒绝操作） |
| `保护策略为 deny，禁止该变更` | 策略为 deny，`--approve` 不能绕过；改回 allow / ask（`protect set`） |
| `保护策略为 ask，需要批准` | 先 `protect propose` → `protect approve <id> --by <人>`，执行命令带 `--approve <id>` |
| `策略变更未签署` | 手改过 `protection`，跑 `sp-type ratify --by <人>` |
| `service 分配器不支持 --dry-run` | 号段需服务端预留；去掉 `--dry-run` 或临时切 `local` |
| `描述符错误: <key>.<field>` | 字段类型超出词汇表；改用别名或登记自定义类型（见 §13） |
| `sp-type-gui` bind 失败 | 端口被占用，换 `--port <其它端口>` |

---

## 17. 参考

- 端到端可编译样例：[tools/sp-type-e2e/](<../tools/sp-type-e2e/>)（`inventory` 1101 / `player` 1102，嵌套字段 + `Base*` 多态往返）
- 命令实现：`tools/sp-type/src/main.cpp`（帮助文本与命令分派都在这里，是最权威的行为说明）
- 生成器：[`tools/sp-type/include/sp_type/generator.hpp`](<../tools/sp-type/include/sp_type/generator.hpp>)、`tools/sp-type/src/generator.cpp`
- 分配器：[`tools/sp-type/include/sp_type/allocator.hpp`](<../tools/sp-type/include/sp_type/allocator.hpp>)
- 保护策略：[`tools/sp-type/src/protection.cpp`](<../tools/sp-type/src/protection.cpp>)、[`include/sp_type/protection.hpp`](<../tools/sp-type/include/sp_type/protection.hpp>)
- 描述符导出：[`tools/sp-type/src/descriptor.cpp`](<../tools/sp-type/src/descriptor.cpp>)、[`include/sp_type/descriptor.hpp`](<../tools/sp-type/include/sp_type/descriptor.hpp>)
- Web GUI：`tools/sp-type-gui/src/main.cpp`、`api.cpp`（只读）、`write_api.cpp`（写接口 → `run_cli`）、`web_index.hpp`
- 运行时侧：`include/stream-punk/StreamPunk.hpp`（`typeId -> creator` 映射）、`include/stream-punk/StreamPunkVersion.hpp`（`isCustomFieldToken`）
