# StreamPunk sp-type 变更协作系统 — 架构

> 本文描述当前已落地的结构与边界，不描述未来计划。
> 事实来源：`tools/sp-type/`、`tools/sp-type-service/`、`tools/sp-type-gui/`、`tools/sp-migrate/`、`test/`、`.test/`。

## 1. 定位与边界

`sp-type` 是**类型身份与字段结构的登记与代码生成工具链**：

- 给类型分配永不复用的 `typeId`，登记 `className`、字段布局与版本快照；
- 把登记表渲染成 C++ 侧 `TypeID_t` / `TypeDesc` / 字段 X 宏片段；
- 保护已登记对象不被绕过策略的变更破坏；
- 导出 `sp-migrate` 所需的稳定描述符存档。

**不负责**：字节级数据转换（属于 `sp-migrate`）、可视化 Schema 编辑、任意 C++ 源码解析、协议/运行时序列化实现。

## 2. 总体分层

```text
┌──────────────────────────────────────────────────────────────┐
│ 前端                                                          │
│  sp-type CLI (src/main.cpp: run_cli + cmd_*)                  │
│  sp-type-gui (只读 GET + 受控写 POST /api/write/*)            │
│  test-* / sp-type-e2e                                        │
└───────────────┬──────────────────────────────┬───────────────┘
                │                              │
        ┌───────▼──────────────────────────────▼───────┐
        │ CoreApi（core.cpp / core.hpp）                │
        │ 工作区视图、读取、校验、预览、提交、状态指纹、迁移 │
        │ 不隐式加锁；规则一律调用下层模块               │
        └───────┬──────────────────────────────────────┘
                │
┌───────────────▼──────────────────────────────────────────────┐
│ 领域模块                                                      │
│  Registry（登记表读写 + 唯一校验实现）                          │
│  Allocator（LocalAllocator / ServiceAllocator）                │
│  VersionStore（版本快照、diff、publish 校验）                  │
│  Generator（TypeID/TypeDesc/fields/registry.gen 生成）         │
│  Protection（有效策略、提案、令牌、签署）                       │
│  Descriptor（B1 描述符、R1–R5、export-meta）                    │
│  io_util（atomic_write_file / FileLock）                       │
└──────────────────────────────────────────────────────────────┘
```

### 依赖方向

- `sp-type-lib`：`registry` / `generator` / `version_store` / `error_code` / `io_util` / `protection` / `descriptor`。
- `sp-type-allocator` → `sp-type-lib`。
- `sp-type-core` → `sp-type-allocator`（避免 `core.cpp` 放进 `sp-type-lib` 形成环）。
- `sp-type` CLI 与 `sp-type-gui-lib` → `sp-type-core`。
- 校验规则的唯一实现处是 `registry.cpp`；`CoreApi` 只调用 `Registry::check_save()` / `validate()`，不复制规则。
- `run_cli` 是 CLI 的薄适配层：参数解析、文本/JSON 渲染、把结构化错误转回异常；正式写入必须经过 Core/Registry。

### 源码映射

| 模块 | 位置 |
|---|---|
| CLI / 命令分派 / 全局 `--json` / `--dry-run` | `tools/sp-type/src/main.cpp` |
| Core API | `tools/sp-type/src/core.cpp`、`include/sp_type/core.hpp` |
| 登记表读写与校验 | `tools/sp-type/src/registry.cpp`、`include/sp_type/registry.hpp` |
| 数据模型 / schemaVersion | `tools/sp-type/include/sp_type/model.hpp` |
| 本地/服务分配器 | `src/allocator_local.cpp`、`src/allocator_service.cpp` |
| 版本快照 | `src/version_store.cpp` |
| 生成器 | `src/generator.cpp` |
| 保护策略 | `src/protection.cpp` |
| 描述符 B1 | `src/descriptor.cpp` |
| 原子写与文件锁 | `src/io_util.cpp` |
| 错误码 | `src/error_code.cpp`、`include/sp_type/error_code.hpp` |
| 只读读接口 | `tools/sp-type-gui/src/api.cpp` |
| GUI 写接口（JSON → argv → run_cli） | `tools/sp-type-gui/src/write_api.cpp` |
| GUI HTTP/socket 与 token 注入 | `tools/sp-type-gui/src/main.cpp`、`http_server.hpp`、`web_index.hpp` |
| ID 分配服务 | `tools/sp-type-service/src/{main,allocator}.cpp` |
| 字节迁移工具 | `tools/sp-migrate/src/*` |

