# Python

StreamPunk 的 Python 前端。

> 命令与状态以 `generation-matrix.md` 为准。
> **Python 用 snake_case（`read_u32`），与 Go 的 PascalCase、TS 生成产物的 camelCase 不同。**

---

## 1. 两条路径与状态

| 路径 | 命令 | 状态 | 说明 |
|---|---|---|---|
| 直接生成 | `-t py` | **`VERIFIED`** | 无前置依赖，生成 43410 B；但只输出内置 demo 类型 |
| meta 生成 | `-t py-meta` | **`BLOCKED`** | 需 metadata + **CWD runtime**；产物含 RISK-014 缺陷 |

### 1.1 `-t py` 可用但只给 demo 类型

```powershell
& sp-gen -t py -p <out>.py
```

生成成功（43410 B），但内容是一套**内置 demo 类型**（`AllBasicTypes`、
`MousePosition` 等），不是你的类型。`-I` 参数是死参数，改不了这个行为。

### 1.2 `-t py-meta` 需要 CWD runtime

```powershell
# 1) 先把 runtime 复制到执行 sp-gen 的 CWD
Copy-Item runtimes/py/stream-punk.py -Destination .
# 2) 再生成
& sp-gen -t py-meta -p <out>.py -m <meta>
```

根因：`tools/sp-gen/python_generator.cpp:115` 用
`std::ifstream input("stream-punk.py")` —— **CWD 相对路径**，不接受 `runtimes_dir`。

不提供 runtime 时产物不完整（缺 `I`/`O` 等基类定义），无法使用。

### 1.3 `py-meta` 的缺陷（RISK-014）

产物本身能生成、能导入、标量类型能正确往返，但**含自定义类型容器的写入会抛异常**：

```python
ns = NetworkSystem()
ns.mqttInstances = [MQTT()]      # 一个自定义类型的容器
data = write_obj(ns)             # ← AttributeError
```

```
AttributeError: 'MQTT' object has no attribute 'value'
```

根因在 `tools/sp-gen/PyMemberInfoImpl.hpp:30`：

```cpp
r.serializeCode = "value.to(o)";   // 硬编码 value，没有 {{_}} 占位符
```

而容器模板（`:64-67`）是：

```cpp
r.serializeCode = "o.write_Array({{_}}, lambda v: " + ser + ")";
```

`{{_}}` 被替换成容器表达式，`ser` 是子元素的序列化代码。
因为 `serializeCode` 里写死了 `value` 而不是占位符，最终生成：

```python
o.write_Array(ns.mqttInstances, lambda v: value.to(o))
#                                    ^^^^^ 参数名是 v，却引用 value
```

`value` 在这个作用域里不存在（或指向错误的东西），于是抛异常。

**对比 TS 的 RISK-013**：同一类能力缺口，TS 是**静默数据错位**，
Python 是**直接抛异常**。一个安静一个吵闹，都不能靠"编译/导入通过"发现。

---

## 2. 真实 API（源码核实）

Python runtime 是 `runtimes/py/stream-punk.py`（12856 B，457 行）。
方法名全部 **snake_case**。

### 2.1 `I`（读）——41 个方法

| 类别 | 方法 |
|---|---|
| 状态 | `has_more_data` |
| 无符号整数 | `read_u8` / `read_u16` / `read_u32` / `read_u64` |
| 有符号整数 | `read_i8` / `read_i16` / `read_i32` / `read_i64` |
| 浮点 | `read_f32` / `read_f64` |
| 字符 | `read_ch` / `read_ch8` / `read_ch16` / `read_ch32` |
| 布尔 | `read_bl` |
| 长度 | `read_sz` |
| 字节 | `read_bytes` |
| 字符串 | `read_string` / `read_u8string` / `read_u16string` / `read_u32string` / `read_std_string` |
| 指针 | `read_ptr` / `read_ptr_with_typeID` |
| 容器 | `read_array` / `read_Array` / `read_set` / `read_unordered_set` / `read_map` / `read_unordered_map` / `read_vector` / `read_deque` / `read_list` / `read_forward_list` / `read_SpArray` |
| 其他 | `read_bitset` / `read_optional` / `read_variant` / `read_stream_punk_time` |

### 2.2 `O`（写）——38 个方法

**大部分与 `I` 对称**（`read_u32` ↔ `write_u32`），但有**两处不对称**：

| `I` 有 | `O` 中有对应的 `write_` 方法吗 |
|---|---|
| `read_bytes` | **没有** |
| `read_std_string` | **没有** |

这两个只有读方向，**O 侧不提供同名的写方法**。
不要假设读写完全对称，用前先查 `runtimes/py/stream-punk.py` 的 `class O` 方法列表。

`O` 独有的方法：

| 方法 | 作用 |
|---|---|
| `to_bytes()` | **取出字节**（关键） |

**`to_bytes()` 是提取结果的正确 API。** `O` 内部用 `BytesIO` 累积，
不调 `to_bytes()` 拿不到数据。

### 2.3 命名风格对照

