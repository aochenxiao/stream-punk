# 生成矩阵（唯一事实源）

- 依据 revision：`be5bb6de0cea5c1432c52fb4bc48836236b87092`
- 生成时间：`2026-12-05T12:26:10Z`
- target 来源：`sp-gen --help`（26 个，原始输出见 `artifacts/build/sp-gen-help.txt`）
- 机器可读版本：`references/generation-matrix.json`

**这份文件是 target 能力的唯一事实源。** 其他文档引用它，不复制它。

## 状态定义

| 状态 | 含义 |
|---|---|
| `VERIFIED` | 实测可用 |
| `UNVERIFIED` | 存在但产物不可用 |
| `BLOCKED` | 存在但因缺陷无法产出 |
| `NOT SUPPORTED` | 不提供（设计决定）。**机器可读 JSON 中写作 `NOT_SUPPORTED`**（无空格），文档表述带空格 |

前三态出现在本矩阵的 target 状态里。`NOT SUPPORTED` 不出现在状态列——
它表示"这个 target 根本不存在"，所以没有对应的行。

## 总览

| 维度 | 分布 |
|---|---|
| target 总数 | **26** |
| 状态 | `BLOCKED` 3, `UNVERIFIED` 1, `VERIFIED` 22 |
| 角色 | `data` 9, `spoi_accessor` 7, `spoi_builder` 7, `spoi_executor` 3 |

## 1. 数据类型生成（role = `data`）

| target | 语言 | 输入依赖 | 状态 | 反映用户类型 | 字节 | 缺陷 |
|---|---|---|---|---|---|---|
| `ts` | typescript | none | **UNVERIFIED** | False | 43801 | RISK-008 |
| `ts-meta` | typescript | metadata_required | **VERIFIED** | True | 23213 | RISK-012, RISK-013 |
| `py` | python | none | **VERIFIED** | False | 43410 | - |
| `py-meta` | python | metadata_and_runtime | **BLOCKED** | UNKNOWN | UNVERIFIED | RISK-005 |
| `java` | java | none | **VERIFIED** | False | 48833 | - |
| `java-meta` | java | metadata_required | **VERIFIED** | True | 23459 | - |
| `go-meta` | go | metadata_and_runtime | **BLOCKED** | UNKNOWN | UNVERIFIED | RISK-005 |
| `rust-meta` | rust | metadata_and_runtime | **BLOCKED** | UNKNOWN | UNVERIFIED | RISK-005 |
| `kotlin-meta` | kotlin | metadata_and_runtime | **VERIFIED** | True | 11087 | RISK-015 |

### 关键区分：直接生成 vs meta 生成

| 模式 | target | 类型来源 | 是否反映你的类型 |
|---|---|---|---|
| 直接生成 | `-t ts` / `-t py` / `-t java` | 生成器编译期内置的 demo 类型 | **否** |
| meta 生成 | `-t *-meta` | 运行期读 `-m` 指定的 `.bin` | **是** |
| SPOI | `spoi-*` | 运行期读 metadata | **是** |

**如果要用自己的类型，必须走 meta 或 spoi 路径。** 直接生成只输出内置 demo 类型（`AllBasicTypes`、`MousePosition` 等），这不是可配置的，`-I` 参数是死参数无法改变。

## 2. SPOI 三类 target

| 角色 | target 数 | target | 说明 |
|---|---|---|---|
| Builder | 7 | `spoi-py`, `spoi-ts`, `spoi-go`, `spoi-rust`, `spoi-js`, `spoi-java`, `spoi-kotlin` | 发起方，把操作编码成指令字节流 |
| Executor | 3 | `spoi-py-exec`, `spoi-ts-exec`, `spoi-js-exec` | 接收方（仅动态语言），按类型名/字段名反射执行 |
| Accessor | 7 | `spoi-go-accessor`, `spoi-java-accessor`, `spoi-kotlin-accessor`, `spoi-py-accessor`, `spoi-ts-accessor`, `spoi-js-accessor`, `spoi-rust-accessor` | 接收方（静态语言），按字段索引零反射执行 |

**`-exec` 只有 3 个不是缺失。** 静态语言没有反射，用 `-accessor` 取代。两者处于链路两端，不可互替。

## 3. CLI 选项

| 选项 | 需参数 | 状态 | 作用 |
|---|---|---|---|
| `--help / -h` | 否 | **VERIFIED** | 打印帮助 |
| `--include / -I` | 是 | **UNVERIFIED** | **死参数**：`main.cpp:86` 赋值后从未被读取，所有 `generate_*` 签名不接收该参数；实测传不同目录产物 sha256 完全相同 |
| `--meta / -m` | 是 | **VERIFIED** | metadata 文件路径，仅 `-meta` 与 `spoi-*` target 需要 |
| `--no-embed-runtime` | 否 | **VERIFIED** | 不内嵌 runtime，改为把 runtime 文件复制到产物旁 |
| `--path / -p` | 是 | **VERIFIED** | 输出路径。多数 target 传文件；`kotlin-meta` 传**目录** |
| `--target / -t` | 是 | **VERIFIED** | 选择生成目标。合法值以 `--help` 的 Supported targets 为准，共 26 个 |

## 4. 覆盖契约

```json
{
  "targets_total": 26,
  "targets_documented": 26,
  "undocumented": [],
  "options_total": 6,
  "options_documented": 6,
  "undocumented_options": []
}
```

- target：26/26，差集为空
- option：6/6，差集为空

覆盖规则：`targets_total == len(targets) + len(undocumented)`。任何未收录的 target 必须进 `undocumented` 并附理由与批准人，不允许静默省略。

## 5. 各 target 的证据位置

| target | 证据报告 |
|---|---|
| `java`, `java-meta`, `rust-meta`, `kotlin-meta` | `artifacts/tests/jvm-rust-smoke-results.md` |
| `py`, `py-meta`, `go-meta` | `artifacts/tests/python-go-smoke-results.md` |
| `spoi-py`, `spoi-ts`, `spoi-go`, `spoi-rust`, `spoi-js`, `spoi-java` 等 | `artifacts/tests/spoi-smoke-results.md` |
| `ts`, `ts-meta` | `artifacts/tests/ts-js-smoke-results.md` |

## 6. 复现

```powershell
# 重新生成矩阵（读 CLI + SPK-054 实测数据）
python WORKSPACE_ROOT/.helpers/spk032_matrix.py <PLAN_ROOT> <WORKSPACE_ROOT>
# 校验与 design/generation-matrix.schema.json 一致
# → schema errors: 0
```

## 7. 已知局限

- `output_bytes_reference` 是某一 revision 的实测值，会随生成器变化。它是**参考值**，不是断言；回归比对时应允许差异并需人工确认。
- `reflects_user_types` 对 `BLOCKED` 状态的目标标为 `UNKNOWN`——产物都没生成出来，无法判断它是否会反映用户类型。
