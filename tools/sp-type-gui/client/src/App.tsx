import { useCallback, useEffect, useMemo, useRef, useState } from "react";
import type { Proposal, TypeDetail, TypeSummary, Workspace } from "./lib/types";
import {
  browseWorkspace, createWorkspace, generate, getDiff, getProposals, getStatus, getTypeDetail,
  getTypes, getWorkspaces, resolveToken, switchWorkspace, writeOp, type GenResult,
} from "./lib/api";
import { cn, statusText, typeColor } from "./lib/utils";
import { Button, Card, Combobox, Icon, Input, Modal, PolicyPill, Tooltip } from "./components/ui";

// 路径归一化：后端在 Windows 上可能返回 D:\a\b 或 D:/a/b，前端比较「当前方案」必须统一。
const normPath = (p: string) => cleanPath(p).toLowerCase();
const cleanPath = (p: string) => (p || "").replace(/\\/g, "/").replace(/\/+$/, "");
const baseName = (p: string) => cleanPath(p).split("/").filter(Boolean).pop() || "";
// 方案入口 = 根目录下与目录同名的标记文件（后端 create/browse 都按这个约定）
const markerPath = (root: string) => {
  if (!root) return "";
  const dir = cleanPath(root);
  return `${dir}/${baseName(dir)}.sptype`;
};
// 输入可能是标记文件路径，也可能只是目录：统一还原成方案根
const rootOfInput = (v: string) => {
  const p = cleanPath(v);
  return p.toLowerCase().endsWith(".sptype") ? p.replace(/\/[^/]*$/, "") : p;
};

// 跨语言目标：key 与后端 sp-gen 映射一致
const LANGS = [
  { key: "TS", name: "TypeScript", color: "#3178C6" },
  { key: "JS", name: "JavaScript", color: "#F7DF1E" },
  { key: "Py", name: "Python", color: "#3776AB" },
  { key: "Java", name: "Java", color: "#ED8B00" },
  { key: "Go", name: "Go", color: "#00ADD8" },
  { key: "Rust", name: "Rust", color: "#CE412B" },
  { key: "Kotlin", name: "Kotlin", color: "#7F52FF" },
];
const ALL_LANG_KEYS = LANGS.map((l) => l.key);

// 字段类型的候选（描述符白名单里的常见写法）。组合框允许自由输入，
// 这里只负责「不用背拼写」——拼错的类型导出时才报错，所以先给最常用的一批。
const TYPE_SUGGESTIONS = [
  "sp::i8", "sp::i16", "sp::i32", "sp::i64",
  "sp::u8", "sp::u16", "sp::u32", "sp::u64",
  "sp::f32", "sp::f64", "sp::bl", "sp::ch", "sp::string", "sp::path",
  "std::vector<sp::i32>", "std::vector<sp::i64>", "std::vector<sp::string>",
  "std::optional<sp::i64>", "std::optional<sp::string>",
  "std::set<sp::i32>", "std::map<sp::string,sp::i32>",
];

// className → 建议的 key（小写 + 非字母数字转下划线）
const keyFromName = (name: string) =>
  name
    .trim()
    .replace(/([a-z0-9])([A-Z])/g, "$1_$2")
    .replace(/[^A-Za-z0-9]+/g, "_")
    .replace(/^_+|_+$/g, "")
    .toLowerCase() || "type";

const opLabel = (op: string) =>
  ({
    "set-type": "改类型",
    rename: "改名",
    move: "调序",
    remove: "删字段",
    delete: "删类型",
    "rename-class": "类型改名",
  })[op] || op;

const policyText = (l: string) =>
  ({ allow: "允许", ask: "需审批", deny: "禁止" })[l] || l;

const lsGet = (k: string, fallback: string): string => {
  try {
    return localStorage.getItem(k) ?? fallback;
  } catch {
    return fallback;
  }
};
const lsSet = (k: string, v: string) => {
  try {
    localStorage.setItem(k, v);
  } catch {
    /* sandbox iframe 下 localStorage 可能不可用，忽略 */
  }
};

// 字段表列宽（表头分隔线可拖动，宽度持久化）
type FieldCols = { name: number; type: number; def: number; policy: number; actions: number };
const FIELD_COL_MIN: FieldCols = { name: 90, type: 100, def: 100, policy: 64, actions: 88 };
const FIELD_COL_DEFAULT: FieldCols = { name: 180, type: 200, def: 260, policy: 80, actions: 96 };

interface PendingOp {
  path: string;
  body: Record<string, unknown>;
  label: string;
}
// 本地草稿快照：所有编辑先作用在它上面（GUI 立即变），保存时再逐条落盘
interface Snap {
  types: TypeSummary[];
  details: Record<string, TypeDetail>;
}
interface UndoEntry {
  before: Snap;
  after: Snap;
  op: PendingOp;
}
interface DialogField {
  name: string;
  label: string;
  placeholder?: string;
  defaultValue?: string;
  // 带 browse 的字段在输入框右侧渲染「选择…」按钮，点开系统对话框
  browse?: "folder" | "file";
}
interface DialogState {
  title: string;
  fields: DialogField[];
  message?: string;
  submitText?: string;
  danger?: boolean;
  onSubmit: (values: Record<string, string>) => void;
}
type EditTarget = { key: string; field: string; prop: "name" | "type" | "default" } | null;

