# sp-type 部署与运维手册

适用版本：sp-type 0.1.0（仓库基线 `991c6d1`）
覆盖对象：`sp-type`（CLI）、`sp-type-gui`（本机 Web GUI）、`sp-type-service`（ID 分配服务）、备份/恢复与审计导出脚本。

---

## 1. 构建与运行前置

### 1.1 构建目录与命令

必须 out-of-source 构建（根 `CMakeLists.txt` 禁止 in-source build）。

```bash
# 在仓库根执行；-DBUILD_TESTS=ON 才会生成测试目标
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON
cmake --build build --target sp-type sp-type-gui sp-type-service -j
```

产物位置（相对构建目录）：

| 目标 | 产物 |
|---|---|
| `sp-type` | `build/tools/sp-type/sp-type.exe` |
| `sp-type-gui` | `build/tools/sp-type-gui/sp-type-gui.exe` |
| `sp-type-service` | `build/tools/sp-type-service/sp-type-service.exe` |

本次验证使用的实际构建目录：

```text
D:/build/builds/project-stream-punk-worktrees-p0-9200f1/cmake/debug
  └─ tools/sp-type/sp-type.exe
```

### 1.2 运行前置（Windows / MinGW）

- 构建产物依赖 MinGW 运行库。未把运行库目录加入 `PATH` 时，进程会以 `0xC0000139`（缺入口点）直接退出。
- 运行前设置：

```powershell
$env:PATH = "D:\env\mingw64\bin;$env:PATH"
```

- 所有命令都相对**当前工作目录**解析工作区（`sp-type` 不向上查找项目根）。先 `cd` 到含 `registry/`（或准备初始化的）目录。

### 1.3 工作区初始化

```bash
sp-type init                 # 创建 registry/config.json、registry/types/、registry/versions/、generated/
sp-type check                # 校验登记表 + 生成物是否最新
sp-type render               # 重新生成 generated/
```

退出码：`0` 成功；`1` 运行期错误；`2` 参数错误；`3` `check` 发现问题。

---

## 2. CLI 常用命令

```bash
sp-type init
sp-type add player --class Player
sp-type field add player level --type sp::i32 --default 0
sp-type version publish player --version 1
sp-type render
sp-type check
sp-type list [--status active|deleted|all] [--json]
sp-type show player [--json]
sp-type export-meta --out versions.dat [--dry-run]
sp-type migrate [--dry-run]
```

字段类型使用登记白名单（如 `sp::i32`、`sp::i64`、`sp::string`）。写成 `int32_t` 这类未登记别名会被 `check` 判为
`未登记的原子/容器/自定义类型`。

---

## 3. Web GUI（`sp-type-gui`）

### 3.1 启动

```bash
sp-type-gui --root <项目根> --port 18081
```

- 默认 `--root` 为当前目录，默认端口 `18081`。
- 只监听 `127.0.0.1`，不对外暴露。
- 浏览器打开 `http://127.0.0.1:18081`。
- 启动时生成 16 位十六进制随机 token，注入页面 `window.SP_TOKEN`，不写日志。

### 3.2 操作身份与审计

- 页面顶部填写 `operator`（保存在浏览器 localStorage）和 `reason`。
- 写请求必须带 `operator`；除 `render` / `ratify` 外必须带 `reason`。
- 写接口要求 `X-SP-Token` 头，值来自页面 `window.SP_TOKEN`；`Origin`（若存在）必须等于 `http://127.0.0.1:<port>`。
- 成功且非 `dryRun` 的写操作向 `registry/.audit.jsonl` 追加一行：

```json
{"ts":"...","operator":"...","action":"/api/write/render","key":"","field":"","reason":"...","dryRun":false}
```

失败与 `dryRun` 不写审计。审计文件已列入 `.gitignore`，不入库。

### 3.3 端口与防火墙

- 服务只绑定回环地址，**不需要**为 18081 添加入站防火墙规则，也不要改成 `0.0.0.0`。
- 端口被占用时 GUI 启动失败，换端口：`--port 18082`。
- 需要远程访问时，用 SSH 隧道把远端 18081 转发到本机回环，不要直接暴露服务。

