export function cn(...parts: Array<string | false | null | undefined>): string {
  return parts.filter(Boolean).join(" ");
}

export function typeColor(t: string): string {
  if (!t) return "#B5CEA8";
  if (t.includes("string") || t.includes("char")) return "#CE9178";
  if (t.includes("vector") || t.includes("map") || t.includes("array")) return "#4EC9B0";
  if (t.includes("optional")) return "#C586C0";
  return "#B5CEA8";
}

export function statusText(s: string): string {
  return s === "active" ? "已发布" : s === "deleted" ? "已删除" : "草稿";
}
