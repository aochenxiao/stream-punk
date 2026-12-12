<div align="center">
<img src="./logo/logo.png" alt="StreamPunk 狰流 Logo" width="320">
<h1>狰驭万流，不循旧章</h1>
<h4>C++ 定义类型，其余全自动 · 跨语言序列化 / 内存查询 / 类型治理</h4>
<p>
  <img src="https://img.shields.io/badge/C%2B%2B-20-blue" alt="C++20">
  <img src="https://img.shields.io/badge/license-MIT-green" alt="License">
  <img src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey" alt="Platform">
  <img src="https://img.shields.io/badge/AI_Skill-1_%E4%B8%BB_%2B_20_%E5%8F%82%E8%80%83-ff69b4" alt="AI Skill">
</p>
</div>

## 目录

- [一句话](#一句话)
- [为什么需要它](#为什么需要它)
- [快速开始](#快速开始)
- [四个命令行工具](#四个命令行工具)
- [核心能力](#核心能力)
- [与现有方案对比](#与现有方案对比)
- [架构：两次生成，各自独立](#架构两次生成各自独立)
- [类型治理：sp-type](#类型治理sp-type)
- [数据定义的版本控制](#数据定义的版本控制)
- [使用方式](#使用方式)
- [项目结构](#项目结构)
- [构建与测试](#构建与测试)
- [示例](#示例)
- [编译要求](#编译要求)
- [注意事项](#注意事项)
- [AI 辅助开发](#ai-辅助开发)
- [贡献与反馈](#贡献与反馈)
- [License](#license)


## 一句话

**StreamPunk 让你只在 C++ 里定义一次数据结构**，然后自动得到：二进制序列化、JSON、深拷贝、ORM SQL、7 种语言的类型代码、跨语言内存查询（SPOI）、字段级增量更新，以及一套带版本快照与保护策略的类型登记表（sp-type）。

| 你想…… | 用什么 | 上手难度 |
| --- | --- | :-: |
| C++ 里不想手写序列化 / JSON / 深拷贝 | 继承 `Base` + `UseData` 宏 | 简单 |
| 类型定义要同步给 Python / TS / Go / Java / Rust / Kotlin / JS | `sp-gen` 生成 | 简单 |
| 类型天天改，还要记录谁改了什么、能不能删字段 | `sp-type` 登记表 + GUI 工作台 | 简单 |
| 多语言之间实时查对方内存里的数据 | SPOI 查询协议 | 中等 |
| 只传变化量，省带宽、断电不丢、被拖库也不怕 | SPOI Shadow 增量 + WAL | 中等 |
| 复杂历史数据要联表统计 | ORM 生成 SQL，落库查 | 中等 |
| 开发期类型频繁变，不想每次重新生成代码 | 动态 Schema 运行时适配 | 中等 |


## 你是一个 C++ 程序员，正在写一个游戏服务端，或者一个实时协作工具，或者一个 IoT 数据网关...

这些重复代码，你不想再写了

于是你定义了一个 `Player` 结构体，有名字、等级、血量、背包...

```cpp
struct Player {
    std::string name;
    int level;
    double health;
    std::vector<std::string> items;
};
```

然后你需要：

- 存到文件 → 手写二进制序列化/反序列化
- 打日志 → 手写 `toJson()`
- 做快照回滚 → 手写深拷贝（还要处理指针循环引用！）
- 存数据库 → 手写 CREATE TABLE、INSERT、UPDATE 语句

**每加一个字段，上面五处代码都要改，漏改一处就是 Bug。**

这时候你想：**要是我只定义一次结构体，这些代码自动生成就好了。**

---

于是你使用stream-punk，搞定了这些重复劳动

而代价则是：继承 Base，一个宏

```cpp
#include <stream-punk/StreamPunk.hpp>
#include <stream-punk/StreamPunkJson.hpp>

struct Player : public Base {
    #define Xt_Player(X__) \
    X__(std::string, name, "") \
    X__(i32, level, 1) \
    X__(f64, health, 100.0) \
    X__(vector<string>, items, {})
    UseData(Player);
    UseDataJson(Player);
};
```

```cpp
int main() {
    INIT_StreamPunk();

    Player p{"Alice", 42, 88.5, {"sword", "shield"}};

    // 二进制序列化（自动处理所有字段）
    std::stringstream ss;
    O{ss} << p;
    Player p2; I{ss} >> p2;

    // JSON（自动生成）
    std::cout << p.toJson() << std::endl;

    // 深拷贝（自动追踪指针，避免循环引用）
    DeepCopier c; Player p3;
    deepCopy(c, p3, p); c.clear();
}
```

完整代码见 `examples/01-basic-cpp/`

> **关于宏和 Base 继承的说明**
>
> 你可能会想："宏是脏的，继承Base有侵入性。"——我非常理解。
>
> 这是在 **C++20** 标准下的工程选择：通过 X 宏在编译期自动生成序列化、JSON、深拷贝的全部样板代码，零运行时开销。
>
> C++26 将引入 **静态反射（static reflection）**，届时可以直接写：
>
> ```cpp
> struct Player {
>     std::string name;
>     int32_t level = 1;
>     double health = 100.0;
>     std::vector<std::string> items;
> };
> ```
>
> 而使用方式完全不变
> 
> ```cpp
> Player p{"Alice", 42, 88.5, {"sword", "shield"}};
> std::stringstream ss;
> 
> O{ss} << p;
> Player p2; 
> I{ss} >> p2;
> 
> std::cout << p.toJson() << std::endl;
> ```

>### 行业现状与痛点
>
>截至 2026 年，C++26 静态反射仅在 **GCC 16+** 中有实验>性实现。  
>而 **Clang 22.1.8** 以及 **MSVC 2026** 尚未落地。  
>预计 **2029 年之前**，整个 C++ 生态都将处于这一漫长的过>渡阶段。
>
>而这三年恰好是 **AI** 在 **Coding** 方面发展的黄金关键>期：  
>当其他语言，凭借强大的动态特性与 **AI** 形成无缝实时交互>时，**C++** 显得有些被动。  
>使用 **StreamPunk**，借助 **SPOI** 协议让 **AI** 与 >**C++** 程序建立高效的实时交互机制。
>
>StreamPunk **无反射版** 是当前最为稳健的过渡方案。  
>我目前正在积极推进**基于静态反射的零侵入实现**。
>
>#### 反射版快速体验（需要 WSL2 + GCC 16）
> 通过 CMake：
>
> ```bash
> cmake -DBUILD_SP26_REFLECTION=ON -DBUILD_EXAMPLES=ON ..
> cmake --build . --target all-sp26-tests
> cmake --build . --target sp26-example
> ```
>
> **核心设计：** 零宏（无 `UseData`/`DH`）、零侵入（无 `Base` 继承）、二进制兼容现有 StreamPunk 格式。  
> 类型注册从几十行宏缩减为一行 `SP_REFLECT(Name, member1, member2, ...)`，等 GCC `nonstatic_data_members_of` 修复后这一行也将移除。

---

后来你的 C++ 服务端跑起来了，策划同学写了个 Python 脚本，想读取玩家数据做数据分析。

Python 脚本要读数据，总不能手写两份类型吧？

于是你面临选择：

1. **用 Protobuf/FlatBuffers**：先写 `.proto` 文件，然后生成 C++ 和 Python 代码——但是你已经在 C++ 里定义好结构体了，还要再维护一份 `.proto`？而且 JSON、深拷贝、ORM 它不管啊。

2. **写 HTTP 接口**：给每个查询需求写一个接口——"查所有等级>10的玩家"、"查血量低于50的玩家"、"按分数排序取前10"... 需求天天变，接口天天加。

3. **发整个对象列表**：每次查询把所有玩家序列化成 JSON 发过去，Python 自己过滤——数据量大了卡成 PPT，带宽爆炸。

这时候你想：

**能不能 C++ 定义好类型，Python/TypeScript/Go/Java 自动获得一模一样的类型定义？而且不用我手写接口，Python 就能直接"查"我内存里的数据？**

---

于是，你使用StreamPunk，用一条命令，就同步了七门编程语言的类型！

你在C++ 这边定义好类型后，**只需两步**：

```bash
# 1. 编译运行元数据提取器 → 生成类型信息文件
# 2. 一键生成 Python 代码
sp-gen -t py-meta -p ./data.py
```

然后 Python 端：

```python
from data import Player

# 和 C++ 一模一样的结构体，类型安全
p = Player(name="Alice", level=42, health=88.5, items=["sword", "shield"])
print(p.to_json())  # 同样支持 JSON
```

**支持的语言：**
<p align="left">
  <img src="https://img.shields.io/badge/-Python-3776AB?style=flat&amp;logo=python&amp;logoColor=white" alt="Python">
  <img src="https://img.shields.io/badge/-TypeScript-3178C6?style=flat&amp;logo=typescript&amp;logoColor=white" alt="TypeScript">
  <img src="https://img.shields.io/badge/-JavaScript-F7DF1E?style=flat&amp;logo=javascript&amp;logoColor=black" alt="JavaScript">
  <img src="https://img.shields.io/badge/-Go-00ADD8?style=flat&amp;logo=go&amp;logoColor=white" alt="Go">
  <img src="https://img.shields.io/badge/-Rust-000000?style=flat&amp;logo=rust&amp;logoColor=white" alt="Rust">
  <img src="https://img.shields.io/badge/-Java-ED8B00?style=flat&amp;logo=openjdk&amp;logoColor=white" alt="Java">
  <img src="https://img.shields.io/badge/-Kotlin-7F52FF?style=flat&amp;logo=kotlin&amp;logoColor=white" alt="Kotlin">
</p>

改了 C++ 类型？重跑 `sp-gen`，所有语言自动同步——哪漏改了编译直接报错，不会等到运行时才出问题。

**用法举例：C++ 服务端 + 多语言客户端，类型定义一份维护，全语言自动同步。**

---

那么，我们能不能像查数据库一样，直接查内存里的对象呢？

现在 Python 能发数据给 C++ 了，但反过来呢？

Python 想查："所有等级>10、分数前5的玩家名字"。

如果每次都把所有玩家对象全量序列化发过去：

- 1000 个玩家还好，10 万个玩家呢？
- 只需要 5 个结果，却要传 10 万个对象的全量数据？
- 而且 C++ 内存里明明已经有这些数据了，为什么不能直接在那边查完只返回结果？

于是你想："要是能像查数据库一样，查内存里的对象就好了，直接发查询请求过去，对方查完返回结果就行。"

**这就是 StreamPunk 的内存查询功能——SPOI。**

---

### SPOI——二进制查询协议，就可以实现直接查内存，以及操作数据（增删改）的功能

SPOI（StreamPunk Operation Instruction）是 StreamPunk 的查询协议。

相当于把 C++20 的 `<ranges>` 操作装进了二进制流——35 个操作码，filter、sort、select、take、distinct、count、reduce、group... 应有尽有。

但请不要将它当做数据库看待，它的操作思路是围绕于对象来进行的，更贴近于编程的数据结构的思路。

**Python 端构建查询（类型安全，链式调用）：**

```bash
sp-gen -t spoi-py -p ./spoi_builder.py  # 生成查询 Builder
```

```python
from spoi_builder import SpoiQuery, Cmp, SpoiTestPlayer as P

# 查：等级>10，按分数降序，取前5名的名字
query = SpoiQuery("Player") \
    .filter_i32(P.level, Cmp.GT, 10) \
    .sort(P.score, ascending=False) \
    .take(5) \
    .select(P.name) \
    .build()  # → 返回 bytes，通过 TCP/WebSocket 发给 C++

# 发送 query... 接收 result_bytes...
```

**C++ 端（或者任何其他语言！）接收并执行：**

```cpp
// 收到 query 字节流，直接在内存玩家列表上执行
SpoiExecutor exec;
auto result = exec.execute(playersList, queryBytes);
// 把 result 发回 Python——只包含5个名字，极小的数据量
```

**重点是：任何语言都可以当查询方，任何语言都可以当被查询方。**

**Python 查 C++、TypeScript 查 Go、Java 查 Rust... 统统可以，全程只传二进制指令和结果，不需要共享内存，不需要序列化整个对象图。**

但 SPOI 也不是万能的。假设运营同学找过来："帮我查一下上个月所有充值超过100块、等级在30级以上、并且上周登录过的玩家，按充值金额排序，导出成 Excel。"

这种跨时间范围、多表联查、聚合统计的需求，总不能把所有历史数据都塞在内存里吧？还是 SQL 更擅长。

这时候， StreamPunk 还自带 ORM——自动生成 SQL 建表和 CRUD 语句，你可以把数据同步到 MySQL，想怎么查就怎么查：

```cpp
    // ORM（自动生成 SQL 建表和 CRUD 语句）
    // 内存里实时操作用 SPOI，需要复杂查询、历史统计的时候，
    // 自动生成 SQL 把数据同步到 MySQL，想怎么查就怎么查
    Player::sqlCreateTable();    // 自动建表
    Player::sqlInsert(p);        // 自动生成 INSERT
```

SPOI 适合查内存里的实时数据（在线玩家、排行榜、当前房间状态），ORM 适合查跨时间范围的历史数据——两个工具各有所长，配合着用就行。

**跨语言 SPOI 实时查询——内存即数据库，直接查，比 NoSQL 还快。**

> 完整代码见  
> `examples/08-spoi-cross-lang/`  
> `examples/09-spoi-cross-lang-all/`

---

### 可是当字段改了一点点，没必要传整个对象吧？

比如，玩家捡了一把剑，血量+10，名字改成了"Bob"... 你真的需要把整个 `Player` 对象重新发一遍吗？

如果是实时协作编辑器，10 个人同时改文档，每次都发全量文档？那也太蠢了。

这时候你需要：**只发变更的部分。**

- 名字改了 → SET name = "Bob"
- 血量加了 → ADD health = 10
- 背包多了东西 → APPEND items = "sword"

但是手写这些增量指令？又回到了青铜段位的烦恼——每个字段都要手写，漏了就是 Bug。

---

### StreamPunk的解决方法：Shadow 模式——像操作普通对象一样写代码，自动生成增量指令

C++ 端：

```cpp
#include <stream-punk/StreamPunkSPOIShadow.hpp>

std::stringstream deltaStream;
auto shadow = sp::spoi(player, deltaStream);  // 套个代理

shadow.name = "Bob";              // 自动记录 SET name
shadow.health += 10;              // 自动记录 ADD health
shadow.items.append("sword");     // 自动记录 APPEND items
// shadow 析构时，所有增量指令自动写入 deltaStream
// 把 deltaStream 发给其他客户端，对方应用同样的增量即可
```

跨语言也一样——Python/TS/Go 端用 `SpoiUpdate` builder 构建更新指令，发给 C++ 执行，字段级增量更新，带宽占用极小。

---

![五子棋双人对战演示](../examples/12-gomoku/show/show_gomoku.gif)

> 五子棋双人对战，C++ 服务端 + React 前端，StreamPunk 二进制序列化实时同步 —— 总共不到 400 行代码。  
> 等你看完本文，这种小程序不过是顺手的事。

---

有一天半夜三点，你被运维的电话吵醒：机房跳闸，服务器断电重启了。

你赶紧登上去一看，坏了，上次全量存盘是凌晨零点，现在三点，这三个小时的玩家数据全丢了。  
论坛上已经炸锅，充了几万块的大佬回档到三小时前，骂声一片。  
全量存盘太慢了，10 万玩家序列化一次要好几秒，你总不能每分钟全量存一次吧，卡得玩家动都动不了。

但是用StreamPunk的增量更新就简单了：

- 启动时先做一次全量序列化，写入 `snapshot.bin`（基准快照）
- 运行中所有数据变更产生的增量指令，直接 append-only 追加写入 `delta.bin`
- 追加是顺序写，极快，几乎不影响游戏帧率
- 断电重启后，先读 `snapshot.bin` 恢复基准，再依次重放 `delta.bin` 里的增量——最多只丢最后几条没刷盘的，几毫秒的数据，玩家根本感知不到
- 每隔几个小时做一次新的全量快照，清空旧的增量文件，控制大小

这就是 WAL 预写日志模式，StreamPunk 的增量更新天然就是干这个的，几行代码就搞定了断电安全。

---

后来又过了俩月，更糟的事发生了：服务器被黑客入侵，拖走了硬盘上所有数据。

你吓得一身冷汗——玩家数据要是泄露了，这游戏就别开了。  
结果等安全团队分析完，你松了一口气：黑客拖走的是 `delta.bin`，里面全是 `ADD health = +30`、`SET name = "Bob"`、`APPEND items = "sword"` 这样的相对操作，根本没有任何绝对值。

原来你早就听了建议，把全量快照 `snapshot.bin` 加密后备份在离线存储服务器上，线上机器只留了增量日志。**没有最初的全量基准数据，就算拿到了所有增量，也根本还原不出任何玩家的真实状态。**  
血量原本是 10 还是 100？不知道。  
名字原来是什么？不知道。  
背包里原本有什么？不知道。  
一堆 `+30`、`-5` 没有任何意义。

增量更新天然只存变化量，相当于自带了一层弱保护。

---

前面说的都很好，但有个问题：开发阶段类型天天加字段、改结构，每次改完 C++ 都要重跑 sp-gen，然后 Python/TS/Go 客户端全都要重新拉代码、重新编译、重新部署。

### StreamPunk的动态 Schema 模式——类型不用预生成，运行时自动适配

C++ 端：

```cpp
std::string schemaJson = buildAllSchemas();  // 一键导出所有类型的 Schema JSON
// 通过 WebSocket 发给所有已连接的客户端
```

Python 端（不需要预生成任何代码！）：

```python
registry.load_schema(schema_json)  # 收到 Schema，运行时直接加载
reader = SpReader(data_bytes, registry)
obj = reader.read_any()  # 直接读出对象，自动适配新字段
print(obj.name, obj.level, obj.new_field)  # 新字段自动有了
```



## 为什么需要它

**C++ 里定义一个结构体，代价远不止一个结构体。** 存盘要写二进制序列化，打日志要写 `toJson()`，做快照回滚要写深拷贝（还得处理指针循环引用），落数据库要写 CREATE TABLE 和 CRUD。每加一个字段，这些地方全都要改，漏一处就是 Bug。

```cpp
struct Player : public Base {
    #define Xt_Player(X__) \
    X__(std::string, name, "") \
    X__(i32, level, 1) \
    X__(f64, health, 100.0) \
    X__(vector<string>, items, {})
    UseData(Player);
    UseDataJson(Player);
};

int main() {
    INIT_StreamPunk();
    Player p{"Alice", 42, 88.5, {"sword", "shield"}};

    std::stringstream ss;
    O{ss} << p;            // 二进制序列化
    Player p2; I{ss} >> p2;

    std::cout << p.toJson();          // JSON
    DeepCopier c; Player p3;          // 深拷贝（自动追踪指针）
    deepCopy(c, p3, p); c.clear();
}
```

**其他语言要读这份数据时**，不必再维护一份 `.proto`，也不必为每个查询写一个 HTTP 接口：

```bash
sp-gen -t py-meta -p ./data.py     # 一条命令，Python 拿到一模一样的类型
```

**要查 C++ 内存里的实时数据时**，不必把整个对象图序列化发过去——发一条二进制查询指令，对面查完只回结果：

```python
query = SpoiQuery("Player") \
    .filter_i32(P.level, Cmp.GT, 10) \
    .sort(P.score, ascending=False) \
    .take(5) \
    .select(P.name) \
    .build()          # bytes → TCP / WebSocket 发给 C++，只回 5 个名字
```

**只改了一个字段时**，也不必重发整个对象：

```cpp
auto shadow = sp::spoi(player, deltaStream);
shadow.name = "Bob";              // 自动记录 SET name
shadow.health += 10;              // 自动记录 ADD health
shadow.items.append("sword");     // 自动记录 APPEND items
```

这就是 StreamPunk 的三层价值：**同一份类型定义，向下管住 C++ 的样板代码，向外同步到 7 种语言，向上提供内存级查询与增量同步。**

> 关于宏与继承：这是 C++20 下的工程折中，X 宏在编译期展开，零运行时开销。
> C++26 的静态反射版已经在 `examples/26-reflection/` 与 `include/stream-punk-reflection/` 里，
> 用 `-DBUILD_SP26_REFLECTION=ON` 打开（需要 GCC 16+）。等编译器生态跟上，宏会退场。

## 快速开始

### 依赖

- CMake 3.20+
- vcpkg（manifest 模式，自动装 doctest / cxxopts 等）
- MSVC 2022 / GCC 12+ / Clang 16+
- Node.js 仅在你修改 Web 前端时需要

### 编译

```bash
git clone https://github.com/jinyunnuan/stream-punk.git
cd stream-punk
vcpkg install

cmake -B build -S . \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DBUILD_EXAMPLES=OFF -DBUILD_TESTS=OFF
cmake --build build --config Release
```

PowerShell 里写成 `-DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"`。
不传 toolchain 时 CMake 找不到 vcpkg 装的依赖。

产物位置（Visual Studio 生成器多一层 `Release/`，Ninja / Make 没有）：

| 产物 | 路径 |
| --- | --- |
| `sp-type` | `build/tools/sp-type/Release/sp-type.exe` |
| `sp-type-gui` | `build/tools/sp-type-gui/Release/sp-type-gui.exe` |
| `sp-migrate` | `build/tools/sp-migrate/Release/sp-migrate.exe` |
| `sp-gen` | `build/Release/sp-gen.exe` |

### 第一条命令：建一个类型

```bash
mkdir demo && cd demo
sp-type init
sp-type add player --class game::Player
sp-type field add player name  --type std::string --default '""'
sp-type field add player level --type sp::i32      --default 0
sp-type render
sp-type check
sp-type version publish player --version 1
```

`generated/` 下会得到 `player.fields.inc`、`player.typedesc.inc`、`player.typeid.inc`、`registry.gen.hpp`，按 `docs/sp-type-guide.md` 的写法接进你的 C++ 结构体即可。

### 打开图形工作台

```bash
sp-type-gui --root D:/path/to/your/scheme --port 18083
# 浏览器打开 http://127.0.0.1:18083
```

工作台是给**人**用的操作台：左栏方案列表、中间字段编辑（拖拽排序、拖拽列宽）、右侧提案与版本。Agent 走命令行走 MCP/CLI，两边改的是同一份 `registry/`。

> `--port` 不写时默认 18081；该端口常被其它服务占用，建议显式指定。

## 四个命令行工具

| 工具 | 职责 | 典型命令 |
| --- | --- | --- |
| `sp-type` | 类型登记表：身份、字段、版本、保护策略、生成物 | `sp-type add / field add / render / check / version publish` |
| `sp-gen` | 跨语言代码生成：读元数据，产出 7 种语言代码 | `sp-gen -t py-meta -p ./data.py` |
| `sp-type-gui` | 本地 Web 工作台 + HTTP/JSON 接口 | `sp-type-gui --root . --port 18083` |
| `sp-migrate` | 旧数据按版本快照迁移 | `sp-migrate --help` |

三个工具的边界很重要：

- `sp-type` 管**类型定义**，改的是 `registry/`（`types/*.json`、`versions/*.json`、`config.json`）。
- `sp-gen` 管**代码生成**，只读元数据，不碰登记表。
- `sp-migrate` 管**数据迁移**，读的是版本快照。

## 核心能力

| 能力 | 说明 | 适用场景 |
| --- | --- | --- |
| **二进制序列化** | 紧凑小端序，多语言互通，指针身份追踪 | 网络传输、全量快照 |
| **JSON 互转** | 自动 `toJson` / `fromJson` | 调试、日志、REST 对接 |
| **深拷贝** | 自动处理 `shared_ptr` / `weak_ptr` / `unique_ptr` / 裸指针，避免循环引用 | 快照、状态回滚 |
| **跨语言代码生成** | C++ 类型 → TS/JS/Py/Go/Rust/Java/Kotlin | 客户端类型同步 |
| **SPOI 内存查询** | 36 个操作码，filter/sort/select/take/distinct/count/reduce/group… | 实时排行榜、在线玩家、房间状态 |
| **增量更新（Shadow）** | 字段级 SET/ADD/APPEND/REMOVE，配合快照即 WAL | 状态同步、协作编辑、断电恢复 |
| **动态 Schema** | 运行时加载 Schema，不预生成代码 | 开发期、对接未知设备 |
| **ORM SQL** | 自动生成建表与 CRUD | 历史统计、联表查询 |
| **类型治理（sp-type）** | typeId 分配、墓碑不复用、版本快照、字段保护策略、审计 | 多人协作、长周期项目 |

## 与现有方案对比

| 能力 | StreamPunk | Protobuf | FlatBuffers | cereal |
| --- | :---: | :---: | :---: | :---: |
| 二进制序列化 | ✅ | ✅ | ✅ | ✅ |
| JSON 互转 | ✅ | ✅ | ✅ | ✅ |
| 深拷贝（对象身份追踪） | ✅ | ❌ | ❌ | ❌ |
| 编译期类型描述符 | ✅ | ❌ | ✅ | ❌ |
| ORM 自动建表 / CRUD | ✅ | ❌ | ❌ | ❌ |
| 内存管道式查询（36 操作码） | ✅ | ❌ | ❌ | ❌ |
| 跨语言代码生成 | ✅ 7 种前端语言 | ✅ 主流 | ✅ 主流 | ❌ |
| 类型登记 / 版本快照 / 字段保护 | ✅ | ⚠️ 仅 schema 版本 | ⚠️ | ❌ |
| 零外部依赖 | ✅ | ❌ | ❌ | ✅ |
| Header-only | ✅ | ❌ | ✅ | ✅ |
| 在 C++ 中直接定义类型 | ✅ | ❌ | ❌ | ✅ |

## 架构：两次生成，各自独立

```mermaid
flowchart TD
    subgraph 一["① 类型定义与登记"]
        A["C++ 结构体（UseData 宏）"] --> B["sp-type add / field add"]
        B --> C["registry/types/*.json<br/>registry/versions/*.json"]
        C --> D["sp-type render"]
        D --> E["generated/*.inc + registry.gen.hpp"]
    end
    subgraph 二["② 跨语言生成"]
        F["元数据提取器（#include 你的类型头文件）"] --> G["temp/stream-punk-meta.bin"]
        G --> H["sp-gen（预编译二进制）"]
        H --> I["7 种语言：类型 / SPOI Builder / 执行器注册表"]
    end
    E --> A
```

两条主线各自独立：

1. **类型定义线**：`sp-type` 维护登记表，`render` 产出 C++ 侧片段（typeId、描述符、字段定义），保证身份稳定、版本可追溯。
2. **代码生成线**：元数据提取器读取真实 C++ 类型，产出 `.bin`；`sp-gen` 只读 `.bin` 生成各语言代码。

**关键点：`sp-gen` 是预编译二进制，不会随类型变更重编译。** 需要重编译的只有元数据提取器（它 `#include` 了你的类型头文件）。元数据由 C++ 编译器生成，所以只要代码编译通过，元数据就不会出现文本解析器那种"解析错但没人发现"的问题。

## 类型治理：sp-type

多人协作、长周期项目里，"结构体定义"迟早会变成"谁在什么时候把哪个字段改成了什么"的问题。`sp-type` 把这件事变成可审计的数据：

1. **身份**：每个类型有 `typeId`，每个字段有 `objectId`；删掉的类型和字段进墓碑，**ID 永不复用**。
2. **改名不迁移数据**：改类名时 `key` / `typeId` 不变，旧类名进 `aliases`，老数据照样能读。
3. **版本是显式的**：`field add` 只改当前工作字段，要冻结成版本必须 `version publish`。版本快照不可变。
4. **删字段要理由**：`field remove` 不加 `--allow-drop` 一律拒绝。
5. **保护策略**：类型或字段可以设 `allow` / `ask` / `deny`。`ask` 的变更必须先 `protect propose`，再由人 `protect approve` 拿到一次性令牌。
6. **审计**：所有写操作都走同一条路径（拼 JSON → 调 CLI 子进程），留下 operator / reason。
7. **可自检**：`sp-type check` 校验 typeId 唯一、key 唯一、墓碑不复用、生成物是否最新（有问题退出码 3）。
8. **试运行与机器可读**：所有写命令支持 `--dry-run`，全局 `--json` 输出机器可读结果。

除了命令，也可以用 `sp-type-gui` 打开工作台：拖拽字段排序、拖拽列宽、提案审批都在图形界面里做，改的是同一份 `registry/`。

完整命令与规则见 [`docs/sp-type-guide.md`](./docs/sp-type-guide.md)。

## 数据定义的版本控制

"版本控制"在 StreamPunk 里分两层，各自解决不同的问题，不要混用：

| 层 | 管什么 | 做什么 | 工具 |
| --- | --- | --- | --- |
| 类型定义 | 结构体长什么样 | 记录字段增删改、冻结快照、约束谁能改 | `sp-type` |
| 数据本体 | 已经写进磁盘/网络的字节 | 把旧结构的数据读成新结构 | `StreamPunkVersion.hpp` + `sp-migrate` |

### 第一层：类型定义版本（sp-type）

登记表分两部分：

- `registry/types/<key>.json` —— **工作副本**，`field add` / `field rename` / `field set-type` 改的是它。
- `registry/versions/<key>/<N>.json` —— **已发布快照**，只追加、不覆盖。

字段编辑**不会**自动升版本，必须显式发布：

```bash
sp-type version preview player --from 1   # 看清将发生什么
sp-type version publish player --version 2
```

`version preview` 会直接告诉你两类影响：

```text
将填默认值（新增字段）: level
将丢弃（删除字段，需要 --allow-drop）: old_flag
```

`publish` 在写盘前做五条校验，任一失败都不落文件：

1. 版本号必须连续（首次为 `1`，之后必须等于「最新 + 1」）。
2. 父版本必须存在（首次发布的 `parentVersion` 为 `0`）。
3. 相对父版本删掉的字段，必须逐个出现在 `--allow-drop` 里。
4. 字段类型变化必须有内置安全转换（如整数加宽），或写在 `--convert <field>=<Rule>` 里。
5. 声明了 `--allow-drop` / `--convert` 但没有对应变化，只警告，不失败。

几个容易踩的点：

- **改名不需要声明**——同位置、同类型、同默认值的旧名 → 新名会被识别成改名。但**改名同时改类型或默认值会退化成“删一个 + 加一个”**，这时就得 `--allow-drop`。
- **快照不可变**——发布后再改字段只是改工作副本，历史版本不受影响，下一次发布才是 `N+1`。
- **身份永不复用**——`typeId` 和字段 `objectId` 进了墓碑就不再分配，所以老数据不会读到错误的新类型。
- **改类名不动身份**——`key` / `typeId` 不变，旧类名进 `aliases`，因此不需要迁移数据。
- **工作副本有未发布改动是正常状态**——`sp-type check` 只提示，不算失败；它校验的是 `currentVersion` 与最新快照是否一致、`typeId` 是否唯一、生成物是否最新。

### 第二层：数据本体版本（StreamPunkVersion）

类型定义改了，磁盘上的老数据还在。`StreamPunkVersion.hpp` 用数据头里的 `structVer` 标记结构版本，并提供双向迁移：

```cpp
#include "stream-punk/StreamPunkVersion.hpp"

// V1Player（structVer=1）→ V2Player（structVer=2），也支持反向
```

`examples/22-version-evolution/` 覆盖了全套变更：加字段、删字段、字段改名、数值加宽/收窄、容器元素换算、`optional` 成员。

迁移规则由登记表导出，交给 `sp-migrate` 使用：

```bash
sp-type export-meta --out versions.dat   # 把字段类型翻译成稳定的 desc 文本
```

### 登记表自身格式的迁移

登记文件格式也有版本（当前 `schemaVersion 2`）。兼容策略是"读 v1 + v2，写总是 v2"，需要批量升级时：

```bash
sp-type migrate --dry-run   # 只报告计划
sp-type migrate             # v1 → v2
sp-type render              # 更新生成物
```

`migrate` 的保证：迁移前全量预检（登记表本身有错就一个文件都不写）、幂等（已是 v2 的不重写）、按文件名排序保证输出稳定。

**一句话总结：`sp-type` 管"定义怎么变、谁批准的、变过哪些版本"，`StreamPunkVersion` + `sp-migrate` 管"老数据怎么读成新结构"。**

## 使用方式

| 场景 | 一句话 |
| --- | --- |
| 纯 C++ | 继承 `Base`，`UseData` 宏，完事 |
| C++ 服务端 + 多语言客户端 | 跑 `sp-gen`，自动生成各语言代码 |
| 跨语言实时查询 | 构建 SPOI 指令，发二进制流过去查 |
| 字段级增量更新 | Shadow 代理，自动生成 SET/ADD/APPEND |
| 类型频繁变化 | 发 Schema JSON，运行时动态适配 |
| 类型要多人协作治理 | `sp-type` 登记表 + 工作台 |

### 纯 C++ 项目

见上面的 `Player` 示例，完整代码在 `examples/01-basic-cpp/`。

### C++ 跨语言（预生成代码模式）

```text
1. C++ 端用 UseData 宏定义类型
2. 编译运行元数据提取器 → temp/stream-punk-meta.bin
3. sp-gen -t <语言> -p <输出路径>
4. 复制 runtimes/<语言>/ 下的运行时文件到目标项目
5. 目标语言 import 使用，编译期类型检查
```

| 语言 | 生成命令 | 运行时目录 |
| --- | --- | --- |
| TypeScript | `sp-gen -t ts -p ./data.ts` | `runtimes/ts/` |
| JavaScript | 由 TS 生成后编译为 JS | `runtimes/js/` |
| Python | `sp-gen -t py-meta -p ./data.py` | `runtimes/py/` |
| Java | `sp-gen -t java-meta -p ./Data.java` | `runtimes/java/` |
| Go | `sp-gen -t go-meta -p ./data.go` | `runtimes/go/` |
| Rust | `sp-gen -t rust-meta -p ./data.rs` | `runtimes/rust/` |
| Kotlin | `sp-gen -t kotlin-meta -p ./Data.kt` | `runtimes/kotlin/` |

**跨语言类型映射：**

| C++ | TS / JS | Python | Java | Go | Rust | Kotlin |
| --- | --- | --- | --- | --- | --- | --- |
| `i32` | number | int | int | int32 | i32 | Int |
| `i64` | bigint | int | long | int64 | i64 | Long |
| `f64` | number | float | double | float64 | f64 | Double |
| `string` | string | str | String | string | String | String |
| `vector<T>` | Array&lt;T&gt; | list[T] | ArrayList&lt;T&gt; | []T | Vec&lt;T&gt; | MutableList&lt;T&gt; |
| `map<K,V>` | Map&lt;K,V&gt; | dict | HashMap&lt;K,V&gt; | map[K]V | HashMap&lt;K,V&gt; | MutableMap&lt;K,V&gt; |
| `optional<T>` | T \| null | Optional[T] | T（可空） | *T | Option&lt;T&gt; | T? |

### 跨语言 SPOI 查询

任何语言都能构建查询指令，任何语言都能作为被查询方执行，全程只传二进制字节流：

```python
# 生成查询 builder
# sp-gen -t spoi-py -p ./spoi_builder.py
from spoi_builder import SpoiQuery, Cmp, SpoiTestPlayer as P

query = SpoiQuery("Player") \
    .filter_i32(P.level, Cmp.GT, 10) \
    .sort(P.score, ascending=False) \
    .take(5) \
    .build()
```

```python
# 作为被查询方：生成执行器注册表并复制运行时
# sp-gen -t spoi-py-exec -p ./registry.py
from registry import TYPE_REGISTRY
from spoi_executor import SpoiExecutor

result = SpoiExecutor(TYPE_REGISTRY).execute(players, instruction_bytes)
```

完整代码见 `examples/07-spoi/`、`examples/08-spoi-cross-lang/`、`examples/09-spoi-cross-lang-all/`。

### 增量更新（Shadow 模式）

```cpp
#include <stream-punk/StreamPunkSPOIShadow.hpp>

std::stringstream delta;
auto shadow = sp::spoi(player, delta);
shadow.name = "Bob";            // SET
shadow.health += 10;            // ADD
shadow.items.append("sword");   // APPEND
// shadow 析构时写入 delta，发给对端应用
```

配合"全量快照 + 增量日志"，就是一套 WAL：断电重启先读快照再重放增量，最多丢最后几条未刷盘的记录。增量只存相对值，拖走日志也还原不出原始数据。

完整代码见 `examples/06-shadow-delta/`、`examples/17-wal-persistence/`。

### 动态 Schema

```text
C++ 端：buildAllSchemas() → 发送 Schema JSON
客户端：registry.load_schema(json) → reader.read_any()
```

| 场景 | 预生成代码 | 动态 Schema |
| --- | --- | --- |
| C++ 加字段 | 重跑 sp-gen，重新编译客户端 | 重发 Schema，自动适配 |
| 类型安全 | 编译期 | 运行时 |
| 适用阶段 | 生产环境 | 开发调试、对接未知设备 |

完整代码见 `examples/03-dynamic-schema/`。

## 项目结构

```text
include/stream-punk/        Header-only 核心库
include/stream-punk-reflection/  C++26 反射版（可选）
tools/
  sp-type/                  类型登记表 CLI
  sp-type-gui/              本地工作台（C++ HTTP 服务 + React 前端，构建时内嵌）
  sp-gen/                   跨语言代码生成器
  sp-migrate/               版本迁移
runtimes/                   7 种语言的运行时文件（只含运行时本身）
examples/                   24 个场景示例
test/                       C++ 单元测试
  runtimes/                 各语言运行时测试（脚本驱动，非构建依赖）
docs/                       架构、指南、性能、部署文档
skills/                     AI 技能：1 个主 SKILL.md + 20 份 references
registry/                   demo 方案的登记表数据
scripts/                    setup / run-all / export-source / run-runtime-tests
```

| 目录 | 用途 |
| --- | --- |
| `include/stream-punk/` | 复制到你项目即可用的头文件库 |
| `tools/sp-gen/` | 读元数据 `.bin`，产出各语言代码 |
| `tools/sp-type/` | 类型身份、版本、保护策略 |
| `runtimes/` | 各语言运行时，手动复制到目标项目 |
| `skills/` | AI 助手用的技能文档（`SKILL.md` 为路由表） |
| `examples/` | 从纯 C++ 序列化到多语言微服务、图形化联机示例 |
| `docs/` | 面向人的长文档：[教程](./docs/tutorial.md)、[架构](./docs/ARCHITECTURE.md)、[部署](./docs/DEPLOYMENT.md)、[性能](./docs/PERFORMANCE.md)、[sp-type 指南](./docs/sp-type-guide.md) |

## 构建与测试

### 编译测试

```bash
cmake -B build -S . \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DBUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

测试的临时目录落在各测试可执行文件所在目录的 `./temp` 下（例如 `build/tools/sp-type/temp`），
不读写系统临时目录——在不允许写 `%TEMP%` 的机器或容器里也能跑。需要换位置时设 `SP_TEST_TEMP_ROOT`。

### 各语言运行时测试

```powershell
pwsh scripts/run-runtime-tests.ps1                 # 缺工具链的语言自动跳过
pwsh scripts/run-runtime-tests.ps1 -Only py,java   # 只跑指定语言
```

这些测试历史上是手写的，部分用例的断言停留在旧 API 上，脚本默认跳过它们并列出原因，详见 [`test/runtimes/README.md`](./test/runtimes/README.md)。

### 打开全部选项

| 选项 | 默认 | 说明 |
| --- | :-: | --- |
| `BUILD_TOOLS` | ON | 编译 `sp-gen` |
| `BUILD_EXAMPLES` | ON | 编译全部示例 |
| `BUILD_TESTS` | OFF | 编译 C++ 测试 |
| `BUILD_SP26_REFLECTION` | OFF | C++26 反射版，需要 GCC 16+ |
| `STREAM_PUNK_ENABLE_INSTALL` | ON | 生成 install / export 规则 |

### 修改 Web 前端

构建产物已内嵌进 `tools/sp-type-gui/src/web_index.hpp`，普通 C++ 构建不需要 Node.js。只有改前端时才需要：

```bash
cd tools/sp-type-gui/client
npm ci
npm run build
node scripts/inline-to-hpp.mjs   # 重新生成 web_index.hpp
```

前端 HTML 会被拆成多段 raw string 内联——MSVC 对单个字符串字面量有大小上限，整块内联会编译失败。

## 示例

`examples/` 下 24 个示例，分三类：

| 类型 | 示例 | 看点 |
| --- | --- | --- |
| 控制台（无外部依赖） | `01-basic-cpp`、`04-json`、`05-orm`、`06-shadow-delta`、`07-spoi`、`11-pod-demo`、`17-wal-persistence`、`18-iot-sensor`、`19-leaderboard`、`20-microservice-mesh`、`21-string-delta`、`22-version-evolution` | 各项能力的最小可运行样例 |
| 跨语言 | `02-cpp-to-ts`、`03-dynamic-schema`、`08-spoi-cross-lang`、`09-spoi-cross-lang-all` | 代码生成与 SPOI 互查 |
| 图形化联机 | `10-game`、`12-gomoku`、`13-whiteboard`、`14-tank-battle`、`15-restaurant`、`16-collab-editor`、`07-full-stack` | C++ 服务端 + 前端 SPA 实时同步 |
| C++26 反射 | `26-reflection` | 零宏、零侵入的类型定义（需 `-DBUILD_SP26_REFLECTION=ON` + GCC 16+） |

图形化示例的通用跑法：

```bash
cmake --build build --config Release --target <server-target>
./build/examples/<示例>/server/Release/<server>.exe    # 终端 1
cd examples/<示例>/client && npm ci && npm run dev     # 终端 2
```

端口、目标名、多人测试方法见 [`docs/tutorial.md`](./docs/tutorial.md)。

## 编译要求

| 项 | 要求 |
| --- | --- |
| C++ 标准 | C++20 及以上（推荐 C++23） |
| 编译选项 | 必须启用 RTTI |
| 已验证编译器 | MSVC 2022、GCC 12+、Clang 16+ |
| CMake | 3.20+ |
| vcpkg | manifest 模式，自动安装 doctest / cxxopts |

各语言运行时最低版本：

| 语言 | 最低版本 |
| --- | --- |
| TypeScript | 5.x（需 `tsc`） |
| JavaScript | Node.js 18+ |
| Python | 3.10+ |
| Java | JDK 17+ |
| Go | 1.21+ |
| Rust | 1.75+ |
| Kotlin | 1.9+ |

其他约束：当前只支持同端序（小端序）架构间互通；所有源文件使用 UTF-8（无 BOM）。

## 注意事项

### 初始化与全局变量

- 程序启动时必须调用一次 `INIT_StreamPunk()`
- 不要修改 `all_custom_creator_pfn`、`typeInfo2TypeID` 这两个全局变量

### 类型定义

- 自定义类型必须直接或间接继承 `Base`
- 不建议多继承、菱形继承
- 成员默认不要用 `private`；若必须，需为 StreamPunk 声明友元
- 不要用 `std::string_view`、`std::span` 等临时视图类型做成员（能序列化，不能反序列化）
- 不支持宽字节，跨语言推荐 `std::u8string` / `std::u16string`
- 模板类型建议特化后注册成独立自定义类

### 指针与 ABA 问题

StreamPunk 用对象地址作为序列化时的身份标识。地址被复用时，身份追踪会串号：

```text
对象 A 在 0x1000 → 深拷贝记录 {0x1000 → A}
A 释放；B 分配到 0x1000 → 深拷贝误把 B 当作 A 的副本
```

防范：

- 每次深拷贝完成后手动 `dc.clear()`
- 不要跨多次深拷贝复用同一个 `DeepCopier`
- `O` / `I` 流在完成一次完整操作后 `clear()`

| 场景 | 推荐 |
| --- | --- |
| 类内引用 | `Sptr<T>` + `Wptr<T>` |
| 独占所有权 | `Uptr<T>` + 裸指针 |
| 堆分配对象 | 原始指针（反序列化自动从堆分配） |
| 首次序列化 | 禁止 `void*`（无类型信息） |

- 裸指针反序列化后指向新对象，原本的"类内引用"关系会断
- `char*` / `char const*` 被当作单个 `char` 处理，不是 C 字符串
- 不要用 `T&` 做成员

### 深拷贝与序列化

- `DeepCopier` 拷贝完必须 `clear()`
- 含 `map` 的深拷贝要求键和值类型可移动构造
- `o << std::move(obj)` 多数情况下不会真的移走数据，只是按引用处理

## AI 辅助开发

`skills/` 是一套给 AI 编程助手用的技能文档。`SKILL.md` 承担路由职责，具体操作在 `references/` 下的 20 份 Markdown 里（另有 1 份能力矩阵 JSON）：

| 参考文档 | 覆盖内容 |
| --- | --- |
| `cpp-types.md` | `UseData` 宏、`Base` 继承、字段规范 |
| `meta-extract.md` | 元数据提取器编译与运行 |
| `project-init.md` / `project-check.md` | 新项目接入、生成物自检 |
| `generation-matrix.md` | 目标语言能力矩阵（唯一事实源） |
| `spoi.md` | 操作码、查询 Builder、执行器 |
| `python.md` / `typescript.md` / `javascript.md` / `go.md` / `java.md` / `kotlin.md` / `rust.md` | 各语言集成 |
| `sp-type*.md` | 类型登记、版本、保护策略、迁移 |

在支持 Skill 机制的助手（Cursor、Trae 等）里打开本仓库，助手会按意图自行加载对应文档。

## 贡献与反馈

1. 提交前确保 `ctest --test-dir build -C Release --output-on-failure` 通过。
2. 跨语言改动请同时更新对应运行时与 `test/runtimes/` 下的测试。
3. 新功能请带测试用例，并保持现有代码风格。

- Issue / PR：[github.com/jinyunnuan/stream-punk](https://github.com/jinyunnuan/stream-punk)
- 源码导出（给分发用）：`pwsh scripts/export-source.ps1`

## License

[MIT](./LICENSE) © 2026 aochenxiao