export default function App() {
  const [types, setTypes] = useState<TypeSummary[]>([]);
  const [details, setDetails] = useState<Record<string, TypeDetail>>({});
  const [selected, setSelected] = useState<string | null>(null);
  const [editing, setEditing] = useState<EditTarget>(null);
  const [mock, setMock] = useState(false);
  // 草稿：ops 待落盘的操作；undo/redo 保存整份快照，撤销时直接还原
  const [ops, setOps] = useState<PendingOp[]>([]);
  const [undoStack, setUndoStack] = useState<UndoEntry[]>([]);
  const [redoStack, setRedoStack] = useState<UndoEntry[]>([]);
  const [saving, setSaving] = useState(false);
  const [operator, setOperator] = useState(() => lsGet("sp-operator", ""));
  const [reason, setReason] = useState("");
  const [toast, setToast] = useState("");
  const [query, setQuery] = useState("");
  const [diff, setDiff] = useState<{ added: string[]; removed: string[]; renamed: { from: string; to: string }[] } | null>(null);
  const [dialog, setDialog] = useState<DialogState | null>(null);
  const [workspaces, setWorkspaces] = useState<Workspace[]>([]);
  const [currentRoot, setCurrentRoot] = useState("");
  const [proposals, setProposals] = useState<Proposal[]>([]);
  const [showJson, setShowJson] = useState(false);
  const [showVersions, setShowVersions] = useState(false);
  const [langs, setLangs] = useState<string[]>(() => {
    const raw = lsGet("sp-langs", "TS");
    const arr = raw.split(",").filter((k) => ALL_LANG_KEYS.includes(k));
    return arr.length ? arr : ["TS"];
  });
  const [outDir, setOutDir] = useState<string>(() => lsGet("sp-outdir", "generated"));
  // 左侧栏宽度：右边缘可拖拽，宽度记在 localStorage
  const [sideW, setSideW] = useState<number>(() => {
    const n = parseInt(lsGet("sp-side-width", "300"), 10);
    return Number.isFinite(n) ? Math.min(560, Math.max(220, n)) : 300;
  });
  useEffect(() => {
    lsSet("sp-side-width", String(sideW));
  }, [sideW]);
  const [cols, setCols] = useState<FieldCols>(() => {
    try {
      const raw = JSON.parse(lsGet("sp-field-cols", "null")) as Partial<FieldCols> | null;
      if (raw && typeof raw === "object") {
        const out = { ...FIELD_COL_DEFAULT };
        (Object.keys(out) as (keyof FieldCols)[]).forEach((k) => {
          const n = Number(raw[k]);
          if (Number.isFinite(n)) out[k] = Math.max(FIELD_COL_MIN[k], Math.min(600, n));
        });
        return out;
      }
    } catch {
      /* 坏数据回落默认值 */
    }
    return FIELD_COL_DEFAULT;
  });
  useEffect(() => {
    lsSet("sp-field-cols", JSON.stringify(cols));
  }, [cols]);
  const colTemplate = `36px ${cols.name}px ${cols.type}px ${cols.def}px ${cols.policy}px ${cols.actions}px`;
  const tableMinWidth = 36 + cols.name + cols.type + cols.def + cols.policy + cols.actions;
  // 最近用过的输出目录，给组合框做候选（和方案路径共用同一套交互）
  const [recentOutDirs, setRecentOutDirs] = useState<string[]>(() => {
    try {
      const arr = JSON.parse(lsGet("sp-outdir-recent", "[]"));
      return Array.isArray(arr) ? arr.filter((x): x is string => typeof x === "string") : [];
    } catch {
      return [];
    }
  });
  const [genning, setGenning] = useState(false);
  const [genResult, setGenResult] = useState<GenResult | null>(null);
  // 方案组合框：输入即过滤，不再用下拉菜单
  const [wsQuery, setWsQuery] = useState("");
  // 行内新建类型 / 行内改类型名
  const [creating, setCreating] = useState(false);
  const [newName, setNewName] = useState("");
  const [newKey, setNewKey] = useState("");
  const [renaming, setRenaming] = useState<{ key: string; draft: string } | null>(null);
  // 字段拖拽排序
  const [dragFrom, setDragFrom] = useState<number | null>(null);
  // 落点：命中某行的上半区=插到它前面，下半区=插到它后面
  const [dragOver, setDragOver] = useState<{ index: number; before: boolean } | null>(null);
  // 行内新建字段（待输入行）
  const [newField, setNewField] = useState<{ name: string; type: string; def: string } | null>(null);
  // 提案引导：保存遇到 ask 字段被拦时，提示用户走提案
  const [guide, setGuide] = useState<{ key: string; label: string; field?: string; op?: string } | null>(null);
  // 编辑受保护字段时在表格上方给出的提示
  const [editGuard, setEditGuard] = useState<{ field: string; level: string } | null>(null);
  const selectedRef = useRef<string | null>(null);

  useEffect(() => {
    selectedRef.current = selected;
  }, [selected]);

  const flash = useCallback((msg: string) => {
    setToast(msg);
    setTimeout(() => setToast(""), 2800);
  }, []);

  const rememberOutDir = useCallback((v: string) => {
    const d = v.trim();
    if (!d) return;
    setRecentOutDirs((prev) => {
      const next = [d, ...prev.filter((x) => x !== d)].slice(0, 8);
      lsSet("sp-outdir-recent", JSON.stringify(next));
      return next;
    });
  }, []);

  const startSideResize = useCallback(
    (e: React.MouseEvent) => {
      e.preventDefault();
      const startX = e.clientX;
      const startW = sideW;
      const onMove = (ev: MouseEvent) => setSideW(Math.min(560, Math.max(220, startW + (ev.clientX - startX))));
      const onUp = () => {
        document.removeEventListener("mousemove", onMove);
        document.removeEventListener("mouseup", onUp);
        document.body.style.cursor = "";
      };
      document.body.style.cursor = "col-resize";
      document.addEventListener("mousemove", onMove);
      document.addEventListener("mouseup", onUp);
    },
    [sideW],
  );

  const startColResize = useCallback(
    (key: keyof FieldCols, e: React.MouseEvent) => {
      e.preventDefault();
      e.stopPropagation();
      const startX = e.clientX;
      const startW = cols[key];
      const onMove = (ev: MouseEvent) =>
        setCols((c) => ({ ...c, [key]: Math.max(FIELD_COL_MIN[key], Math.min(600, startW + (ev.clientX - startX))) }));
      const onUp = () => {
        document.removeEventListener("mousemove", onMove);
        document.removeEventListener("mouseup", onUp);
        document.body.style.cursor = "";
      };
      document.body.style.cursor = "col-resize";
      document.addEventListener("mousemove", onMove);
      document.addEventListener("mouseup", onUp);
    },
    [cols],
  );

  // 输出目录一律显示完整路径：相对路径按当前方案根展开
  const absOutDir = useCallback(
    (v: string) => {
      const d = cleanPath(v.trim() || "generated");
      return /^[a-zA-Z]:\//.test(d) || d.startsWith("/") ? d : currentRoot ? `${cleanPath(currentRoot)}/${d}` : d;
    },
    [currentRoot],
  );
  useEffect(() => {
    if (!currentRoot) return;
    setOutDir((prev) => absOutDir(prev));
  }, [currentRoot, absOutDir]);

  const setSelectedCache = useCallback((key: string) => {
    lsSet("sp-selected", key);
  }, []);

  const refreshAll = useCallback(async () => {
    const s = await getStatus();
    setMock(s.root.includes("预览"));
    const ws = await getWorkspaces();
    setWorkspaces(ws.workspaces);
    setCurrentRoot(ws.current);
    const t = await getTypes();
    setTypes(t);
    const pairs = await Promise.all(
      t.map(async (x) => {
        try {
          return [x.key, await getTypeDetail(x.key)] as const;
        } catch {
          return null;
        }
      }),
    );
    const map: Record<string, TypeDetail> = {};
    pairs.forEach((p) => {
      if (p) map[p[0]] = p[1];
    });
    setDetails(map);
    if (t.length) {
      const cur = selectedRef.current;
      const keep = cur && t.some((x) => x.key === cur) ? cur : t[0].key;
      setSelected(keep);
      setSelectedCache(keep);
    } else {
      setSelected(null);
    }
    setProposals(await getProposals());
  }, [setSelectedCache]);

  const switchWorkspaceByRoot = useCallback(async (root: string) => {
    try {
      await switchWorkspace(root);
      flash(root ? "已切换方案" : "已卸载方案");
      setEditing(null);
      setGenResult(null);
      await refreshAll();
    } catch (e) {
      flash(String(e));
    }
  }, [flash, refreshAll]);

  const loadByFile = useCallback(async () => {
    flash("已打开系统窗口，请选择方案文件（*.sptype）…");
    try {
      const r = await browseWorkspace("file");
      if (r.cancelled) {
        flash("已取消选择");
        return;
      }
      if (r.current) await switchWorkspaceByRoot(r.current);
    } catch (e) {
      flash(String(e));
    }
  }, [flash, switchWorkspaceByRoot]);

  const createNewWorkspace = useCallback(() => {
    setTimeout(() => {
      const parent = cleanPath(currentRoot).split("/").slice(0, -1).join("/");
      setDialog({
        title: "新建方案",
        message: "选一个存放位置，再填方案名即可（后缀 .sptype 可省略）。目录不存在会自动创建并初始化 registry/ 与 config.json。",
        fields: [
          { name: "dir", label: "存放位置（可点右侧选择）", placeholder: "如 D:/project", defaultValue: parent, browse: "folder" },
          { name: "name", label: "方案名称（只填名字也行）", placeholder: "如 my-scheme" },
        ],
        submitText: "创建并切换",
        onSubmit: (v) => {
          const isAbs = (p: string) => /^[a-zA-Z]:\//.test(p) || p.startsWith("/");
          const dir = cleanPath((v.dir || "").trim());
          const typed = cleanPath((v.name || "").trim());
          let target = "";
          if (typed && (isAbs(typed) || typed.includes("/"))) {
            target = typed; // 名称里写了完整路径：直接当方案目录
          } else if (typed) {
            if (!dir) {
              flash("请先选择存放位置（或直接填写完整路径）");
              return;
            }
            target = `${dir}/${typed}`;
          } else if (dir) {
            target = dir; // 只选了目录：目录本身就是方案目录
          }
          target = target.replace(/\.sptype$/i, "");
          if (!target) {
            flash("请选择存放位置或填写方案名称");
            return;
          }
          void (async () => {
            try {
              await createWorkspace(target);
              flash("已创建并切换方案：" + (baseName(target) || target));
              await refreshAll();
            } catch (e) {
              flash(String(e));
            }
          })();
        },
      });
    }, 0);
  }, [currentRoot, flash, refreshAll]);

  useEffect(() => {
    (async () => {
      await resolveToken();
      await refreshAll();
    })();
  }, [refreshAll]);

  const selectType = useCallback((key: string) => {
    setSelected(key);
    setSelectedCache(key);
    setDiff(null);
    setEditing(null);
    setGenResult(null);
    setNewField(null);
    setGuide(null);
    setEditGuard(null);
  }, [setSelectedCache]);

  const queue = useCallback(
    (op: PendingOp, mutate?: (draft: Snap) => void) => {
      const before: Snap = { types, details };
      let after = before;
      if (mutate) {
        after = structuredClone({ types, details }) as Snap;
        mutate(after);
        setTypes(after.types);
        setDetails(after.details);
      }
      setUndoStack((u) => [...u.slice(-99), { before, after, op }]);
      setRedoStack([]);
      setOps((o) => [...o, op]);
      flash((mutate ? "已修改：" : "已加入待执行：") + op.label);
    },
    [types, details, flash],
  );

  const undo = useCallback(() => {
    if (!undoStack.length) return;
    const e = undoStack[undoStack.length - 1];
    setUndoStack(undoStack.slice(0, -1));
    setRedoStack([...redoStack, e]);
    setOps(ops.slice(0, -1));
    setTypes(e.before.types);
    setDetails(e.before.details);
    flash("已撤销：" + e.op.label);
  }, [undoStack, redoStack, ops, flash]);

  const redo = useCallback(() => {
    if (!redoStack.length) return;
    const e = redoStack[redoStack.length - 1];
    setRedoStack(redoStack.slice(0, -1));
    setUndoStack([...undoStack, e]);
    setOps([...ops, e.op]);
    setTypes(e.after.types);
    setDetails(e.after.details);
    flash("已重做：" + e.op.label);
  }, [undoStack, redoStack, ops, flash]);

  // 保存：把草稿里记下的操作按顺序逐条落盘，成功后以服务端为准重载
  const save = useCallback(async () => {
    if (!ops.length) return;
    if (!operator.trim()) {
      flash("请先填写 operator（写在底栏）");
      return;
    }
    setSaving(true);
    let done = 0;
    for (const op of ops) {
      const body: Record<string, unknown> = { ...op.body, operator: operator.trim() };
      // 后端对这些操作强制要求 reason；用户没填就用操作描述，保证审计里仍有可读内容
      body.reason = reason.trim() || op.label;
      try {
        await writeOp(op.path, body, { dryRun: false });
        done += 1;
      } catch (e) {
        // 失败就停在这里：草稿保留（界面别跳回服务端状态），否则用户会看到"改动没了"却还有未保存项
        const msg = String(e);
        const needProposal = /ask|propose|批准|ApprovalRequired|提案/i.test(msg);
        if (needProposal) {
          const key = String(op.body.key ?? "");
          setGuide({ key, label: op.label, field: String(op.body.name ?? op.body.field ?? ""), op: op.path });
        }
        flash(needProposal
          ? `「${op.label}」受保护：请先在左侧提案卡片发起提案并批准，再回来保存`
          : `第 ${done + 1} 条失败（${op.label}）：${msg}`);
        setSaving(false);
        setOps((cur) => cur.slice(done));
        return;
      }
    }
    setSaving(false);
    setOps([]);
    setUndoStack([]);
    setRedoStack([]);
    flash(`已保存 ${done} 项改动`);
    await refreshAll();
  }, [ops, operator, reason, refreshAll, flash]);

  // 放弃全部草稿：丢掉操作与撤销栈，重新从服务端加载
  const discard = useCallback(async () => {
    if (!ops.length) return;
    setOps([]);
    setUndoStack([]);
    setRedoStack([]);
    await refreshAll();
    flash("已放弃全部未保存改动");
  }, [ops.length, refreshAll, flash]);

  // Ctrl+Z / Ctrl+Shift+Z / Ctrl+Y
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (!(e.ctrlKey || e.metaKey)) return;
      const k = e.key.toLowerCase();
      if (k === "z" && !e.shiftKey) {
        e.preventDefault();
        undo();
      } else if ((k === "z" && e.shiftKey) || k === "y") {
        e.preventDefault();
        redo();
      } else if (k === "s") {
        e.preventDefault();
        void save();
      }
    };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, [undo, redo, save]);

  // ---------- 生成 ----------
  const toggleLang = (key: string) => {
    setLangs((cur) => {
      const next = cur.includes(key) ? cur.filter((k) => k !== key) : [...cur, key];
      lsSet("sp-langs", next.join(","));
      return next;
    });
  };

  const runGenerate = useCallback(async () => {
    if (!langs.length) {
      flash("先选至少一个目标语言");
      return;
    }
    setGenning(true);
    lsSet("sp-outdir", outDir);
    try {
      const r = await generate(langs, outDir || "generated");
      setGenResult(r);
      const ok = (r.results ?? []).filter((x) => x.status === "ok").length;
      const bad = (r.results ?? []).filter((x) => x.status === "failed").length;
      const skip = (r.results ?? []).filter((x) => x.status === "skipped").length;
      flash(`生成完成：成功 ${ok}${bad ? ` / 失败 ${bad}` : ""}${skip ? ` / 跳过 ${skip}` : ""}`);
    } catch (e) {
      flash(String(e));
    } finally {
      setGenning(false);
    }
  }, [langs, outDir, flash]);

  // ---------- 类型级操作 ----------
  // 新建类型：不弹遮罩框，直接在列表末尾插入一行可编辑的"新类型"
  const startCreate = () => {
    setCreating(true);
    setNewName("");
    setNewKey("");
  };
  const commitCreate = () => {
    const name = newName.trim();
    if (!name) {
      flash("请填写类型名");
      return;
    }
    // key 只是登记文件名/接口参数，不是 C++ 标识：统一小写、非法字符转下划线，
    // 重名时自动加序号（hero → hero_2 → hero_3…），不让它挡住建类型。
    let base = (newKey.trim() || keyFromName(name))
      .toLowerCase()
      .replace(/[^a-z0-9_]/g, "_")
      .replace(/^_+|_+$/g, "");
    if (!base || /^[0-9]/.test(base)) base = "t_" + base;
    let key = base;
    for (let i = 2; types.some((t) => t.key === key); ++i) key = `${base}_${i}`;
    queue({ path: "add", body: { key, className: name }, label: `新增类型 ${key}` }, (d) => {
      const summary: TypeSummary = {
        key, className: name, typeId: 0, status: "draft", protection: "allow",
        objectId: 0, currentVersion: 0, fieldCount: 0, aliases: [],
      };
      d.types = [...d.types, summary];
      d.details[key] = {
        type: summary, fields: [], deletedFields: [], versions: [],
        policy: { fingerprint: "", default: true, signed: false, signedBy: "", signedAt: "" },
      };
    });
    setSelected(key);
    setCreating(false);
    setNewName("");
    setNewKey("");
  };

  // 类型改名：行内编辑（双击类型名或铅笔）
  const commitTypeRename = (key: string, current: string, draft: string) => {
    setRenaming(null);
    const cn = draft.trim();
    if (!cn || cn === current) return;
    queue({ path: "rename", body: { key, className: cn }, label: `类型改名 ${key} → ${cn}` }, (d) => {
      d.types = d.types.map((t) => (t.key === key ? { ...t, className: cn } : t));
      if (d.details[key]) d.details[key].type = { ...d.details[key].type, className: cn };
    });
  };
  const deleteType = (key: string) => {
    setDialog({
      title: "删除类型",
      message: `确认删除类型「${key}」？将写墓碑（typeId 永不复用），历史版本保留。`,
      fields: [],
      submitText: "删除",
      danger: true,
      onSubmit: () =>
        queue({ path: "delete", body: { key }, label: "删除类型 " + key }, (d) => {
          d.types = d.types.map((t) => (t.key === key ? { ...t, status: "deleted" } : t));
          if (d.details[key]) d.details[key].type = { ...d.details[key].type, status: "deleted" };
        }),
    });
  };
  const publishVersion = (key: string, current: number) => {
    const next = (current ?? 0) + 1;
    setDialog({
      title: "发布版本",
      fields: [{ name: "version", label: "版本号", placeholder: `如 ${next}`, defaultValue: String(next) }],
      onSubmit: (v) => {
        const ver = v.version?.trim();
        if (!ver) return;
        queue({ path: "version/publish", body: { key, version: ver }, label: `发布 ${key} v${ver}` }, (d) => {
          const det = d.details[key];
          if (!det) return;
          const n = Number(ver);
          if (!det.versions.includes(n)) det.versions = [...det.versions, n].sort((a, b) => a - b);
          det.type = { ...det.type, currentVersion: n };
        });
      },
    });
  };

  // ---------- 字段级操作 ----------
  // 添加字段：不弹框，直接在字段表末尾长出一行待输入的行
  const startAddField = () => {
    setNewField({ name: "", type: "sp::i32", def: "" });
  };
  const commitNewField = (key: string) => {
    if (!newField) return;
    const name = newField.name.trim();
    if (!name) {
      flash("请填写字段名");
      return;
    }
    const type = newField.type.trim() || "sp::i32";
    const def = newField.def.trim();
    const body: Record<string, unknown> = { key, name, type };
    if (def) body.defaultValue = def;
    queue({ path: "field/add", body, label: "添加字段 " + name }, (d) => {
      const det = d.details[key];
      if (!det) return;
      det.fields = [
        ...det.fields,
        {
          index: det.fields.length, name, type, defaultValue: def,
          protection: det.type.protection, effectiveProtection: det.type.protection,
        },
      ];
      det.type = { ...det.type, fieldCount: det.fields.length };
      d.types = d.types.map((t) => (t.key === key ? { ...t, fieldCount: det.fields.length } : t));
    });
    setNewField(null);
  };
  const commitFieldEdit = (key: string, field: string, prop: "name" | "type" | "default", value: string) => {
    const v = value.trim();
    setEditing(null);
    if (prop === "name") {
      if (!v || v === field) return;
      queue({ path: "field/rename", body: { key, name: field, newName: v }, label: `字段改名 ${field} → ${v}` }, (d) => {
        const det = d.details[key];
        if (det) det.fields = det.fields.map((f) => (f.name === field ? { ...f, name: v } : f));
      });
    } else if (prop === "type") {
      if (!v || v === field) return;
      queue({ path: "field/set-type", body: { key, name: field, type: v }, label: `字段改类型 ${field} → ${v}` }, (d) => {
        const det = d.details[key];
        if (det) det.fields = det.fields.map((f) => (f.name === field ? { ...f, type: v } : f));
      });
    } else {
      queue({ path: "field/set-default", body: { key, name: field, default: v }, label: `改默认值 ${field} → ${v || "(空)"}` }, (d) => {
        const det = d.details[key];
        if (det) det.fields = det.fields.map((f) => (f.name === field ? { ...f, defaultValue: v } : f));
      });
    }
  };
  const removeField = (key: string, name: string) => {
    setDialog({
      title: "删除字段",
      message: `确认删除 ${key}.${name}？（field remove --allow-drop，历史数据将被丢弃）`,
      fields: [],
      submitText: "删除",
      danger: true,
      onSubmit: () =>
        queue({ path: "field/remove", body: { key, name }, label: `删除字段 ${key}.${name}` }, (d) => {
          const det = d.details[key];
          if (!det) return;
          const gone = det.fields.find((f) => f.name === name);
          det.fields = det.fields.map((f, i) => ({ ...f, index: i })).filter((f) => f.name !== name);
          if (gone) det.deletedFields = [...det.deletedFields, gone];
          det.type = { ...det.type, fieldCount: det.fields.length };
          d.types = d.types.map((t) => (t.key === key ? { ...t, fieldCount: det.fields.length } : t));
        }),
    });
  };
  const moveField = (key: string, name: string, to: number) => {
    queue({ path: "field/move", body: { key, name, to: String(to) }, label: `移动字段 ${name} → ${to}` }, (d) => {
      const det = d.details[key];
      if (!det) return;
      const from = det.fields.findIndex((f) => f.name === name);
      if (from < 0 || to < 0 || to >= det.fields.length || from === to) return;
      const next = [...det.fields];
      const [item] = next.splice(from, 1);
      next.splice(to, 0, item);
      det.fields = next.map((f, i) => ({ ...f, index: i }));
    });
  };
  const setFieldPolicy = (key: string, field: string, level: string) => {
    queue({ path: "protect/set", body: { key, field, level }, label: `设置策略 ${field} → ${level}` }, (d) => {
      const det = d.details[key];
      if (det) det.fields = det.fields.map((f) => (f.name === field ? { ...f, protection: level, effectiveProtection: level } : f));
    });
  };
  const proposeChange = (key: string, prefill?: { field?: string; op?: string; newValue?: string; reason?: string }) => {
    setDialog({
      title: "发起提案 · 让受保护变更先获批",
      message:
        "提案是一张变更申请单：批准后你会拿到一次性令牌，再执行同一步改动才会真正落盘。「禁止」字段无法提案。",
      fields: [
        { name: "field", label: "字段名", placeholder: "rename-class / delete 留空", defaultValue: prefill?.field ?? "" },
        { name: "op", label: "操作类型（set-type / rename / move / remove / delete / rename-class）", placeholder: "set-type", defaultValue: prefill?.op ?? "set-type" },
        { name: "newValue", label: "新值（set-type / rename / move 需要）", placeholder: "如 sp::string", defaultValue: prefill?.newValue ?? "" },
        { name: "reason", label: "提案理由", placeholder: "为什么要改", defaultValue: prefill?.reason ?? "" },
      ],
      onSubmit: (v) => {
        const body: Record<string, unknown> = { key, op: v.op?.trim() || "set-type" };
        if (v.field?.trim()) body.field = v.field.trim();
        if (v.newValue?.trim()) body.newValue = v.newValue.trim();
        if (v.reason?.trim()) body.reason = v.reason.trim();
        queue({ path: "protect/propose", body, label: `发起提案 ${key}.${v.field || ""} ${v.op}` });
        setGuide(null);
      },
    });
  };
  const approveProposal = (id: string) => {
    queue({ path: "protect/approve", body: { proposalId: id }, label: `批准提案 ${id.slice(0, 8)}` });
  };

  const loadDiff = useCallback(async (key: string, from: string, to: string) => {
    try {
      const d = await getDiff(key, Number(from), to === "current" ? "current" : Number(to));
      setDiff({ added: d.added, removed: d.removed, renamed: d.renamed });
    } catch (e) {
      setDiff(null);
      flash("读取差异失败：" + String(e));
    }
  }, [flash]);

  const filtered = useMemo(() => {
    const q = query.trim().toLowerCase();
    if (!q) return types;
    return types.filter((t) => {
      if ((t.key + t.className + String(t.typeId)).toLowerCase().includes(q)) return true;
      return (details[t.key]?.fields ?? []).some((f) => f.name.toLowerCase().includes(q));
    });
  }, [types, details, query]);

  const pendingByKey = useMemo(() => {
    const m: Record<string, number> = {};
    proposals.filter((p) => p.status === "pending").forEach((p) => { m[p.key] = (m[p.key] ?? 0) + 1; });
    return m;
  }, [proposals]);

  const detail = selected ? details[selected] : null;
  // 字段类型候选：白名单常见写法 + 本方案已登记的类型（自定义类型可直接选）
  const typeOptions = useMemo(
    () => Array.from(new Set([...TYPE_SUGGESTIONS, ...types.map((t) => t.className).filter(Boolean)])),
    [types],
  );

  return (
    <div className="flex h-full flex-col">
      {/* 顶栏：方案选择挪到这里，做成「输入框 + 下拉 + 过滤」+ 选择文件按钮 */}
      <header className="flex h-[52px] shrink-0 items-center gap-3 border-b border-border bg-surface px-4">
        <div className="flex items-center gap-2.5">
          <svg viewBox="0 0 28 28" width="26" height="26"><path d="M14 3L4 15h7l-3 10 13-12h-7l3-10z" fill="#11d080" /></svg>
          <h1 className="text-[15px] font-semibold">StreamPunk · 类型工作台</h1>
        </div>

        <div className="ml-2 flex min-w-0 flex-1 items-center gap-1.5">
          <Combobox
            value={wsQuery || markerPath(currentRoot)}
            onInput={(v) => setWsQuery(v)}
            onCommit={(v) => {
              const dir = rootOfInput(v);
              const hit = workspaces.find((w) => normPath(w.root) === normPath(dir));
              setWsQuery("");
              if (hit) void switchWorkspaceByRoot(hit.root);
            }}
            options={workspaces.map((w) => markerPath(w.root))}
            placeholder="方案文件路径（…/xxx.sptype）…"
            className="min-w-[200px] flex-1"
            inputClassName="text-[11px]"
            onCancel={() => setWsQuery("")}
            renderFooter={() => (
              <button
                onClick={() => {
                  setWsQuery("");
                  void switchWorkspaceByRoot("");
                }}
                className="flex w-full items-center gap-1.5 px-2 py-1 text-left text-[11px] text-muted hover:bg-hover"
              >
                卸载当前方案
              </button>
            )}
          />
          <Tooltip label="选择文件：打开系统对话框选方案文件（*.sptype）">
            <Button className="h-[26px] shrink-0 px-2" onClick={() => void loadByFile()}>
              <Icon name="folder" size={14} />
            </Button>
          </Tooltip>
          <Tooltip label="新建方案：指定 <目录>/<名字>.sptype，自动初始化 registry/">
            <Button className="h-[26px] shrink-0 px-2" onClick={createNewWorkspace}>
              <Icon name="plus" size={14} />
            </Button>
          </Tooltip>
        </div>

        <span className="inline-flex shrink-0 items-center gap-1.5 rounded-full bg-[#1f3a2e] px-2.5 py-1 font-mono text-[12px] text-accent">
          <span className="h-2 w-2 rounded-full bg-accent" />
          {mock ? "预览模式 · 示例数据" : currentRoot ? "已连接 · 127.0.0.1:18081" : "未加载方案"}
        </span>
        <Tooltip label="签署策略：给当前这套字段保护策略（允许/需审批/禁止 组合）盖章，记录签署人与时间">
          <Button onClick={() => queue({ path: "ratify", body: {}, label: "签署策略" })}>签署策略</Button>
        </Tooltip>
      </header>

      <div className="flex min-h-0 flex-1">
        {/* 左：类型目录（上）+ 元数据（下），flex 两端对齐 */}
        <aside className="relative flex shrink-0 flex-col border-r border-border bg-bg" style={{ width: sideW }}>
          <div
            onMouseDown={startSideResize}
            onDoubleClick={() => setSideW(300)}
            title="拖动调整左栏宽度，双击复位"
            className="absolute -right-[3px] top-0 z-20 h-full w-1.5 cursor-col-resize hover:bg-accent/40"
          />
          <div className="flex flex-col gap-2 p-2">
            <div className="flex h-8 items-center gap-2 rounded border border-border bg-surface px-2.5">
              <Icon name="search" size={14} className="text-muted" />
              <input
                value={query}
                onChange={(e) => setQuery(e.target.value)}
                placeholder="搜索类型 / 字段…"
                className="w-full bg-transparent text-[12px] outline-none placeholder:text-muted-2"
              />
              {query && <button onClick={() => setQuery("")} className="text-[12px] text-muted-2 hover:text-text" title="清除">×</button>}
            </div>
            <div className="flex items-center justify-between px-1">
              <span className="text-[11px] font-medium tracking-wide text-muted-2">{filtered.length} / {types.length} 类型</span>
              <button onClick={startCreate} className="flex items-center gap-1 text-[12px] font-medium text-accent hover:brightness-110">
                <Icon name="plus" size={13} /> 新建
              </button>
            </div>
          </div>

          {/* 类型目录：占满剩余空间；过长时用细的半透明浮动滚动条 */}
          <div className="min-h-0 flex-1 overflow-y-auto sp-scroll px-2 pb-1">
            {filtered.length === 0 && !creating ? (
              <div className="px-2 py-4 text-center text-[12px] text-muted-2">
                {query ? `没有匹配「${query}」` : "该方案还没有任何类型"}
                {query && <button onClick={() => setQuery("")} className="mt-1 block w-full text-[12px] text-accent">清除搜索</button>}
              </div>
            ) : (
              filtered.map((t) => (
                <div
                  key={t.key}
                  onClick={() => selectType(t.key)}
                  onDoubleClick={() => setRenaming({ key: t.key, draft: t.className })}
                  className={cn(
                    "group flex h-8 w-full cursor-pointer items-center gap-2 rounded px-2 text-left",
                    selected === t.key ? "bg-hover text-text" : "text-text-2 hover:bg-hover",
                  )}
                >
                  {renaming && renaming.key === t.key ? (
                    <input
                      autoFocus
                      value={renaming.draft}
                      onChange={(e) => setRenaming({ key: t.key, draft: e.target.value })}
                      onClick={(e) => e.stopPropagation()}
                      onBlur={() => commitTypeRename(t.key, t.className, renaming.draft)}
                      onKeyDown={(e) => {
                        if (e.key === "Enter") commitTypeRename(t.key, t.className, renaming.draft);
                        if (e.key === "Escape") setRenaming(null);
                      }}
                      className="w-[110px] rounded border border-accent bg-surface-3 px-1 font-mono text-[12px] text-text outline-none"
                    />
                  ) : (
                    <span className="truncate font-mono text-[13px]" title="双击就地改名">{t.className || t.key}</span>
                  )}
                  <span className="font-mono text-[11px] text-muted-2">{t.typeId}</span>
                  {t.status !== "active" && <span className="font-mono text-[10px] text-warning">{statusText(t.status)}</span>}
                  {!!pendingByKey[t.key] && <span className="rounded-full bg-surface-2 px-1.5 font-mono text-[10px] text-warning">{pendingByKey[t.key]}</span>}
                  <button
                    onClick={(e) => {
                      e.stopPropagation();
                      setRenaming({ key: t.key, draft: t.className });
                    }}
                    className="ml-auto hidden text-muted hover:text-accent group-hover:block"
                    title="类型改名"
                  >
                    <Icon name="edit" size={12} />
                  </button>
                  <span className={cn("font-mono text-[11px] text-muted-2", renaming?.key === t.key ? "hidden" : "group-hover:hidden")}>{t.fieldCount}</span>
                </div>
              ))
            )}

            {/* 行内新建：新增一条可编辑行，直接输名字 */}
            {creating && (
              <div className="mt-1 rounded border border-dashed border-accent/60 bg-surface p-2">
                <div className="flex flex-col gap-1.5">
                  <label className="flex flex-col gap-0.5">
                    <Tooltip label="生成的 C++ 类名，也是列表和详情里显示的名字">
                      <span className="text-[10px] text-muted-2">类型名（className）ⓘ</span>
                    </Tooltip>
                    <input
                      autoFocus
                      value={newName}
                      onChange={(e) => {
                        setNewName(e.target.value);
                        if (!newKey || newKey === keyFromName(newName)) setNewKey(keyFromName(e.target.value));
                      }}
                      onKeyDown={(e) => {
                        if (e.key === "Enter") commitCreate();
                        if (e.key === "Escape") setCreating(false);
                      }}
                      placeholder="如 Hero"
                      className="h-[24px] rounded border border-border bg-surface-3 px-1.5 font-mono text-[12px] text-text outline-none focus:border-accent"
                    />
                  </label>
                  <label className="flex flex-col gap-0.5">
                    <Tooltip label="key 不是 C++ 标识：它只是登记文件名与接口参数，统一小写，重名会自动加 _2/_3">
                      <span className="text-[10px] text-muted-2">key（自动派生，重名自动加序号）ⓘ</span>
                    </Tooltip>
                    <input
                      value={newKey}
                      onChange={(e) => setNewKey(e.target.value)}
                      onKeyDown={(e) => {
                        if (e.key === "Enter") commitCreate();
                        if (e.key === "Escape") setCreating(false);
                      }}
                      placeholder="如 hero"
                      className="h-[24px] rounded border border-border bg-surface-3 px-1.5 font-mono text-[12px] text-text outline-none focus:border-accent"
                    />
                  </label>
                  <span className="text-[10px] leading-relaxed text-muted-2">
                    key 只是登记文件名（registry/types/<span className="text-text-2">{newKey || "hero"}</span>.json）
                    与接口参数，统一转小写；真正区分大小写的是 className（生成的 C++ 类名）。
                  </span>
                  <div className="flex justify-end gap-1.5">
                    <Button className="h-[22px] px-2 text-[11px]" onClick={() => setCreating(false)}>取消</Button>
                    <Button variant="primary" className="h-[22px] px-2 text-[11px]" onClick={commitCreate}>加到待执行</Button>
                  </div>
                  <span className="text-[10px] text-muted-2">提交后在底栏点「保存」才会真正落盘。</span>
                </div>
              </div>
            )}
          </div>

          {/* 元数据（贴底部，与上面的列表两端对齐；过长时独立滚动） */}
          <div className="max-h-[52%] min-h-0 shrink-0 overflow-y-auto sp-scroll border-t border-border">
            {detail ? (
              <MetaPanel
                detail={detail}
                proposals={proposals.filter((p) => p.key === detail.type.key)}
                onRenameType={() => setRenaming({ key: detail.type.key, draft: detail.type.className })}
                onDeleteType={() => deleteType(detail.type.key)}
                onPublishVersion={() => publishVersion(detail.type.key, detail.type.currentVersion)}
                onPropose={() => proposeChange(detail.type.key)}
                onProposeFor={(prefill) => proposeChange(detail.type.key, prefill)}
                onApprove={approveProposal}
                onReject={(id) => flash("已忽略提案 " + id.slice(0, 8))}
                guide={guide && guide.key === detail.type.key ? guide : null}
                diff={diff}
                onLoadDiff={(from) => loadDiff(detail.type.key, from, "current")}
                onConfirmRename={() => {
                  const r = diff?.renamed?.[0];
                  if (r) queue({ path: "field/rename", body: { key: detail.type.key, name: r.from, newName: r.to }, label: `确认改名 ${r.from} → ${r.to}` });
                }}
                onSkipRename={() => flash("已按「删除 + 新增」处理，未建立改名关系")}
                onMigrate={() => queue({ path: "migrate", body: {}, label: "迁移 " + detail.type.key })}
                showJson={showJson}
                toggleJson={() => setShowJson((v) => !v)}
                showVersions={showVersions}
                toggleVersions={() => setShowVersions((v) => !v)}
              />
            ) : (
              <div className="p-4 text-[12px] text-muted-2">选中一个类型后，这里显示它的属性、提案、版本与 JSON。</div>
            )}
          </div>
        </aside>

        {/* 中：类型编辑（主区） */}
        <main className="flex min-w-[420px] flex-1 flex-col overflow-hidden">
          {detail ? (
            <>
              {/* 类型条 */}
              <div className="flex shrink-0 items-center gap-3 border-b border-border bg-surface px-4 py-2.5">
                <span className="shrink-0 text-[16px] font-semibold">{detail.type.className}</span>
                <span className={cn("shrink-0 font-mono text-[11px]", detail.type.status === "active" ? "text-accent" : "text-warning")}>
                  {statusText(detail.type.status)}
                </span>
                <span
                  className="min-w-0 flex-1 truncate font-mono text-[12px] text-muted"
                  title={`key ${detail.type.key} · typeId ${detail.type.typeId} · v${detail.type.currentVersion} · ${detail.fields.length} 字段`}
                >
                  key <span className="text-text-2">{detail.type.key}</span> · typeId{" "}
                  <span className="text-accent">{detail.type.typeId}</span> · v{detail.type.currentVersion} ·{" "}
                  {detail.fields.length} 字段
                </span>
                <div className="flex shrink-0 items-center gap-2">
                  <Button onClick={startAddField}><Icon name="plus" size={13} /> 添加字段</Button>
                  <Button onClick={() => publishVersion(detail.type.key, detail.type.currentVersion)}>发布版本</Button>
                </div>
              </div>

              {/* 跨语言目标（多选，可激活） */}
              <div className="flex shrink-0 flex-wrap items-center gap-2 border-b border-border bg-bg px-4 py-2">
                <span className="text-[12px] text-muted-2">跨语言目标</span>
                {LANGS.map((l) => {
                  const on = langs.includes(l.key);
                  return (
                    <button
                      key={l.key}
                      onClick={() => toggleLang(l.key)}
                      aria-pressed={on}
                      title={`${l.name}${on ? "（已选）" : "（未选）"}`}
                      className={cn(
                        "h-[24px] rounded border px-2 font-mono text-[11px] font-medium transition-colors",
                        on ? "border-accent bg-[#12241c] text-accent" : "border-border bg-surface-2 text-muted-2 hover:border-accent hover:text-text-2",
                      )}
                      style={on ? { color: l.color, borderColor: l.color } : undefined}
                    >
                      {l.key}
                    </button>
                  );
                })}
                <span className="ml-2 text-[12px] text-muted-2">输出到</span>
                <div className="flex items-center gap-1">
                  <Combobox
                    value={outDir}
                    onInput={setOutDir}
                    onCommit={(v) => {
                      const a = absOutDir(v);
                      setOutDir(a);
                      lsSet("sp-outdir", a);
                      rememberOutDir(a);
                    }}
                    onCancel={() => {
                      const a = absOutDir(outDir);
                      setOutDir(a);
                      lsSet("sp-outdir", a);
                      rememberOutDir(a);
                    }}
                    options={recentOutDirs.length ? recentOutDirs : [absOutDir("generated")]}
                    placeholder={absOutDir("generated")}
                    className="w-[300px]"
                    inputClassName="text-[11px]"
                  />
                  <Tooltip label="选择输出文件夹">
                    <Button
                      className="h-[24px] shrink-0 px-1.5"
                      onClick={async () => {
                        try {
                          const r = await browseWorkspace("folder", true);
                          if (!r.cancelled && r.picked) {
                            setOutDir(r.picked);
                            lsSet("sp-outdir", r.picked);
                            rememberOutDir(r.picked);
                          }
                        } catch (e) {
                          flash(String(e));
                        }
                      }}
                    >
                      <Icon name="folder" size={13} />
                    </Button>
                  </Tooltip>
                </div>
                <Button className="h-[24px] px-2.5 text-[12px]" onClick={() => void runGenerate()} disabled={genning || !langs.length}>
                  {genning ? "生成中…" : `生成 (${langs.length})`}
                </Button>
                {!!genResult && (
                  <button onClick={() => setGenResult(null)} className="text-[11px] text-muted-2 hover:text-text">清除结果</button>
                )}
              </div>

              {/* 字段编辑（主区） */}
              <div className="flex min-h-0 flex-1 flex-col overflow-hidden p-4">
                <div className="flex items-center justify-between pb-2">
                  <div className="flex items-baseline gap-2">
                    <h2 className="text-[14px] font-semibold">字段</h2>
                    <span className="font-mono text-[11px] text-muted-2">{detail.fields.length}</span>
                  </div>
                  <div className="flex items-center gap-3">
                    <span
                      className="text-[11px] text-muted-2"
                      title="拖动行可调顺序 · 双击名字/类型/默认值就地改 · 允许=直接改 / 需审批=提案后批准 / 禁止=冻结"
                    >
                      拖动排序 · 双击编辑
                    </span>
                    <Tooltip label="添加字段">
                      <Button className="h-[26px] px-2" onClick={startAddField}>
                        <Icon name="plus" size={13} />
                      </Button>
                    </Tooltip>
                  </div>
                </div>

                {editGuard && (
                  <div className={cn(
                    "mb-2 flex items-center gap-2 rounded border px-3 py-1.5 text-[11px]",
                    editGuard.level === "deny" ? "border-error/50 bg-[#2a1518] text-[#e4a6a8]" : "border-warning/50 bg-[#2a2212] text-warning",
                  )}>
                    <span className="font-mono">{editGuard.field}</span>
                    <span>
                      {editGuard.level === "deny"
                        ? "是「禁止」字段：任何结构变更都会被拒绝，无法提案。"
                        : "是「需审批」字段：这次改动保存时会被拦，需要先在左侧「提案」里发起提案→批准，再保存。"}
                    </span>
                    {editGuard.level === "ask" && (
                      <button
                        className="ml-auto shrink-0 rounded border border-warning/60 px-2 py-0.5 text-warning hover:bg-warning/10"
                        onClick={() => {
                          const op = editing?.prop === "type" ? "set-type" : editing?.prop === "name" ? "rename" : "set-type";
                          proposeChange(detail.type.key, { field: editGuard.field, op, newValue: "", reason: "" });
                        }}
                      >
                        发起提案
                      </button>
                    )}
                  </div>
                )}

                <Card className="flex min-h-0 flex-1 flex-col overflow-hidden">
                  <div className="min-h-0 flex-1 overflow-auto">
                    <div style={{ minWidth: tableMinWidth }}>
                  <div
                    className="sticky top-0 z-10 grid h-9 shrink-0 items-center border-b border-border bg-surface-3 px-3 text-[11px] font-medium tracking-wide text-muted-2"
                    style={{ gridTemplateColumns: colTemplate }}
                  >
                    <span>#</span>
                    {([
                      ["name", "字段名"],
                      ["type", "类型"],
                      ["def", "默认值"],
                      ["policy", "策略"],
                      ["actions", "操作"],
                    ] as [keyof FieldCols, string][]).map(([k, label]) => (
                      <span key={k} className="relative flex h-full min-w-0 items-center">
                        <span className={cn("truncate", k === "actions" && "ml-auto")}>{label}</span>
                        <span
                          onMouseDown={(e) => startColResize(k, e)}
                          onDoubleClick={() => setCols((c) => ({ ...c, [k]: FIELD_COL_DEFAULT[k] }))}
                          title="拖动调整列宽，双击复位"
                          className="absolute -right-2 top-0 z-10 h-full w-2 cursor-col-resize hover:bg-accent/50"
                        />
                      </span>
                    ))}
                  </div>
                    {detail.fields.length === 0 && (
                      <div className="p-6 text-center text-[12px] text-muted-2">
                        还没有字段。
                        <button onClick={startAddField} className="ml-1 text-accent">添加第一个字段</button>
                      </div>
                    )}
                    {detail.fields.map((f) => (
                      <FieldRow
                        key={f.name}
                        index={f.index}
                        total={detail.fields.length}
                        name={f.name}
                        type={f.type}
                        defaultValue={f.defaultValue}
                        policy={f.effectiveProtection || f.protection || "allow"}
                        deny={(f.effectiveProtection || f.protection || "allow") === "deny"}
                        editing={editing && editing.key === detail.type.key && editing.field === f.name ? editing : null}
                        dragging={dragFrom === f.index}
                        dropPos={dragOver && dragOver.index === f.index && dragFrom !== f.index ? (dragOver.before ? "before" : "after") : null}
                        onDragStart={() => setDragFrom(f.index)}
                        onDragEnter={(before) => setDragOver({ index: f.index, before })}
                        onDragEnd={() => {
                          setDragFrom(null);
                          setDragOver(null);
                        }}
                        onDropRow={(before) => {
                          const moved = detail.fields.find((x) => x.index === dragFrom);
                          const n = detail.fields.length;
                          if (moved && dragFrom !== null && dragFrom !== f.index) {
                            const t = f.index;
                            // 拖到「t 前面」→ 最终下标 = t（若拖的是 t 上方的项，移除后 t 会前移 1）
                            // 拖到「t 后面」→ 最终下标 = t 的后一位
                            let to = before ? (dragFrom < t ? t - 1 : t) : (dragFrom < t ? t : t + 1);
                            to = Math.max(0, Math.min(n - 1, to));
                            if (to !== dragFrom) moveField(detail.type.key, moved.name, to);
                          }
                          setDragFrom(null);
                          setDragOver(null);
                        }}
                        onStartEdit={(prop) => {
                          const p = f.effectiveProtection || f.protection || "allow";
                          if (p === "deny") {
                            setEditGuard({ field: f.name, level: "deny" });
                            flash(`「${f.name}」是「禁止」字段，已冻结，无法修改`);
                            return;
                          }
                          setEditGuard(p === "allow" ? null : { field: f.name, level: p });
                          setEditing({ key: detail.type.key, field: f.name, prop });
                        }}
                        onCancelEdit={() => setEditing(null)}
                        onCommitEdit={(prop, v) => commitFieldEdit(detail.type.key, f.name, prop, v)}
                        onMove={(to) => moveField(detail.type.key, f.name, to)}
                        onRemove={() => removeField(detail.type.key, f.name)}
                        onCyclePolicy={() => {
                          const lv = f.effectiveProtection || f.protection || "allow";
                          setFieldPolicy(detail.type.key, f.name, lv === "allow" ? "ask" : lv === "ask" ? "deny" : "allow");
                        }}
                        typeOptions={typeOptions}
                        cols={colTemplate}
                      />
                    ))}

                    {/* 行内新建字段：直接长一行待输入的 */}
                    {newField && (
                      <div
                        className="grid h-10 items-center border-t border-dashed border-accent/60 bg-accent/[0.04] px-3"
                        style={{ gridTemplateColumns: colTemplate }}
                      >
                        <span className="font-mono text-[11px] text-accent">+</span>
                        <input
                          autoFocus
                          value={newField.name}
                          onChange={(e) => setNewField({ ...newField, name: e.target.value })}
                          onKeyDown={(e) => {
                            if (e.key === "Enter") commitNewField(detail.type.key);
                            if (e.key === "Escape") setNewField(null);
                          }}
                          placeholder="字段名，如 hp"
                          className="mr-2 rounded border border-accent bg-surface-3 px-1.5 font-mono text-[12px] text-text outline-none"
                        />
                        <Combobox
                          value={newField.type}
                          onInput={(v) => setNewField({ ...newField, type: v })}
                          onCommit={(v) => setNewField({ ...newField, type: v })}
                          options={typeOptions}
                          placeholder="类型，如 sp::i32"
                          className="mr-2"
                        />
                        <input
                          value={newField.def}
                          onChange={(e) => setNewField({ ...newField, def: e.target.value })}
                          onKeyDown={(e) => {
                            if (e.key === "Enter") commitNewField(detail.type.key);
                            if (e.key === "Escape") setNewField(null);
                          }}
                          placeholder="默认值，可留空"
                          className="mr-2 rounded border border-border bg-surface-3 px-1.5 font-mono text-[12px] text-text outline-none focus:border-accent"
                        />
                        <span className="font-mono text-[11px] text-muted-2">允许</span>
                        <span className="flex justify-end gap-1">
                          <Button className="h-[22px] px-2 text-[11px]" onClick={() => setNewField(null)}>取消</Button>
                          <Button variant="primary" className="h-[22px] px-2 text-[11px]" onClick={() => commitNewField(detail.type.key)}>加入</Button>
                        </span>
                      </div>
                    )}
                    </div>
                  </div>
                </Card>

                {/* 生成结果 */}
                {genResult && (
                  <Card className="mt-3 max-h-[220px] shrink-0 overflow-auto p-3">
                    <div className="mb-2 flex items-center gap-3">
                      <h3 className="text-[13px] font-semibold">生成结果</h3>
                      <span className="font-mono text-[11px] text-muted-2">→ {genResult.outDir}</span>
                      <span className={cn("font-mono text-[11px]", genResult.renderStatus === "ok" ? "text-accent" : "text-error")}>
                        C++ 生成物 {genResult.renderStatus}
                      </span>
                      <span className="ml-auto font-mono text-[10px] text-muted-2">meta: {genResult.meta}</span>
                    </div>
                    {(genResult.results ?? []).map((r) => (
                      <div key={r.lang} className="flex items-start gap-2 border-t border-border py-1.5 font-mono text-[11px]">
                        <span className="w-[46px] shrink-0 font-medium" style={{ color: LANGS.find((l) => l.key === r.lang)?.color }}>{r.lang}</span>
                        <span className={cn("w-[64px] shrink-0", r.status === "ok" ? "text-accent" : r.status === "skipped" ? "text-warning" : "text-error")}>
                          {r.status}
                        </span>
                        <span className="min-w-0 flex-1 break-all text-muted">{r.path || r.log}</span>
                      </div>
                    ))}
                  </Card>
                )}
              </div>
            </>
          ) : (
            <div className="flex flex-1 items-center justify-center text-[13px] text-muted-2">
              {types.length === 0 ? "先新建一个类型，或从左上角加载别的方案" : "在左侧选择一个类型"}
            </div>
          )}
        </main>

      </div>

      {/* 草稿栏：改动即时生效，可撤销/重做，保存时才落盘 */}
      <div className="flex shrink-0 items-center gap-2 border-t border-border bg-surface px-3 py-1.5">
        <Tooltip label="撤销上一步（Ctrl+Z）">
          <Button className="h-[26px] px-2" onClick={undo} disabled={!undoStack.length}>
            <Icon name="chevron-up" size={13} className="-rotate-90" />
          </Button>
        </Tooltip>
        <Tooltip label="重做（Ctrl+Shift+Z / Ctrl+Y）">
          <Button className="h-[26px] px-2" onClick={redo} disabled={!redoStack.length}>
            <Icon name="chevron-down" size={13} className="-rotate-90" />
          </Button>
        </Tooltip>
        <span className="whitespace-nowrap text-[11px] text-muted-2">
          {ops.length ? `${ops.length} 项未保存` : "无改动"}
        </span>
        <span className="max-w-[260px] truncate whitespace-nowrap text-[11px] text-muted-2" title={ops.at(-1)?.label}>
          {ops.length ? `最近：${ops.at(-1)?.label}` : "改动会立刻显示，保存后才写入 registry"}
        </span>
        <Input value={operator} onChange={(e) => setOperator(e.target.value)} onBlur={() => lsSet("sp-operator", operator)} placeholder="operator" className="h-[26px] w-[100px] text-[11px]" />
        <Input value={reason} onChange={(e) => setReason(e.target.value)} placeholder="reason · 留空则用「操作描述」" className="h-[26px] flex-1 text-[11px]" />
        <Button className="h-[26px] px-2.5 text-[12px]" onClick={() => void discard()} disabled={!ops.length}>放弃</Button>
        <Button variant="primary" className="h-[26px] px-2.5 text-[12px]" onClick={() => void save()} disabled={!ops.length || saving}>
          {saving ? "保存中…" : `保存${ops.length ? ` (${ops.length})` : ""}`}
        </Button>
        <span className="ml-2 h-4 w-px bg-border" />
        <span className="flex items-center gap-1.5 text-[11px] text-muted">
          <span className={cn("h-[7px] w-[7px] rounded-full", ops.length ? "bg-warning" : "bg-accent")} />
          {mock ? "预览模式" : ops.length ? "草稿未保存" : "已同步"}
        </span>
        <span className="font-mono text-[11px] text-muted">{types.length} 类型</span>
        <span className="font-mono text-[11px] text-muted">{proposals.filter((p) => p.status === "pending").length} 待审批</span>
      </div>

      {/* 无障磍：操作结果用实时区域播报，读屏用户才知道刚才发生了什么 */}
      {toast && (
        <div
          role="alert"
          aria-live="polite"
          className="fixed bottom-12 right-5 z-50 rounded border border-border-strong bg-surface-2 px-4 py-2.5 text-[13px]"
        >
          {toast}
        </div>
      )}

      <FormDialog dialog={dialog} onClose={() => setDialog(null)} />
    </div>
  );
}

