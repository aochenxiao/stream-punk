// 后端 API 封装 + 无后端时的 mock 兜底
import type { Proposal, SnapshotDiff, TypeDetail, TypeSummary, Workspace } from "./types";

let TOKEN = "";
let mockMode = false;

function isMock() {
  return mockMode;
}

async function getJson<T>(path: string): Promise<T> {
  const resp = await fetch(path, { cache: "no-store" });
  if (!resp.ok) {
    const j = await resp.json().catch(() => ({}));
    throw new Error((j as { message?: string }).message || `HTTP ${resp.status}`);
  }
  return resp.json();
}

// 启动时解析 SP_TOKEN：
// 1) 单文件内嵌场景：main.cpp 已把 window.SP_TOKEN 的 "__SP_TOKEN__" 占位符注入成真实 token
// 2) dev / 独立部署场景：从首页 HTML 里正则解析
async function resolveToken(): Promise<void> {
  const w = window as unknown as { SP_TOKEN?: string };
  if (w.SP_TOKEN && w.SP_TOKEN !== "__SP_TOKEN__") {
    TOKEN = w.SP_TOKEN;
    return;
  }
  try {
    const resp = await fetch("/", { cache: "no-store" });
    const html = await resp.text();
    const m = html.match(/window\.SP_TOKEN\s*=\s*"([^"]*)"/);
    if (m && m[1] && m[1] !== "__SP_TOKEN__") TOKEN = m[1];
  } catch {
    /* 无后端，保持 mock */
  }
}

// ---------- 只读 API ----------
export interface Status {
  ok: boolean;
  root: string;
  schemaVersion: number;
  typeCount: number;
  legacyCount: number;
  problems: string[];
}

export async function getStatus(): Promise<Status> {
  try {
    return await getJson<Status>("/api/status");
  } catch {
    mockMode = true;
    return {
      ok: true, root: "（预览模式）", schemaVersion: 1, typeCount: 4, legacyCount: 0,
      problems: [],
    };
  }
}

const MOCK_TYPES: TypeSummary[] = [
  { key: "player", typeId: 1101, className: "Player", status: "active", protection: "allow", objectId: 0, currentVersion: 2, fieldCount: 6, aliases: [] },
  { key: "inventory", typeId: 1102, className: "Inventory", status: "active", protection: "ask", objectId: 0, currentVersion: 1, fieldCount: 5, aliases: [] },
  { key: "guild", typeId: 1201, className: "Guild", status: "draft", protection: "deny", objectId: 0, currentVersion: 3, fieldCount: 7, aliases: [] },
  { key: "item", typeId: 1202, className: "Item", status: "active", protection: "allow", objectId: 0, currentVersion: 1, fieldCount: 4, aliases: [] },
];

export async function getTypes(): Promise<TypeSummary[]> {
  try {
    const j = await getJson<{ ok: boolean; types: TypeSummary[] }>("/api/types");
    return j.types || [];
  } catch {
    mockMode = true;
    return MOCK_TYPES;
  }
}

const MOCK_FIELDS: Record<string, TypeDetail["fields"]> = {
  player: [
    { index: 0, name: "name", type: "std::u8string", defaultValue: '""', effectiveProtection: "allow" },
    { index: 1, name: "level", type: "i32", defaultValue: "1", effectiveProtection: "allow" },
    { index: 2, name: "health", type: "f64", defaultValue: "100.0", effectiveProtection: "ask" },
    { index: 3, name: "items", type: "vector<string>", defaultValue: "{}", effectiveProtection: "allow" },
    { index: 4, name: "score", type: "i32", defaultValue: "0", effectiveProtection: "deny" },
    { index: 5, name: "guildId", type: "optional<i64>", defaultValue: "null", effectiveProtection: "allow" },
  ],
  inventory: [
    { index: 0, name: "slots", type: "i32", defaultValue: "20", effectiveProtection: "allow" },
    { index: 1, name: "items", type: "vector<Item>", defaultValue: "{}", effectiveProtection: "allow" },
  ],
};

export async function getTypeDetail(key: string): Promise<TypeDetail> {
  try {
    return await getJson<TypeDetail>(`/api/types/${encodeURIComponent(key)}`);
  } catch {
    mockMode = true;
    const t = MOCK_TYPES.find((x) => x.key === key);
    if (!t) throw new Error("类型不存在");
    return {
      type: t,
      fields: MOCK_FIELDS[key] || [],
      deletedFields: [],
      versions: t.currentVersion > 1 ? [t.currentVersion - 1] : [],
      policy: { fingerprint: "", default: true, signed: true, signedBy: "", signedAt: "" },
    };
  }
}

