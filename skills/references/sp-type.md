# sp-type 类型登记 CLI 手册

- 适用版本：StreamPunk `main`（R5 之后，commit `0b8ed14`）
- 事实来源优先级：**实跑命令输出** > 源码 `tools/sp-type/` > 本文件 > 详细指南 `docs/sp-type使用指南.md`
- 本文件只覆盖「怎么用」；语义细节以详细指南为准，不在此复制全文。

---

## 0. 它是什么

`sp-type` 管理 C++ 类型的**登记真源**，供代码生成与数据演进使用：

- 真源文件：项目根下 registry/ 中的 config.json、types/*.json、ids.json、
  versions/<key>/<N>.json、policy-signatures.json
- 两套身份：`key` / `typeId`（对外）与 `objectId`（类型级 + 字段级，内部稳定 ID）
- 格式：`schemaVersion: 2`；v1 文件可用 `migrate` 升级
- 保护策略：`allow` / `ask` / `deny`；`ask` 走「提案 → 批准 → 一次性令牌」
- 描述符：`export-meta` 生成可被 `sp-migrate` 读取的 `versions.dat`

---

## 1. 运行前提（VERIFIED）

- Windows + MinGW 运行库：`$env:PATH = "D:\env\mingw64\bin;$env:PATH"`
- **命令必须在项目根目录执行**（CLI 没有 `--root` 参数，以当前目录为根）
- 可执行文件：构建产物 `tools/sp-type/sp-type.exe`；GUI `tools/sp-type-gui/sp-type-gui.exe`

```powershell
$env:PATH = "D:\env\mingw64\bin;$env:PATH"
Set-Location <项目根>
sp-type init
```

---

## 2. 最小工作流（VERIFIED）

```powershell
sp-type init
sp-type add player --class game::Player
sp-type field add player gold --type sp::i64
sp-type render
sp-type check
```

`render` 生成 `generated/`；`check` 校验登记表、生成物、保护签署与描述符，退出码 0 才算干净。

---

## 3. 命令速查

### 3.1 类型与字段

| 命令 | 作用 |
|---|---|
| `add <key> --class <C++类名>` | 新增类型（自动分配 typeId） |
| `rename <key> --class <新类名>` | 修改 className |
| `delete <key> --reason <理由>` | 删除类型（墓碑） |
| `field add <key> <name> --type <t> [--default <v>] [--opaque]` | 新增字段 |
| `field remove <key> <name> --allow-drop` | 删除字段 |
| `field rename <key> <old> --new <new>` | 字段改名（objectId 不变） |
| `field move <key> <name> --to <index>` | 调整字段顺序 |
| `field set-type <key> <name> --type <t>` | 修改字段类型 |
| `field set-default <key> <name> --default <v>` | 修改默认值 |

### 3.2 保护策略

| 命令 | 作用 |
|---|---|
| `protect set <key> [--field <name>] allow\|ask\|deny` | 设置策略 |
| `protect show <key>` | 查看类型/字段策略 |
| `protect propose <key> [--field <name>] --op <op> [--new <v>] --reason <理由>` | 为 ask 变更生成提案 |
| `protect approve <id> --by <签署人>` | 批准提案 |
| `ratify --by <签署人> [--reason <理由>]` | 对当前策略状态签署 |

- 有效策略：字段非 `allow` 取字段，否则继承类型；删除类型取类型与所有字段中最严者。
- 六类受保护路径：字段改名 / 删除 / 调序 / 改类型 / 删除类型 / 改 className。
- `deny` 不可用批准绕过；`ask` 执行命令需带 `--approve <id>`，令牌一次性、绑定具体变更。

### 3.3 版本、迁移与导出

| 命令 | 作用 |
|---|---|
| `version preview <key> --from <N>` | 预览版本差异 |
| `version publish <key> --version <N>` | 发布快照并推进 currentVersion |
| `migrate [--dry-run]` | v1→v2 批量迁移（幂等） |
| `export-meta --out <versions.dat> [--dry-run]` | 生成 sp-migrate 描述符存档 |

- 描述符只对 `opaqueCpp=false` 字段生成；opaque 字段跳过并计数。
- 词汇表：原子别名 + 一层容器（`vector/map/opt/array/...`）+ `custom:<typeId>`。
- 自定义类型按 `className`/`aliases` 精确反查；歧义、未解析、含 `const/&/*` 一律明确失败。
- 相邻版本改名按 `objectId` 推导并写入 `renames`；旧快照无 objectId 时保守为空。

### 3.4 查询与检查

| 命令 | 作用 |
|---|---|
| `list [--json]` / `show <key> [--json]` | 类型列表 / 详情 |
| `check [--json]` | 全量检查（退出码 3 表示有问题） |
| `render` | 重新生成 `generated/` |
| `allocator next` / `allocator reserve --count N` | 查看/预留 typeId（local 分配器） |

---

## 4. `--json` 与 `--dry-run`

- 全局 `--json`（任意位置）：
  - 成功：写命令输出单行 `{"ok":true,"command":"add","changed":true,"dryRun":false}`
  - 失败：`{"ok":false,"code":"NotFound","message":"..."}`；退出码不变
  - `check --json`：`{"ok":bool,"problems":[...]}`
- 所有写命令支持 `--dry-run`：完整校验、零写入、不消费令牌、不创建锁。
  `export-meta` / `migrate` 的 dry-run 同样不写文件。

---

## 5. 只读 / 可编辑 GUI

```powershell
sp-type-gui --root <项目根> --port 18081
# 浏览器打开 http://127.0.0.1:18081/
```

- 仅监听 127.0.0.1；页面内注入一次性 `SP_TOKEN`。
- 写操作要求 `operator` + `reason`；成功后写 `registry/.audit.jsonl`（本地、不入库）。
- ask 变更同样走提案/批准/令牌；deny 在界面上直接失败。
- 详细界面与安全模型见 `docs/sp-type使用指南.md` §GUI。

---

## 6. 常见坑（按出现频率）

| 现象 | 原因 / 处理 |
|---|---|
| 命令找不到 registry | 不在项目根目录执行 |
| `exit=-1073741515` / 缺 DLL | 未把 `D:\env\mingw64\bin` 放进 PATH |
| `保护策略为 ask，需要批准` | 先 `protect propose`，再 `protect approve`，执行时带 `--approve <id>` |
| `批准令牌与本次变更不匹配` | 令牌一次性且绑定变更；重新提案 |
| `保护策略为 deny` | 设计禁止；不要尝试绕过 |
| `check` 退出 3 且提示「未签署」 | 手改过 JSON 策略；运行 `ratify --by <人>` |
| `check` 退出 3 且提示「描述符错误」 | 字段类型超出 B1 词汇表；改用 `--opaque` 或调整类型 |
| `export-meta` 报不支持类型 | 明确失败是设计；不要猜测映射 |
| service 分配器 dry-run 报不支持 | 号段需服务端预留，设计排除 |

---

## 7. 退出码

| 码 | 含义 |
|---|---|
| 0 | 成功 |
| 1 | 业务/运行时错误（保护拒绝、审批要求、I/O、锁超时等） |
| 2 | 用法错误（参数、命令） |
| 3 | `check` 发现问题 |

---

## 8. 相关文件

- 详细指南：`docs/sp-type使用指南.md`
- 架构与决策：`.docs/ARCHITECTURE.md`、`.docs/DECISIONS.md`
- 源码：`tools/sp-type/`（CLI/Core）、`tools/sp-type-gui/`、`tools/sp-migrate/`
- 测试：`test/test_sp_type_*.cpp`（19 个 ctest）