// ---------- 左栏元数据 ----------
function MetaPanel(props: {
  detail: TypeDetail;
  proposals: Proposal[];
  onRenameType: () => void;
  onDeleteType: () => void;
  onPublishVersion: () => void;
  onPropose: () => void;
  onProposeFor: (prefill: { field?: string; op?: string; newValue?: string; reason?: string }) => void;
  onApprove: (id: string) => void;
  onReject: (id: string) => void;
  guide: { key: string; label: string; field?: string; op?: string } | null;
  diff: { added: string[]; removed: string[]; renamed: { from: string; to: string }[] } | null;
  onLoadDiff: (from: string) => void;
  onConfirmRename: () => void;
  onSkipRename: () => void;
  onMigrate: () => void;
  showJson: boolean;
  toggleJson: () => void;
  showVersions: boolean;
  toggleVersions: () => void;
}) {
  const t = props.detail.type;
  const versions = props.detail.versions;
  const [from, setFrom] = useState("");
  const [showDone, setShowDone] = useState(false);
  useEffect(() => {
    setFrom(versions[0]?.toString() ?? "");
  }, [versions]);
  const pend = props.proposals.filter((p) => p.status === "pending");
  const done = props.proposals.filter((p) => p.status !== "pending");
  const renamed = props.diff?.renamed?.[0];
  const hasAsk = props.detail.fields.some((f) => (f.effectiveProtection || f.protection || "allow") === "ask");

  return (
    <div className="min-h-0 flex-1 overflow-y-auto p-2">
      <Card className="mb-2 p-2.5">
        <div className="mb-1.5 flex items-center justify-between">
          <h3 className="text-[12px] font-semibold">类型属性</h3>
          <span className="font-mono text-[10px] text-muted-2">detail</span>
        </div>
        <Kv k="key" v={t.key} />
        <Kv k="typeId" v={String(t.typeId)} accent />
        <Kv k="版本" v={"v" + t.currentVersion} />
        <Kv k="字段数" v={String(props.detail.fields.length)} />
        <Kv k="保护" v={policyText(t.protection)} accent />
        <Kv k="策略指纹" v={props.detail.policy.fingerprint ? props.detail.policy.fingerprint.slice(0, 12) : "—"} />
        <Kv
          k="签署状态"
          v={
            props.detail.policy.signed
              ? props.detail.policy.signedBy
                ? `已签署 · ${props.detail.policy.signedBy}`
                : "已签署"
              : props.detail.policy.default
                ? "未签署（默认策略）"
                : "未签署"
          }
          accent={props.detail.policy.signed}
        />
        <div className="mt-1 rounded bg-surface-3 px-2 py-1 text-[10px] leading-relaxed text-muted-2">
          签署策略 = 给当前这套字段保护策略（允许/需审批/禁止 组合）盖个指纹章，记录签署人与时间；
          之后任何策略改动都会让指纹变化，需要重新签署。
        </div>
        <div className="mt-2 flex gap-1.5">
          <Button className="h-[24px] flex-1 px-2 text-[11px]" onClick={props.onRenameType}>改名</Button>
          <Button className="h-[24px] flex-1 px-2 text-[11px]" onClick={props.onPublishVersion}>发布</Button>
          <Button variant="danger" className="h-[24px] flex-1 px-2 text-[11px]" onClick={props.onDeleteType}>删除</Button>
        </div>
      </Card>

      <Card className="mb-2 p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5">
          <h3 className="text-[12px] font-semibold">提案</h3>
          {pend.length > 0 ? (
            <span className="rounded-full bg-warning/20 px-1.5 py-px font-mono text-[10px] tabular-nums text-warning">{pend.length} 待批</span>
          ) : (
            <span className="text-[11px] text-muted-2">无待审批</span>
          )}
          <div className="ml-auto flex items-center gap-2">
            {pend.length > 1 && (
              <button onClick={() => pend.forEach((p) => props.onApprove(p.id))} className="text-[11px] text-muted transition-colors hover:text-accent">
                全部批准
              </button>
            )}
            <button onClick={props.onPropose} className="flex items-center gap-0.5 text-[11px] text-muted transition-colors hover:text-accent">
              <Icon name="plus" size={11} /> 发起
            </button>
          </div>
        </div>

        {/* 保存被拦时的引导条 */}
        {props.guide && (
          <div className="mb-1.5 flex items-center gap-1.5 rounded border border-warning/50 bg-[#2a2212] px-2 py-1.5">
            <span className="min-w-0 flex-1 truncate text-[11px] text-warning" title={props.guide.label}>
              「需审批」拦下：{props.guide.label}
            </span>
            <Button
              variant="primary"
              className="h-[22px] shrink-0 px-2 text-[10px]"
              onClick={() => props.onProposeFor({ field: props.guide?.field, op: props.guide?.op, newValue: "", reason: "" })}
            >
              发起提案
            </Button>
          </div>
        )}

        {pend.length === 0 ? (
          <p className="text-[10.5px] leading-relaxed text-muted-2" title="受保护变更需要先获批，批准后拿到一次性令牌再执行">
            {hasAsk ? "改动被保存拦下时会出现在这里，批准后再保存即可。" : "所有字段「允许」，改动直接生效，无需提案。"}
          </p>
        ) : (
          <ul className="flex flex-col gap-1">
            {pend.map((p) => (
              <li key={p.id} className="group rounded border border-border bg-surface-3 px-2 py-1.5">
                <div className="flex items-center gap-1.5">
                  <span className="h-1.5 w-1.5 shrink-0 rounded-full bg-warning" />
                  <span className="min-w-0 flex-1 truncate font-mono text-[11px]" title={p.id}>
                    {p.field ? `${p.key}.${p.field}` : p.key}
                    <span className="text-muted-2"> · {opLabel(p.op)}</span>
                  </span>
                  <Button variant="primary" className="h-[20px] shrink-0 px-1.5 text-[10px]" onClick={() => props.onApprove(p.id)}>
                    批准
                  </Button>
                  <button
                    onClick={() => props.onReject(p.id)}
                    className="shrink-0 text-[10px] text-muted-2 opacity-0 transition-opacity hover:text-error group-hover:opacity-100"
                    title="忽略这条提案"
                  >
                    拒绝
                  </button>
                </div>
                <div className="mt-0.5 truncate pl-3 text-[10px] text-muted" title={p.reason || "（无理由）"}>
                  {p.newValue && <span className="font-mono text-muted-2">{p.oldValue || "?"} → {p.newValue}</span>}
                  {p.newValue && p.reason ? " · " : null}
                  {p.reason || (p.newValue ? "" : "（无理由）")}
                </div>
              </li>
            ))}
          </ul>
        )}

        {/* 已办结（approved / consumed） */}
        {done.length > 0 && (
          <div className="mt-1.5 border-t border-border pt-1.5">
            <button onClick={() => setShowDone((v) => !v)} className="flex w-full items-center gap-1 text-[11px] text-muted-2 hover:text-text">
              <Icon name="chevron-down" size={10} className={cn(!showDone && "-rotate-90")} />
              已办结 {done.length}
            </button>
            {showDone &&
              done.map((p) => (
                <div key={p.id} className="mt-1 flex items-center gap-1.5 font-mono text-[10px]">
                  <span className={cn("rounded px-1", p.status === "consumed" ? "bg-surface-3 text-muted" : "text-accent")}>
                    {p.status}
                  </span>
                  <span>{p.field ? `${p.field}` : p.key} {opLabel(p.op)}</span>
                  {p.approvedBy && <span className="ml-auto text-muted-2">{p.approvedBy}</span>}
                </div>
              ))}
          </div>
        )}
      </Card>

      {/* 版本与差异 */}
      <Card className="mb-2">
        <button onClick={props.toggleVersions} className="flex w-full items-center gap-1.5 px-2.5 py-2 text-left">
          <Icon name="chevron-down" size={11} className={cn("text-muted", !props.showVersions && "-rotate-90")} />
          <span className="text-[12px] font-semibold">版本与差异</span>
          <span className="ml-auto font-mono text-[10px] text-muted-2">{versions.length ? `${versions.length} 个` : "无"}</span>
        </button>
        {props.showVersions && (
          <div className="border-t border-border p-2.5">
            {versions.length === 0 ? (
              <div className="text-[11px] text-muted-2">发布一个版本后才能和当前工作副本对比。</div>
            ) : (
              <>
                <div className="flex flex-wrap items-center gap-1.5">
                  <select value={from} onChange={(e) => setFrom(e.target.value)} className="h-[24px] rounded bg-surface-2 px-1 font-mono text-[11px] outline-none">
                    {versions.map((v) => <option key={v} value={v}>v{v}</option>)}
                  </select>
                  <span className="font-mono text-[11px] text-muted-2">→ current</span>
                  <Button className="h-[24px] px-2 text-[11px]" onClick={() => props.onLoadDiff(from || String(versions[0]))}>差异</Button>
                </div>
                {props.diff && (
                  <div className="mt-2 flex flex-col gap-1.5">
                    {props.diff.added.map((n) => <span key={"a" + n} className="font-mono text-[11px] text-accent">+ {n}</span>)}
                    {props.diff.removed.map((n) => <span key={"r" + n} className="font-mono text-[11px] text-error">− {n}</span>)}
                    {props.diff.renamed.map((r) => <span key={"n" + r.from} className="font-mono text-[11px] text-blue">{r.from} → {r.to}</span>)}
                    {props.diff.added.length + props.diff.removed.length + props.diff.renamed.length === 0 && (
                      <span className="text-[11px] text-muted-2">无变化</span>
                    )}
                    {renamed && (
                      <div className="mt-1 rounded border border-error bg-[#2a1518] p-2">
                        <div className="text-[11px] text-error">改名候选 {renamed.from} → {renamed.to}</div>
                        <div className="mt-0.5 text-[10px] text-[#e4a6a8]">不确认就按「删除+新增」处理，历史数据不可恢复</div>
                        <div className="mt-1.5 flex gap-1.5">
                          <Button variant="primary" className="h-[22px] px-2 text-[10px]" onClick={props.onConfirmRename}>确认改名</Button>
                          <Button className="h-[22px] px-2 text-[10px]" onClick={props.onSkipRename}>按删除+新增</Button>
                        </div>
                      </div>
                    )}
                    <Button className="h-[22px] px-2 text-[10px]" onClick={props.onMigrate}>迁移到最新结构</Button>
                  </div>
                )}
              </>
            )}
          </div>
        )}
      </Card>

      {/* JSON */}
      <Card>
        <button onClick={props.toggleJson} className="flex w-full items-center gap-1.5 px-2.5 py-2 text-left">
          <Icon name="chevron-down" size={11} className={cn("text-muted", !props.showJson && "-rotate-90")} />
          <span className="text-[12px] font-semibold">JSON 模型</span>
          <span className="ml-auto font-mono text-[10px] text-muted-2">.schema.json</span>
        </button>
        {props.showJson && (
          <pre className="max-h-[280px] overflow-auto border-t border-border p-2.5 font-mono text-[10px] leading-relaxed text-[#9CDCFE]">
{JSON.stringify(
  {
    typeName: t.className,
    typeID: t.typeId,
    structVer: t.currentVersion,
    fields: props.detail.fields.map((f) => ({ name: f.name, type: f.type, default: f.defaultValue, policy: f.effectiveProtection || f.protection })),
  },
  null,
  2,
)}
          </pre>
        )}
      </Card>
    </div>
  );
}