export async function getDiff(key: string, from: number, to: number | "current"): Promise<SnapshotDiff> {
  try {
    return await getJson<SnapshotDiff>(`/api/types/${encodeURIComponent(key)}/diff?from=${from}&to=${to}`);
  } catch {
    mockMode = true;
    return {
      ok: true, from, to,
      added: ["score", "guildId"],
      removed: ["hp"],
      renamed: [{ from: "hp", to: "health" }],
      typeChanged: [],
      reordered: [],
    };
  }
}

// ---------- 写操作 ----------
export interface WriteResult {
  ok: boolean;
  message?: string;
  [k: string]: unknown;
}

export async function writeOp(
  path: string,
  body: Record<string, unknown>,
  opts?: { dryRun?: boolean },
): Promise<WriteResult> {
  if (mockMode || !TOKEN) {
    // 预览模式：模拟成功，便于演示交互闭环
    await new Promise((r) => setTimeout(r, 200));
    return { ok: true, preview: true };
  }
  const payload = { ...body, ...(opts?.dryRun ? { dryRun: true } : {}) };
  const resp = await fetch(`/api/write/${path}`, {
    method: "POST",
    headers: { "Content-Type": "application/json", "X-SP-Token": TOKEN },
    body: JSON.stringify(payload),
  });
  const j = (await resp.json()) as WriteResult;
  if (j && j.ok === false) throw new Error(j.message || "操作失败");
  return j;
}

// ---------- 方案（workspace） ----------
export interface WorkspaceList {
  ok: boolean;
  current: string;
  workspaces: Workspace[];
}

export async function getWorkspaces(): Promise<WorkspaceList> {
  try {
    return await getJson<WorkspaceList>("/api/workspaces");
  } catch {
    mockMode = true;
    return { ok: true, current: "", workspaces: [{ root: "(预览)", name: "示例方案" }] };
  }
}

// 切换/卸载方案：root 为空字符串 = 卸载。
export async function switchWorkspace(root: string): Promise<WriteResult> {
  return writeOp("workspace/switch", { root });
}

// 弹出系统「选择文件夹 / 选择文件」对话框（由本机后端进程弹窗——浏览器安全模型
// 拿不到本地绝对路径）。返回的 current 是**方案根**：选文件时后端会自动向上
// 找到含 registry/ 的目录。
export interface BrowseResult {
  ok: boolean;
  cancelled?: boolean;
  current?: string;
  name?: string;
  picked?: string;
  message?: string;
}

export async function browseWorkspace(mode: "folder" | "file", raw = false): Promise<BrowseResult> {
  if (mockMode || !TOKEN) {
    throw new Error("预览模式（未连接后端）下无法弹出系统选择框");
  }
  const resp = await fetch("/api/write/workspace/browse", {
    method: "POST",
    headers: { "Content-Type": "application/json", "X-SP-Token": TOKEN },
    body: JSON.stringify({ mode, raw }),
  });
  const j = (await resp.json().catch(() => ({}))) as BrowseResult;
  if (!resp.ok || j.ok === false) throw new Error(j.message || `HTTP ${resp.status}`);
  return j;
}

// 新建方案：file 指向方案标记文件（xxx.sptype，内容是 JSON）。后端取该路径的父目录作为
// 方案根，跑 init（建 registry/ + config.json）并写标记文件，成功后自动切换过去。
export async function createWorkspace(file: string): Promise<WriteResult> {
  return writeOp("workspace/create", { file });
}

// ---------- 跨语言生成 ----------
export interface GenItem {
  lang: string;
  target?: string;
  status: "ok" | "failed" | "skipped" | "unsupported" | "preview";
  path?: string;
  log?: string;
}
export interface GenResult {
  ok: boolean;
  outDir?: string;
  renderStatus?: string;
  renderLog?: string;
  meta?: string;
  results?: GenItem[];
  message?: string;
}

// 后端：render 刷新 C++ 生成物 → export-meta → 逐语言调 sp-gen 落盘到 outDir/<LANG>/
export async function generate(langs: string[], outDir: string, dryRun = false): Promise<GenResult> {
  if (mockMode || !TOKEN) {
    throw new Error("预览模式（未连接后端）下不能生成");
  }
  const resp = await fetch("/api/write/gen", {
    method: "POST",
    headers: { "Content-Type": "application/json", "X-SP-Token": TOKEN },
    body: JSON.stringify({ langs, outDir, dryRun }),
  });
  const j = (await resp.json().catch(() => ({}))) as GenResult;
  if (!resp.ok || j.ok === false) throw new Error(j.message || `HTTP ${resp.status}`);
  return j;
}

// ---------- 提案 ----------
export async function getProposals(): Promise<Proposal[]> {
  try {
    const j = await getJson<{ ok: boolean; proposals: Proposal[] }>("/api/proposals");
    return j.proposals || [];
  } catch {
    mockMode = true;
    return [];
  }
}

export function resolveMockMode(): boolean {
  return mockMode;
}

export { isMock, resolveToken };
