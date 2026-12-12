# 项目初始化

从零搭建一个 StreamPunk 项目。

> **所有 sp-gen 命令与状态以 `generation-matrix.md` 为准。**
> 本文只讲"该做什么、按什么顺序"，不重复矩阵里的细节。

---

## 0. 先判断：你属于哪种项目

这个判断决定后面要走几步。

| 项目类型 | 特征 | 需要 metadata？ | 步骤 |
|---|---|---|---|
| **A. 纯 C++** | 只有 C++ 进程，自读自写 | **不需要** | 第 1–3 节 |
| **B. 跨语言** | C++ 服务端 + 其他语言客户端 | **需要** | 第 1–5 节 |

**最常见的错误：纯 C++ 项目也去做 metadata 提取。**
那条链路对纯 C++ 毫无作用——`metadata` 是给**代码生成器**用的，
纯 C++ 的类型信息在编译期就通过 `UseData` 宏展开了。

---

## 1. 红线（违反任一条 = 项目不合格）

1. **禁止客户端手写二进制解析。**
   看到 `parseGameState`、`BinaryReader`、`DataView` + 手动偏移、`getFloat64` + `offset += 8`
   —— 全是错的。客户端必须用 `sp-gen` 生成的代码。

2. **禁止 `Xt_CustomType` 为空，也禁止在注册头里手写 `TypeDesc` 特化。**
   两者冲突：`Xt_CustomType` 会自动为每个类型生成 `TypeDesc<T>`，
   手写第二个是**重复显式特化 → 编译错误**。详见 `cpp-types.md` 红线 4。

3. **禁止包含未使用的头文件。**
   不需要 JSON 就别 include `StreamPunkJson.hpp`；不需要 SPOI 就别 include `StreamPunkSPOI.hpp`。

4. **禁止服务端手写 JSON 解析。**
   看到 `json.find("\"key\"")`、手写 `findVal` lambda → 改用 `UseDataJson`。

5. **禁止把 `BLOCKED` 的生成器当可用。**
   `py-meta` / `go-meta` / `rust-meta` 当前产不出可用文件。
   见 `generation-matrix.md`，不要照抄网上或旧文档里的命令。

---

## 2. 项目结构（按类型选）

### 2.1 纯 C++ 项目

```
my-app/
├── CMakeLists.txt
├── include/
│   ├── custom_type.hpp      # 提供 Xt_CustomType（工程自备，必须）
│   └── Data.hpp             # 你的类型定义
└── src/
    └── main.cpp
```

### 2.2 跨语言项目

```
my-app/
├── CMakeLists.txt
├── include/
│   ├── custom_type.hpp
│   └── Data.hpp
├── src/
│   ├── main.cpp
│   └── meta_extractor.cpp   # 生成 metadata 的小程序
├── temp/
│   └── stream-punk-meta.bin # extractor 的产物
└── client/                  # 非 C++ 客户端
    ├── src/                 # sp-gen 生成的代码放这里
    └── (stream-punk.ts 等 runtime 副本)
```

---

## 3. 纯 C++ 路径（不需要 metadata）

这条路最快，**跳过所有 metadata 步骤**。