function Kv({ k, v, accent }: { k: string; v: string; accent?: boolean }) {
  return (
    <div className="flex items-center justify-between py-0.5">
      <span className="text-[11px] text-muted-2">{k}</span>
      <span className={cn("font-mono text-[11px]", accent ? "text-accent" : "text-text-2")}>{v}</span>
    </div>
  );
}

// ---------- 字段行（就地编辑） ----------
function FieldRow(props: {
  index: number;
  total: number;
  name: string;
  type: string;
  defaultValue: string;
  policy: string;
  deny: boolean;
  typeOptions: string[];
  cols: string;
  editing: { key: string; field: string; prop: "name" | "type" | "default" } | null;
  dragging: boolean;
  dropPos: "before" | "after" | null;
  onDragStart: () => void;
  onDragEnter: (before: boolean) => void;
  onDragEnd: () => void;
  onDropRow: (before: boolean) => void;
  onStartEdit: (prop: "name" | "type" | "default") => void;
  onCancelEdit: () => void;
  onCommitEdit: (prop: "name" | "type" | "default", v: string) => void;
  onMove: (to: number) => void;
  onRemove: () => void;
  onCyclePolicy: () => void;
}) {
  const editing = !!props.editing;
  const [draft, setDraft] = useState("");
  const inputRef = useRef<HTMLInputElement>(null);
  useEffect(() => {
    if (editing) {
      const p = props.editing!.prop;
      setDraft(p === "name" ? props.name : p === "type" ? props.type : props.defaultValue);
      setTimeout(() => inputRef.current?.select(), 0);
    }
  }, [editing, props.editing, props.name, props.type, props.defaultValue]);
  const commit = () => {
    if (!props.editing) return;
    props.onCommitEdit(props.editing.prop, draft);
  };
  const inputCls = "w-full rounded border border-accent bg-surface-3 px-1 font-mono text-[12px] text-text outline-none";

  return (
    <div
      draggable={!editing && !props.deny}
      onDragStart={(e) => {
        if (editing || props.deny) {
          e.preventDefault();
          return;
        }
        e.dataTransfer.effectAllowed = "move";
        e.dataTransfer.setData("text/plain", String(props.index));
        props.onDragStart();
      }}
      onDragOver={(e) => {
        e.preventDefault();
        e.dataTransfer.dropEffect = "move";
        const rect = e.currentTarget.getBoundingClientRect();
        props.onDragEnter(e.clientY < rect.top + rect.height / 2);
      }}
      onDrop={(e) => {
        e.preventDefault();
        const rect = e.currentTarget.getBoundingClientRect();
        // 落在行上半区 → 插到这一行前面；下半区 → 插到后面
        const before = e.clientY < rect.top + rect.height / 2;
        props.onDropRow(before);
      }}
      onDragEnd={props.onDragEnd}
      style={{ gridTemplateColumns: props.cols }}
      className={cn(
        "group relative grid h-10 items-center border-t border-border px-3",
        props.dragging ? "opacity-40" : "hover:bg-white/[0.03]",
        props.dropPos && !props.dragging && "bg-accent/[0.04]",
        props.deny && "opacity-60",
      )}
    >
      {/* 插入位置指示线：落在上半区画在行上方，下半区画在行下方 */}
      {props.dropPos && !props.dragging && (
        <span
          className={cn(
            "pointer-events-none absolute inset-x-0 z-10 h-[2px] bg-accent",
            props.dropPos === "before" ? "-top-px" : "-bottom-px",
          )}
        >
          <span className="absolute -left-1 top-1/2 h-2 w-2 -translate-y-1/2 rounded-full bg-accent" />
        </span>
      )}
      {/* 整行可拖（单元格用 span 而不是 button，否则 dragstart 起不来）；⠿ 只是抓手提示 */}
      <span className="flex select-none items-center gap-1 font-mono text-[11px] text-muted-2">
        <span className={cn("cursor-grab text-muted-2 active:cursor-grabbing", props.deny && "cursor-not-allowed text-muted-2/50")} title={props.deny ? "禁止字段不可调整顺序" : "按住任意处拖动调整顺序"}>⠿</span>
        <span>{props.index}</span>
      </span>

      {editing && props.editing?.prop === "name" ? (
        <input
          ref={inputRef}
          value={draft}
          onChange={(e) => setDraft(e.target.value)}
          onBlur={commit}
          onKeyDown={(e) => {
            if (e.key === "Enter") commit();
            if (e.key === "Escape") props.onCancelEdit();
          }}
          className={inputCls}
        />
      ) : (
        <span
          onDoubleClick={() => props.onStartEdit("name")}
          className={cn(
            "select-none truncate text-left font-mono text-[13px] font-medium text-text-2",
            props.deny ? "cursor-not-allowed text-muted-2" : "cursor-text hover:text-text",
          )}
          title={props.deny ? "禁止字段：已冻结，无法修改" : "双击改名 · 拖动可调顺序"}
        >
          {props.name}
        </span>
      )}

      {editing && props.editing?.prop === "type" ? (
        <Combobox
          value={draft}
          onInput={setDraft}
          onCommit={(v) => props.onCommitEdit("type", v)}
          onCancel={props.onCancelEdit}
          options={props.typeOptions}
          placeholder="如 sp::i32 / std::vector<sp::string>"
          autoFocus
        />
      ) : (
        <span
          onDoubleClick={() => props.onStartEdit("type")}
          className={cn("select-none truncate text-left font-mono text-[12px]", props.deny ? "cursor-not-allowed opacity-70" : "cursor-text")}
          style={{ color: typeColor(props.type) }}
          title={props.deny ? "禁止字段：已冻结" : "双击改类型（带候选下拉）"}
        >
          {props.type}
        </span>
      )}

      {editing && props.editing?.prop === "default" ? (
        <input
          ref={inputRef}
          value={draft}
          onChange={(e) => setDraft(e.target.value)}
          placeholder="C++ 表达式，如 0 / 1.5f / {}"
          onBlur={commit}
          onKeyDown={(e) => {
            if (e.key === "Enter") commit();
            if (e.key === "Escape") props.onCancelEdit();
          }}
          className="mr-2 rounded border border-accent bg-surface-3 px-1 font-mono text-[12px] text-text outline-none"
        />
      ) : (
        <span
          onDoubleClick={() => props.onStartEdit("default")}
          className={cn(
            "select-none truncate text-left font-mono text-[12px]",
            props.deny ? "cursor-not-allowed opacity-70" : "cursor-text",
            !props.deny && (props.defaultValue ? "text-muted" : "text-muted-2"),
          )}
          title={props.deny ? "禁止字段：已冻结" : "双击改默认值"}
        >
          {props.defaultValue || "—"}
        </span>
      )}

      <span onClick={props.onCyclePolicy} className="cursor-pointer select-none" title="点击切换 允许 → 需审批 → 禁止">
        <PolicyPill level={props.policy} />
      </span>

      <span className="flex justify-end gap-1 opacity-0 group-hover:opacity-100">
        <button disabled={props.index === 0 || props.deny} onClick={() => props.onMove(props.index - 1)} className="p-0.5 text-muted hover:text-text disabled:opacity-30" title={props.deny ? "禁止字段不可调序" : "上移"}>
          <Icon name="chevron-up" size={13} />
        </button>
        <button disabled={props.index >= props.total - 1 || props.deny} onClick={() => props.onMove(props.index + 1)} className="p-0.5 text-muted hover:text-text disabled:opacity-30" title={props.deny ? "禁止字段不可调序" : "下移"}>
          <Icon name="chevron-down" size={13} />
        </button>
        <button disabled={props.deny} onClick={props.onRemove} className="p-0.5 text-muted hover:text-error disabled:opacity-30" title={props.deny ? "禁止字段不可删除" : "删除字段"}>
          <Icon name="trash" size={13} />
        </button>
      </span>
    </div>
  );
}