### 3.4 写操作范围

GUI 写接口是 CLI 的继电器（JSON → argv → `run_cli()`），写锁、`deny`、`ask` 提案/一次性令牌、签署、
`check_save`、原子写与 CLI 完全同源。CLI 没有的命令，GUI 也做不了。

---

## 4. ID 分配服务（`sp-type-service`，按需）

多人/多 Agent 并发 `add` 时使用服务分配器；单人或串行执行保持默认 `local`。

```bash
sp-type-service --port 18080 --data ./data
sp-type config set allocator service
sp-type config set service.url http://127.0.0.1:18080
sp-type allocator status
```

- 服务端按数据目录内的分配日志（`data_dir/ids.log`，一行一条 JSON）重放高水位。
- 服务不可用时 `add` 直接报 `ID 分配服务不可用（<url>）`，**不会静默回退本地分配**。
- 服务端只应部署在受信网络；未做 TLS/鉴权时不要暴露到公网。

---

## 5. 备份与恢复

脚本：`.test/sp_type_backup_restore.ps1`（UTF-8 BOM，兼容 Windows PowerShell 5）

```powershell
powershell -ExecutionPolicy Bypass -File .test\sp_type_backup_restore.ps1 `
  -SpType <sp-type.exe> -Workspace <项目根> -BackupRoot <备份根目录> [-Keep]
```

脚本行为：

1. 备份 `<Workspace>/registry`（`types/`、`versions/`、`ids.json`、`config.json`、`policy-signatures.json`、
   `.proposals/` 等；排除 `.lock` 与 `*.tmp`），逐文件 SHA-256 比对源与备份。
2. 模拟损坏：删除 1 个类型文件，把 `ids.json` 截断为前 12 字节。
3. 恢复：清空 `registry`（保留 `.lock`）后从备份整体回填，再次逐文件校验 SHA-256。
4. 在恢复后的工作区执行 `sp-type render` 与 `sp-type check`，两者退出码必须为 0。

退出码：`0` 通过；`1` 校验失败；`2` 前置条件不满足。
成功且未加 `-Keep` 时删除本次备份目录；失败时保留备份目录便于排查。

### 5.1 演练结论（2026-12-09 实测）

工作区包含 2 个类型、1 个版本快照、1 个待批提案、1 条审计记录，共 8 个 registry 文件：

| 步骤 | 结果 |
|---|---|
| 备份一致性（SHA-256） | 8/8 文件匹配 |
| 损坏后 `sp-type check` | 退出码 **3**（4 个问题：生成物过期 + `ids.json` 解析失败） |
| 恢复后哈希一致性 | 8/8 文件匹配 |
| 恢复后 `sp-type render` | 退出码 **0**（重新生成 7 个文件） |
| 恢复后 `sp-type check` | 退出码 **0**（`检查通过：登记表与生成物均为最新`） |
| 脚本总退出码 | **0** |

非 `-Keep` 路径也已验证：备份目录在成功后自动删除。

注意：恢复会覆盖 `registry` 当前内容。若工作区在备份之后已有新写入，这些写入会丢失；生产环境先停写再备份/恢复。

---

## 6. 审计导出

脚本：`.test/sp_type_audit_export.ps1`（UTF-8 BOM，兼容 Windows PowerShell 5）

```powershell
powershell -ExecutionPolicy Bypass -File .test\sp_type_audit_export.ps1 `
  -Workspace <项目根> -Out <输出文件.json>
```

读取并汇总：

| 输入 | 缺失时 |
|---|---|
| `registry/.audit.jsonl`（逐行 JSON） | `audit=[]` |
| `registry/.proposals/*.json` | `proposals=[]` |
| `registry/policy-signatures.json` | `signatures={}` |
| `registry/versions/<key>/*.json` | `versions={}` |

输出结构：