## 3. 数据真源与派生数据

| 路径 | 角色 | 是否入库 | 说明 |
|---|---|---|---|
| `registry/config.json` | 配置 | ✅ | `allocator`（默认 `local`）、`serviceUrl`、`typesDir`、`generatedDir` |
| `registry/types/<key>.json` | **登记真源** | ✅ | 一类型一文件；`schemaVersion 2`；含 `objectId`、`deletedFields`、`protection` |
| `registry/versions/<key>/<N>.json` | 版本快照 | ✅ | 只追加、不覆盖；`publish` 写入 |
| `registry/ids.json` | 本地分配器高水位 | ✅ | 工具维护，禁止手改；损坏直接报错，不静默当 0 |
| `registry/policy-signatures.json` | 保护策略签署 | ✅ | `check` 按它判断「策略变更是否已签署」 |
| `registry/.proposals/<id>.json` | ask 待批提案 | ❌ | `.gitignore` 已忽略；工具写入 |
| `registry/.lock` | 跨进程写锁 | ❌ | 只创建、不删除；`.gitignore` 已忽略 |
| `generated/**` | 代码生成物 | 视项目约定 | 派生数据；文件头标注「自动生成，禁止手工编辑」；`render` 只清理自己命名规则内的文件 |
| `tools/sp-type-e2e/registry/` | e2e 夹具 | ✅ | 端到端编译/往返样例 |
| 服务端 `data_dir/ids.log` | 服务分配日志 | 视部署 | 一行一条 JSON，按日志重放高水位 |

### 哪些能手改

- `registry/types/*.json`：可以，但改 `protection` 后必须 `ratify`；`objectId` 手改等于破坏身份。
- `registry/versions/**`：约定只追加；不要覆盖已有快照。
- `registry/config.json`：优先 `config set`。
- `registry/ids.json`、`generated/**`、`.proposals/**`：不要手改。

## 4. 写入路径、锁与原子性

### 4.1 写入路径

```text
CLI 写命令
  → run_cli：is_write_command() 判定
  → 创建 registry/（若不存在）
  → FileLock(registry/.lock) 持有到命令结束
  → CoreApi / Registry::check_save() 校验
  → Registry::save() / VersionStore::append() / save_proposals() / save_signatures()
  → atomic_write_file()
```

- `CoreApi` 自身**不隐式加锁**；锁由前端在写命令入口持有，避免 CLI 与 GUI 双重加锁。
- 读命令不加锁；原子写保证读到的必然是完整旧内容或完整新内容。
- `--dry-run` 不建目录、不取写锁、不写任何文件、不消费令牌、不推进高水位。
- `render` 不持写锁：它只读登记表、写 `generated/` 派生数据。
- GUI 写路径不自己加锁：它调用 `run_cli()`，由后者在命令层持有同一把 `WorkspacePaths::lockFile`。

### 4.2 原子写

`atomic_write_file(path, content, verify)`：

1. 创建父目录；
2. 删除残留 `<目标>.tmp`；
3. 写同目录 `<目标>.tmp`；
4. `flush` + `close` 后检查流状态；
5. 按 `JsonParse` 或 `ExactBytes` 回读自检；
6. `rename` 覆盖目标。

失败语义：任何一步失败都删除临时文件、保留原目标内容，抛 `IoRetryable`。临时文件扩展名必须是 `.tmp`，不能是 `.json`。

### 4.3 承诺边界

| 部署形态 | 承诺 |
|---|---|
| 单机多进程 | ✅ 文件锁生效（Windows `LockFileEx` / POSIX `flock`） |
| 多机共享写（SMB/NFS） | ❌ `UNKNOWN`，不作承诺 |
| 进程被杀 | ✅ 同卷 rename 原子，目标要么完整旧内容、要么完整新内容 |
| 断电/系统崩溃 | ❌ 未覆盖（Spike-02 明确排除） |
| 跨卷 rename | ⚠️ `MOVEFILE_COPY_ALLOWED` 会退化为复制；实现强制临时文件同目录 |
| 目标被读者共享持有 | ⚠️ rename 可能失败，返回 `IoRetryable`，原文件完好 |

## 5. 身份体系与 schemaVersion

### 5.1 四种身份

| 身份 | 可变性 | 用途 |
|---|---|---|
| `key` | 永久不可改 | 逻辑身份；登记文件名与生成物文件名 |
| `typeId` | 永久、永不复用 | 数字身份；数据头路由 creator |
| `className` | 可改，旧名进 `aliases` | C++ 类名 |
| `objectId` | 落盘后不可改 | 对象身份；保护策略与变更历史跟随对象 |