// ---------- 通用表单对话框 ----------
function FormDialog({ dialog, onClose }: { dialog: DialogState | null; onClose: () => void }) {
  const [values, setValues] = useState<Record<string, string>>({});
  const [browseErr, setBrowseErr] = useState("");
  useEffect(() => {
    if (dialog) {
      const init: Record<string, string> = {};
      dialog.fields.forEach((f) => {
        init[f.name] = f.defaultValue ?? "";
      });
      setValues(init);
      setBrowseErr("");
    }
  }, [dialog]);
  if (!dialog) return null;
  const pickFor = async (f: DialogField) => {
    setBrowseErr("");
    try {
      const r = await browseWorkspace(f.browse === "file" ? "file" : "folder", true);
      if (r.cancelled) return;
      const picked = r.picked || r.current || "";
      if (picked) setValues((v) => ({ ...v, [f.name]: picked.replace(/\\/g, "/") }));
    } catch (e) {
      setBrowseErr(String(e));
    }
  };
  return (
    <Modal open={!!dialog} onClose={onClose} title={dialog.title}>
      <div className="flex flex-col gap-3">
        {(dialog.message || dialog.fields.length === 0) && (
          <p className="text-[12px] leading-relaxed text-text-2">{dialog.message ?? "确认执行该操作？"}</p>
        )}
        {dialog.fields.map((f, i) => (
          <div key={f.name} className="flex flex-col gap-1">
            <span className="text-[12px] text-muted-2">{f.label}</span>
            <div className="flex items-center gap-2">
              <Input
                className="flex-1"
                value={values[f.name] ?? ""}
                placeholder={f.placeholder}
                autoFocus={i === 0}
                onChange={(e) => setValues((v) => ({ ...v, [f.name]: e.target.value }))}
                onKeyDown={(e) => {
                  if (e.key === "Enter") {
                    dialog.onSubmit({ ...values, [f.name]: (e.target as HTMLInputElement).value });
                    onClose();
                  }
                }}
              />
              {f.browse && (
                <Button type="button" className="shrink-0" onClick={() => void pickFor(f)}>
                  <Icon name="folder" size={13} />
                  选择…
                </Button>
              )}
            </div>
          </div>
        ))}
        {browseErr && <p className="text-[11px] text-error">{browseErr}</p>}
        <div className="mt-1 flex justify-end gap-2">
          <Button onClick={onClose}>取消</Button>
          <Button
            variant={dialog.danger ? "danger" : "primary"}
            onClick={() => {
              dialog.onSubmit(values);
              onClose();
            }}
          >
            {dialog.submitText ?? "确定"}
          </Button>
        </div>
      </div>
    </Modal>
  );
}