```json
{
  "generatedAt": "2026-12-09T10:19:42Z",
  "auditCount": 1,
  "audit": [ { "ts": "...", "operator": "...", "action": "...", "key": "", "field": "", "reason": "...", "dryRun": false } ],
  "proposals": [ { "id": "...", "key": "...", "field": "...", "op": "...", "oldValue": "...", "newValue": "...", "policy": "ask", "status": "pending", "...": "..." } ],
  "signatures": { "schemaVersion": 1, "signatures": { "<key>": { "fingerprint": "...", "signedAt": "...", "signedBy": "..." } } },
  "versions": { "<key>": [1, 2] },
  "parseErrors": [ { "file": ".audit.jsonl", "line": 2, "error": "无效的 JSON 基元: ..." } ]
}
```

- 坏 JSON 行/文件记入 `parseErrors` 并继续，不中断导出。
- `versions` 的版本号按数值升序。
- 输出文件为 UTF-8（无 BOM）。

实测（2026-12-09）：

- 审计样本中 1 条来自 GUI `POST /api/write/render`（operator=`agent-r4`），另 1 行是故意写入的坏 JSON。
- 导出结果：`audit=1 proposals=1 versions=1 parseErrors=1`，退出码 **0**。
- 空工作区（仅空 `registry/`）导出：`audit=0 proposals=0 versions=0 parseErrors=0`，退出码 **0**。

---

## 7. 升级与回滚

升级：

1. 停止写入（关闭 GUI，确认没有 CLI 写命令在跑）。
2. 用备份脚本备份 `registry`。
3. 替换 `sp-type.exe` / `sp-type-gui.exe`。
4. 在项目根执行 `sp-type check`；若提示旧格式，先 `sp-type migrate --dry-run` 查看计划，再 `sp-type migrate`。
5. `sp-type render` 更新生成物，再 `sp-type check` 确认退出码 0。

回滚：

1. 停写。
2. 恢复旧版本可执行文件。
3. 从升级前备份回填 `registry`（备份脚本的备份目录，或手工复制）。
4. `sp-type render` + `sp-type check` 验证。

注意：`registry/versions/<key>/<N>.json` 约定只追加不覆盖；回滚会丢弃升级后产生的版本快照与提案，
`.proposals/` 与会话一次性批准令牌不会自动迁移。

---

## 8. 故障排查

| 现象 | 原因 / 处理 |
|---|---|
| 进程启动即退出，退出码 `0xC0000139` | MinGW 运行库不在 `PATH`；把 `D:\env\mingw64\bin` 加到 `PATH` 最前 |
| `等待文件锁超时（已等待 5000 ms）` | 另一进程正在写登记表。等待并重试；不要删除 `registry/.lock`（锁是文件句柄上的 advisory lock，删文件不能释放） |
| `保护策略为 ask，需要批准` | 先 `sp-type protect propose ...` 生成提案，再 `sp-type protect approve <id> --by <人>`，执行命令带 `--approve <id>`；令牌一次性 |
| `策略变更未签署: <key>` | 手改过 `protection`；执行 `sp-type ratify --by <签署人>` 全量重签 |
| `check` 退出码 3，提示生成物过期 | 执行 `sp-type render` 后重跑 `check` |
| `未登记的原子/容器/自定义类型` | 字段类型不在白名单；改用 `sp::i32` 等已登记类型，或先在登记表中登记 |
| GUI 启动失败 / bind 失败 | 端口被占用或 `--root` 下配置损坏；换端口，先修 `registry/config.json` |
| GUI 写请求 403 | 缺 `X-SP-Token` / token 不匹配 / `Origin` 不是 `http://127.0.0.1:<port>` |
| GUI 写请求 400 `Content-Type` | 必须 `application/json`，请求体上限 64KB |
| `ids.json` 损坏 | 从备份恢复；不要直接删除（会导致已分配号被重发） |
| 备份脚本失败并保留备份目录 | 按输出中的 `[失败]` 行定位；备份目录路径已打印，可人工回填 |
| PowerShell 中文乱码 | 两个脚本均为 UTF-8 BOM；用 Windows PowerShell 5 直接运行，或 `-ExecutionPolicy Bypass` |