### 5.2 schemaVersion 2

- 当前 `kSchemaVersion = 2`；`kReadableSchemaVersions = {1, 2}`。
- 兼容策略：**读 v1 + v2，写总是 v2**（方案 B，惰性迁移）。
- `normalize(rec, fromVersion)` 是唯一规范化入口；`from_json` 读完立刻调用，`save_type_file` 落盘前再调用一次。
- 迁移/规范化幂等：已有 `objectId` 永不重算；已是 v2 的文件不重写。
- 承诺收缩：旧文件「读回再写字节不变」对 `schemaVersion` 字段不再成立；仍成立的是「新增可选字段在不需迁移时不影响其他字节」以及「读→写→再读→再写字节幂等」。

### 5.3 objectId 派生规则

- **类型级**：`FNV1a64(key) & 0x7FFFFFFF`，结果为 0 时改成 1。纯函数，不读 `registry/ids.json`，并行分支不撞号。
- **字段级**：取 `max(fields[].objectId, deletedFields[].objectId) + 1`；只依赖本文件内容。
- `field remove` 把字段搬到 `deletedFields`，保留其 `objectId`；删除后重建同名字段会得到新 ID。
- `objectId` **不进生成物、不进版本快照、不进协议、不进数据转换路径、不进 `list` 快速浏览输出**。

## 6. 保护策略

| 级别 | 语义 |
|---|---|
| `allow` | 默认；AI/人可自主修改；未显式设置时不写 `protection` 键 |
| `ask` | 必须先提交具体变更 + 理由 + 影响，取得针对该变更的许可后执行 |
| `deny` | 禁止修改，也不能通过间接操作改变；`--approve` 不能绕过 |

- 字段有效策略：字段级非 `allow` 取字段级，否则继承类型级。
- 改 `className`：看类型级策略。
- 删类型：取类型级与所有字段有效策略中最严者（`allow < ask < deny`）。
- 六类受保护路径：`field rename`、`field remove`、`field move`、`field set-type`、`delete`、`rename --class`。
- `ask` 流程：`protect propose` 生成提案 → `protect approve` 批准 → 执行命令带 `--approve <id>`；令牌绑定变更指纹且只能消费一次。
- 人类旁路：手改 `protection` 后 `check` 报「策略变更未签署」，必须 `ratify --by <签署人>` 全量重签。
- 保护策略不进生成物、不进版本快照、不进数据转换路径。

## 7. 描述符 B1

`sp-type export-meta` 把字段类型翻译成 `sp-migrate` 存档使用的 desc 文本。

### 词汇表（严格白名单）

| 类别 | 内容 |
|---|---|
| 原子 | `u8/u16/u32/u64`、`i8/i16/i32/i64`、`f32/f64`、`bl`、`ch/ch8/ch16/ch32`、`string`、`path`，以及 `sp::` / `std::` 别名 |
| 一层容器 | `vector` / `deque` / `list` / `flist` / `set` / `uset` / `opt` / `atomic` / `array` / `map` / `umap`；容器内层不允许再出现容器 |
| 自定义类型 | 字段 `type` 按 `className` / `aliases` 精确匹配登记表 → `custom:<typeId>` |

### 反查规则

- R1：精确匹配 `className` 或 `aliases` → `custom:<typeId>`。
- R2：命中多个类型 → `AmbiguousCustomType`，不得取第一个。
- R3：无法匹配且不是原子/容器 → `UnresolvedCustomType`。
- R4：含 `const` / `&` / `*` → `UnparsableTypeExpr`。
- R5：任一错误 → 不写文件（退出码 1）；`check` 报告 `描述符错误: <key>.<field> — <原因>`。

### 导出流程（`export-meta`）

1. 取 active 类型；对每个类型读 `registry/versions/<key>/<N>.json`（升序），无快照则用当前记录。
2. 版本快照的字段自 T-42 起带可选 `objectId`（`> 0` 才落盘；缺失读作 0）。
3. 第 N 版（N > 首版）的 `renames` = `compute_renames(上一版 fields, 本版 fields)`：
   同 `objectId` 且名字不同 → `(旧名, 新名)`；新增/删除/调序/改类型不产生；按旧名升序。