| 语言 | 读 u32 | 风格 |
|---|---|---|
| **Python** | **`i.read_u32()`** | snake_case |
| TypeScript（生成产物） | `i.readU32()` | camelCase |
| Go | `i.ReadU32()` | PascalCase |
| Java / Kotlin / Rust | `i.read_u32()` | snake_case |

Java 虽然类名是驼峰，方法仍是 `read_u32`——别因为"Java 习惯驼峰"就猜错。

---

## 3. 完整往返（实测通过）

```python
from data import Stone, O, I, write_obj, read_obj  # 名字以产物为准

# 写
s = Stone()
s.row, s.col, s.player = 5, 6, 2
o = O()
write_obj(o, s)
data = o.to_bytes()      # ← 必须调 to_bytes()
# 16 字节: 47 0 0 0 | 5 0 0 0 | 6 0 0 0 | 2 0 0 0
#          typeID    row      col      player

# 读
back = read_obj(I(data))
# {'row': 5, 'col': 6, 'player': 2}
```

实测结果（`SPK-058`）：**标量成员的往返完全正确**，
写出 12 字节（`MousePosition{x:11,y:-22}` → `460000000b000000eaffffff`）与 16 字节
两种类型都精确还原。

---

## 4. 容器类型：当前会抛异常（RISK-014）

| 场景 | 结果 |
|---|---|
| 标量成员类型 | **正确**（第 3 节实测） |
| 含自定义类型容器 | **抛 `AttributeError`** |
| 内置类型容器（`list[int]` 等） | 未在本次实测覆盖，标 `UNVERIFIED` |

**「import 成功」不能作为「可用」的判据。** `py-meta` 产物能正常 import。

---

## 5. SPOI in Python

| target | 角色 | 状态 | 命令 |
|---|---|---|---|
| `spoi-py` | Builder | **`VERIFIED`** | `& sp-gen -t spoi-py -p <out>.py -m <meta>` |
| `spoi-py-exec` | Executor | **`VERIFIED`** | `& sp-gen -t spoi-py-exec -p <out>.py -m <meta>` |
| `spoi-py-accessor` | Accessor | **`VERIFIED`** | `& sp-gen -t spoi-py-accessor -p <out>.py -m <meta>` |

三个都能生成。Python 是少数**同时有 Executor 和 Accessor** 的语言之一
（另有 TS / JS）。

### 端到端仍不通

`RISK-009`：`runtimes/py/spoi_builder.py:120-122` 用 `writeU32` 写路径段长度，
而 `spoi_executor.py:130-133` 用 `readVarint` 读。

**同语言内也不兼容。** 所以：

- ✅ 可以生成三件套
- ❌ 不要把 builder 产出的字节流交给 executor

---

## 6. Python 专属注意事项

### 6.1 没有 `-t js` 那样的"无生成器"问题

Python 有 `-t py`（直接）和 `-t py-meta`（meta）两条路径。
但直接路径只给 demo 类型，实际要用自己的类型还是得走 meta。

### 6.2 metadata 从哪来

Python 侧没有 extractor。metadata 必须由 **C++ 工程**生成
（写一个 `meta_extractor.cpp`，见 `meta-extract.md`）。

### 6.3 虚环境与依赖

生成的 Python 代码**无第三方依赖**（只用标准库 `io` / `struct` 等）。
可以直接放进任何 Python 3 环境。

实测环境：Python 3.13.12。

### 6.4 `read_Array` 与 `read_array` 是两个不同方法

| 方法 | 行为 |
|---|---|
| `read_array` | 读裸元素序列 |
| `read_Array` | 先 `read_sz()` 读长度，再调 `read_array` |

写侧同理：`write_Array` 会先 `write_sz(len(arr))` 再 `write_array`。

**这是容器读写不匹配的常见原因**——两侧用了不对称的那一对。

### 6.5 `bool` 与 `int` 的隐式转换

Python 里 `True == 1`，如果类型映射有误（把 bool 当 int 处理）不会报错，
只会静默产生错误数据。写完要用真实往返验证，不能只看类型。

### 6.6 `to_bytes()` 不可省略

```python
o = O()
o.write_u32(1)
# 此时数据在 o 的内部 BytesIO 里
data = o.to_bytes()   # ← 不调这行拿不到字节
```

---

## 7. 验证

```powershell
# 1. 导入检查（弱）
python -c "import sys; sys.path.insert(0,'.'); import data; print('ok')"

# 2. 真实往返（强，必须做）
python your_roundtrip_test.py
```

**第 2 步不可省。** RISK-014 就是"能 import、能定义类型、一写容器就抛异常"。

---

## 8. 相关文档

| 需求 | 文档 |
|---|---|
| 全部 target 状态 | `generation-matrix.md` |
| metadata 从哪来 | `meta-extract.md` |
| 定义 C++ 类型 | `cpp-types.md` |
| SPOI 协议与角色 | `spoi-core.md` |
| 跨语言链路限制 | `spoi-cross-language.md` |
| TypeScript（同为动态语言，API 风格不同） | `typescript.md` |