### 3.1 第一步：`CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.20)
project(my-app CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# StreamPunk 是 header-only
add_executable(my-app src/main.cpp)
target_include_directories(my-app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../stream-punk/include   # 按实际路径调整
)
```

### 3.2 第二步：`include/custom_type.hpp`（**必须自备**）

```cpp
#pragma once
#include <cstdint>
#include <string>

namespace sp { struct MyType; }

#undef Xt_CustomType
#define Xt_CustomType(X__) \
    X__(sp::MyType, MyType)
```

**为什么必须自备**：`StreamPunk.hpp:166` 无条件 `#include "custom_type.hpp"`，
但这个文件**不在** `include/` 里——它属于你的工程。

### 3.3 第三步：`include/Data.hpp`

```cpp
#pragma once
#include "custom_type.hpp"
#include <stream-punk/StreamPunk.hpp>

#define Xt_MyType(X__) \
    X__(std::int32_t, id, 0) \
    X__(std::string, name, std::string{})

namespace sp {
struct MyType {
    std::int32_t id = 0;
    std::string name;
    UseData(MyType);
};
}
```

### 3.4 第四步：`src/main.cpp`

```cpp
#include "Data.hpp"
#include <cstdint>

// 必须提供的桩（StreamPunk.hpp:453 只有纯虚声明）
void sp::Base::fromJsonStream(JsonStreamReader&) {}

int main() {
    INIT_StreamPunk();          // 必须在任何注册/创建调用之前

    sp::MyType t;
    t.id = 1;
    t.name = "hello";
    // ... 序列化读写
    return 0;
}
```

### 3.5 第五步：构建

```powershell
# 用编译服务，不要本机直接跑 cmake
# 提交后应有 build_id 与 status=success
```

**纯 C++ 到此结束。** 下面第 4–5 节只对跨语言项目有用。

---

## 4. 跨语言路径（需要 metadata）

### 4.1 为什么要 metadata

`sp-gen` 要生成"你的类型"的 Python/Java/TS 代码，但它本身不知道你的类型长什么样。
metadata 就是"类型形状说明书"：每个类型有哪些字段、字段什么类型。

### 4.2 第一步：写 `src/meta_extractor.cpp`

**StreamPunk 没有通用提取工具。** 你要自己写一个，
仓库里的实例见 `examples/*/meta_extractor.cpp`。

核心是构造 `sp_meta::MetaFile` 然后 `writeMetaFile`：

```
【伪代码，不可直接执行】
  构建 MetaFile:
    for 每个要导出的类型:
      typeID    = TypeID_t<T>::id
      className = T::_className
      baseName  = "Base"
      members   = 逐成员 { name, typeDesc }
  调 sp_meta::writeMetaFile(ofs, metaFile)
```

`MetaFile` 与 `writeMetaFile` 在 `include/stream-punk/MetaData.hpp:32-230`。

**不要照抄** `examples/14-tank-battle/meta_minimal.cpp` 与 `meta_test.cpp`——
它们调用的 `sp_meta::extractTypeMeta<T>()` 在 `include/` 中**没有定义**，是孤立残留。

### 4.3 第二步：跑 extractor 得到 `.bin`

产物落在 `temp/stream-punk-meta.bin`（惯例，路径随意）。

格式与实例见 `meta-extract.md`。

### 4.4 第三步：生成目标语言代码

**先查矩阵确认可用性，再选命令。** 当前状态：

| 语言 | 命令 | 状态 | 前置 |
|---|---|---|---|
| TypeScript | `-t ts-meta` | **`VERIFIED`** | 无（但产物需删重复 `Base`） |
| Java | `-t java-meta` | **`VERIFIED`** | 编译要 `-encoding UTF-8` |
| Kotlin | `-t kotlin-meta` | **`VERIFIED`** | **runtime 放 CWD + `-p` 传目录** |
| Python | `-t py-meta` | **`BLOCKED`** | CWD runtime（产物含 RISK-014） |
| Go | `-t go-meta` | **`BLOCKED`** | 产 0 字节 |
| Rust | `-t rust-meta` | **`BLOCKED`** | 产 0 字节 |

可用的三条命令：

```powershell
# 占位符：<meta> 换成你的 .bin，<out> 换成输出路径
& sp-gen -t ts-meta -p <out>.ts -m <meta>
& sp-gen -t java-meta -p <out>.java -m <meta>

# Kotlin 三步（缺一不可）
Copy-Item runtimes/kotlin/stream-punk.kt -Destination .
& sp-gen -t kotlin-meta -p .\gen\ -m <meta>
& kotlinc .\gen\stream-punk-data.kt -d out.jar
```

### 4.5 `-t js` **不存在**

```powershell
$ sp-gen -t js -p out.js
Error: Unsupported target language: js
exit=1
```

**不要写 `-t js`。** 旧文档里的 `sp-gen -t js -p ./client/stream-punk-data.js`
是错的。

想要 JavaScript，只有两条路：

| 路径 | 状态 |
|---|---|
| `-t ts` → `tsc` | **`UNVERIFIED`**（产物 100 个语法错误，RISK-008） |
| 手写类型代码 | 可用但繁琐 |

**当前推荐：直接用 TypeScript，不要绕 JS。**

### 4.6 第四步：复制 runtime 到客户端

`sp-gen` 生成的代码**不含**运行时，需要你手工复制：

| 语言 | runtime 源 |
|---|---|
| TypeScript | `runtimes/ts/stream-punk.ts` |
| Java | `runtimes/java/stream-punk.java` |
| Kotlin | `runtimes/kotlin/stream-punk.kt` |

例外：`-t ts-meta` 与 `-t kotlin-meta` 的产物**已内嵌 runtime**，
不需要再复制。以产物能否单独编译为准。

---

## 5. 可选能力：按需添加

**不要一次全加。** 每加一项都要付编译时间与前置条件。

| 能力 | 加什么 | 前置条件 |
|---|---|---|
| 二进制序列化 | `UseData` | 无（基础） |
| JSON | `#include <stream-punk/StreamPunkJson.hpp>` + `UseDataJson` | 无 |
| ORM | 见 `project-check.md` | 需安装 SOCI |
| SPOI 查询 | `#include <stream-punk/StreamPunkSPOIRange.hpp>` | 需先 `#include <cstring>` |
| SPOI 增量 | `#include <stream-punk/StreamPunkSPOIShadow.hpp>` | 无 |
| 跨语言生成 | `sp-gen` | 见 4.4 节 |

### 5.1 SPOI 的头文件容易选错

| 你要做什么 | 头文件 |
|---|---|
| Pipe 风格查询（`sp::filter` / `sp::take`） | `StreamPunkSPOIRange.hpp` |
| Builder 风格查询（`sp::builder(...)`） | `StreamPunkSPOIBuilder.hpp` |
| 增量更新（Shadow） | `StreamPunkSPOIShadow.hpp` |

**只 include `StreamPunkSPOI.hpp` 是没用的**——那里只有操作码枚举和数据结构，
没有任何查询方法。

---

## 6. 项目完成检查清单

在声明"完成"之前逐项核对。任一未通过则不可交付。

### 6.1 所有项目都要查

- [ ] `custom_type.hpp` / `customData.hpp` 中 `Xt_CustomType` **非空**，每个类型都注册了？
- [ ] 所有自定义类型都继承 `Base` 且用了 `UseData(TypeName)`？
- [ ] 提供了 `void sp::Base::fromJsonStream(JsonStreamReader&) {}` 桩？（否则链接失败）
- [ ] `INIT_StreamPunk()` 在 `main()` 里调用了？
- [ ] 没有手写 `TypeDesc` 特化？（会编译报重复特化）
- [ ] 没有手写 `findVal` / `json.find("\"key\"")` 等 JSON 解析？
- [ ] 没有包含未使用的头文件？

### 6.2 只有跨语言项目要查

- [ ] 跑了 `sp-gen` 生成客户端代码？
- [ ] 客户端代码里**没有**手写 `BinaryReader` / `parseXxx` / `serializeXxx`？
- [ ] runtime 文件已复制到客户端（或用的是内嵌 runtime 的产物）？
- [ ] **实际跑过一次往返**，字段值逐项比对一致？

**最后一条最重要。** 编译通过 ≠ 数据正确——`RISK-013`（TS 容器静默错位）
就是编译通过、运行不报错、数据错。

---

## 7. 反模式

| 反模式 | 为什么错 | 正确做法 |
|---|---|---|
| 客户端手写二进制解析 | 与 `UseData` 宏展开顺序强耦合，字段一变就静默失败 | 用 `sp-gen` 生成 |
| 纯 C++ 项目也去做 metadata | metadata 只给代码生成器用，纯 C++ 完全不需要 | 跳过第 4 节 |
| 一次 include 所有 StreamPunk 头 | 编译变慢、前置条件变多 | 按 5 节按需加 |
| 用 `-t js` | 该 target 不存在 | 用 `-t ts` 或直接写 TS |
| 照抄旧文档的 `-t py-meta` / `-t go-meta` / `-t rust-meta` | 三者为 BLOCKED，产 0 字节或不可用产物 | 先查 `generation-matrix.md` |
| 用 `-I` 改变生成器读到的类型 | 死参数，静默忽略、exit 0 | 只能改 metadata（`-m`） |
| 认为"能编译"就是"能用" | RISK-013/014 都是编译/导入通过但数据错 | 必须做字节级往返 |

---

## 8. 常见问题

| 症状 | 原因 |
|---|---|
| `cannot open include file: custom_type.hpp` | 没自备该文件（`StreamPunk.hpp:166` 无条件包含） |
| `undefined reference to sp::Base::fromJsonStream` | 没提供桩（`StreamPunk.hpp:453` 只有纯虚声明） |
| 运行期查类型失败 | 忘了 `INIT_StreamPunk()` |
| `redefinition of template specialization` | 手写了 `TypeDesc<T>`，与自动生成的冲突 |
| `memcpy` 未声明 | 包含了 `StreamPunkSPOIRange.hpp` 但没先 include `<cstring>` |
| `Error: Unsupported target language: js` | `-t js` 不存在 |
| `-t` 后跟一个 meta target 产出 0 字节 | 查矩阵，可能是 BLOCKED |
| 生成器静默忽略 `-I` | 死参数，只能改 `-m` |

---

## 9. 相关文档

| 需求 | 文档 |
|---|---|
| **全部 target/option 的权威状态** | `generation-matrix.md` |
| 定义 C++ 类型（红线详解） | `cpp-types.md` |
| metadata 格式与提取 | `meta-extract.md` |
| sp-gen 命令行完整手册 | `sp-gen.md` |
| SPOI 协议与角色 | `spoi-core.md` |
| 工程自检 | `project-check.md` |
| X 宏语法 | `xmacro.md` |