4. 字段类型经 B1 词汇表翻译成 desc；任一错误 → 零写入。
5. `buildArchive` → `archiveToBytes` → `atomic_write_file(ExactBytes)`。

### 边界

- `opaqueCpp = true` 的字段跳过并计数，不参与描述符与数据迁移。
- `renames` 已由 B2 实现（相邻版本、按 `objectId`）；首版/无快照/旧快照（无 `objectId`）为空。
- `objectId` 只用于推导 `renames`，不写进 `versions.dat`、不进生成物与数据转换路径。
- 只导出 active 类型；墓碑跳过。
- `export-meta` 不获取 `registry` 写锁（只读登记表，输出可写到任意路径）。

## 8. 工具与边界

| 工具 | 职责 | 边界 |
|---|---|---|
| `sp-type` | 登记、校验、生成、保护、描述符导出 | 不做字节转换 |
| `sp-type-service` | 可选 ID 分配服务 | 只分配 `typeId`，不保存类型定义、不生成代码；单进程内一把 mutex；先写日志 `fsync` 再推进高水位 |
| `sp-type-gui` | 只读浏览身份/字段/策略/签署/check；受控写操作 | 只监听 `127.0.0.1`；写接口 token/Origin/POST/64KB 校验，规则全部转交 `run_cli` |
| `sp-migrate` | 读取 `versions.dat` 做字节级转换 | 不编辑登记表；描述符由 `sp-type export-meta` 提供 |

### 服务接口

- `POST /v1/ids/allocate`：返回 `{"typeId": N}`。
- `POST /v1/ids/reserve`：请求 `{"count": N}`，返回 `{"firstId": A, "lastId": B}`。
- 监听 `127.0.0.1:18080`；数据目录 `--data` / `SP_TYPE_SERVICE_DATA`。
- 服务不可用时客户端**绝不静默回退本地**，直接报错。

### GUI 接口

| 路由 | 内容 |
|---|---|
| `GET /` | 单页 UI |
| `GET /api/status` | 工作区概览 |
| `GET /api/types` | 类型摘要列表 |
| `GET /api/types/<key>` | 类型详情（字段 / 版本 / 策略签署） |
| `GET /api/check` | 全量校验结果 |

非 GET → 405；未知路径/类型 → 404；配置损坏在开始监听前失败。

### GUI 写路径

```text
浏览器 POST /api/write/*
        │  X-SP-Token / Origin / Content-Type / ≤64KB
        ▼
write_api.cpp  ── JSON → argv（含 --dry-run）──▶  sp_type::run_cli(args, root, out, err)
        │                                              │
        │                                    与 CLI 完全相同的：
        │                                    .lock、protect/ask 令牌、deny、签署、
        │                                    check_save、原子写
        ▼
JSON 结果（200 / 400 / 500）+ 成功且非 dryRun 时追加 registry/.audit.jsonl
```

- 写接口只做安全校验与参数映射，**没有任何业务规则副本**。
- `dryRun` 透传 `--dry-run`，不落盘、不消费令牌、不写审计。
- 审计行：`{ts, operator, action, key, field, reason, dryRun:false}`；失败零审计。

## 9. 测试布局

- 单元/契约测试在 `test/test_sp_type_*.cpp`，由 `tools/sp-type/CMakeLists.txt` 注册为 CTest。
- 覆盖：registry、allocator、generator、CLI、field/version、core、migrate、atomic-io、protection、protection-enforce、json、dry-run、descriptor。
- GUI 契约测试：`test/test_sp_type_gui.cpp`、`test/test_sp_type_gui_write.cpp`；`run_cli` 由 `sp-type-gui-lib` 提供（`src/main.cpp` + `SP_TYPE_CLI_NO_MAIN`）。
- 服务测试：`test/test_sp_type_service.cpp`。
- 端到端：`tools/sp-type-e2e/`，构建期生成 `generated/`，再编译并运行序列化/反序列化/`Base*` 多态往返。
- 最终 CTest 汇总：`19/19`（T-41 新增 `test-sp-type-gui-write`）。

## 10. 规模假设与非目标

- 使用者规模：1 名人类 + 1 个主 Agent + 并行子 Agent。
- 因此不引入多团队审批矩阵、事件溯源平台、跨团队权限模型；所有设计优先「单机、单人、可审计、可回滚」。
- 非目标：完整可视化 Schema 编辑器、字段拆分/合并身份规则、B2 `renames` 自动生成、B3 完全替代 `captureVersion<T>()`、绕过 CLI 的独立 GUI 写规则。
