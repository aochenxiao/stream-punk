import type { ButtonHTMLAttributes, InputHTMLAttributes, ReactNode } from "react";
import { useEffect, useMemo, useRef, useState } from "react";
import { cn } from "../lib/utils";

// 基础 UI 组件（shadcn 风格，配色对齐设计稿 token）

export function Button({
  variant = "ghost",
  className,
  ...props
}: ButtonHTMLAttributes<HTMLButtonElement> & { variant?: "ghost" | "primary" | "danger" }) {
  return (
    <button
      className={cn(
        "inline-flex items-center justify-center gap-1.5 h-[30px] px-3 rounded text-[13px] font-medium transition-colors disabled:opacity-50 disabled:cursor-not-allowed",
        variant === "primary" && "bg-accent text-accent-deep hover:brightness-105",
        variant === "ghost" && "bg-surface-2 text-text-2 hover:bg-surface",
        variant === "danger" && "bg-error text-white hover:brightness-105",
        className,
      )}
      {...props}
    />
  );
}

export function Card({ className, children }: { className?: string; children: ReactNode }) {
  return <div className={cn("bg-surface rounded-md", className)}>{children}</div>;
}

export function Input({ className, ...props }: InputHTMLAttributes<HTMLInputElement>) {
  return (
    <input
      className={cn(
        "h-[30px] px-2.5 bg-surface-3 border border-border rounded text-[12px] text-text outline-none focus:border-accent placeholder:text-muted-2",
        className,
      )}
      {...props}
    />
  );
}

export function Badge({ tone = "muted", children }: { tone?: "muted" | "green" | "yellow" | "red" | "blue" | "purple"; children: ReactNode }) {
  const tones: Record<string, string> = {
    muted: "text-muted-2",
    green: "text-accent",
    yellow: "text-warning",
    red: "text-error",
    blue: "text-blue",
    purple: "text-purple",
  };
  return <span className={cn("font-mono text-[12px] font-medium", tones[tone])}>{children}</span>;
}

// ---------- 工具提示：悬停/聚焦时显示，纯 CSS 定位，不抢鼠标事件 ----------
export function Tooltip({
  label,
  children,
  side = "bottom",
  className,
}: {
  label: string;
  children: ReactNode;
  side?: "top" | "bottom";
  className?: string;
}) {
  return (
    <span className={cn("group/tt relative inline-flex", className)}>
      {children}
      <span
        role="tooltip"
        className={cn(
          "pointer-events-none absolute left-1/2 z-50 -translate-x-1/2 whitespace-nowrap rounded border border-border-strong bg-surface-2 px-2 py-1 text-[11px] text-text-2 opacity-0 shadow-lg transition-opacity delay-150 group-hover/tt:opacity-100 group-focus-within/tt:opacity-100",
          side === "bottom" ? "top-[calc(100%+6px)]" : "bottom-[calc(100%+6px)]",
        )}
      >
        {label}
      </span>
    </span>
  );
}

export function Modal({
  open,
  onClose,
  title,
  children,
}: {
  open: boolean;
  onClose: () => void;
  title: string;
  children: ReactNode;
}) {
  if (!open) return null;
  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/60 p-4" onClick={onClose}>
      <div
        className="w-[420px] max-w-full rounded-md border border-border-strong bg-surface shadow-lg"
        onClick={(e) => e.stopPropagation()}
      >
        <div className="flex items-center justify-between border-b border-border px-4 py-3">
          <span className="text-[13px] font-semibold">{title}</span>
          <button
            onClick={onClose}
            className="text-[16px] leading-none text-muted transition-colors hover:text-text"
            aria-label="关闭"
          >
            ×
          </button>
        </div>
        <div className="p-4">{children}</div>
      </div>
    </div>
  );
}

export function PolicyPill({ level }: { level: string }) {
  const tones: Record<string, string> = {
    allow: "text-accent",
    ask: "text-warning",
    deny: "text-error",
  };
  const label: Record<string, string> = { allow: "允许", ask: "需审批", deny: "禁止" };
  return <span className={cn("font-mono text-[12px] font-medium", tones[level] || "text-muted")}>{label[level] || level}</span>;
}

// ---------- 组合框：输入框 + 下拉 + 搜索过滤 ----------
// 用于「方案切换」与「字段类型」：允许自由输入（类型的表达式本来就可能是自定义的），
// 同时把已知候选摆出来，省得靠记忆拼写。
export function Combobox({
  value,
  onInput,
  onCommit,
  onCancel,
  options,
  placeholder,
  className,
  inputClassName,
  autoFocus = false,
  alwaysOpen = false,
  openOnFocus = true,
  renderFooter,
}: {
  value: string;
  onInput: (v: string) => void;
  onCommit?: (v: string) => void;
  onCancel?: () => void;
  options: string[];
  placeholder?: string;
  className?: string;
  inputClassName?: string;
  autoFocus?: boolean;
  alwaysOpen?: boolean;
  openOnFocus?: boolean;
  renderFooter?: () => ReactNode;
}) {
  const [open, setOpen] = useState(alwaysOpen);
  const boxRef = useRef<HTMLDivElement>(null);
  const inputRef = useRef<HTMLInputElement>(null);

  useEffect(() => {
    if (!open) return;
    const onDoc = (e: MouseEvent) => {
      if (boxRef.current && !boxRef.current.contains(e.target as Node)) setOpen(false);
    };
    document.addEventListener("mousedown", onDoc);
    return () => document.removeEventListener("mousedown", onDoc);
  }, [open]);

  const q = value.trim().toLowerCase();
  const filtered = useMemo(
    () => (q ? options.filter((o) => o.toLowerCase().includes(q)) : options),
    [options, q],
  );

  return (
    <div ref={boxRef} className={cn("relative", className)}>
      {/* 触发区：整块可点（点任意位置都会聚焦并展开），右侧 chevron 是独立加大的按钮 */}
      <div
        onClick={() => {
          setOpen(true);
          inputRef.current?.focus();
        }}
        className="flex h-[28px] cursor-text items-center gap-1 rounded border border-border bg-surface pl-1.5 pr-0.5 transition-colors focus-within:border-accent hover:border-border-strong"
      >
        <input
          ref={inputRef}
          value={value}
          autoFocus={autoFocus}
          onChange={(e) => {
            onInput(e.target.value);
            setOpen(true);
          }}
          onFocus={(e) => {
            if (!openOnFocus) return;
            setOpen(true);
            // 全选：直接打字就是「重新搜索」，不会把当前值追加成 "stream-punkstream"
            e.currentTarget.select();
          }}
          onBlur={() => onCancel?.()}
          onKeyDown={(e) => {
            if (e.key === "Enter") {
              setOpen(false);
              onCommit?.(value);
            } else if (e.key === "Escape") {
              setOpen(false);
              (e.target as HTMLInputElement).blur();
            } else if (e.key === "ArrowDown") {
              setOpen(true);
            }
          }}
          placeholder={placeholder}
          className={cn("min-w-0 flex-1 bg-transparent font-mono text-[11px] text-text outline-none placeholder:text-muted-2", inputClassName)}
        />
        <button
          onClick={(e) => {
            e.stopPropagation();
            setOpen((o) => !o);
            inputRef.current?.focus();
          }}
          className="flex h-[24px] w-[20px] shrink-0 items-center justify-center rounded text-muted-2 hover:bg-hover hover:text-text"
          tabIndex={-1}
          aria-label="展开候选"
        >
          <Icon name="chevron-down" size={12} />
        </button>
      </div>

      {open && (
        <div className="absolute left-0 z-50 mt-1 max-h-[240px] min-w-full w-max max-w-[340px] overflow-y-auto sp-scroll rounded-md border border-border-strong bg-surface-2 py-1 shadow-xl ring-1 ring-black/40">
          {/* 自由输入时给一条「使用自定义值」，避免以为只能从候选里选 */}
          {q !== "" && !options.some((o) => o.toLowerCase() === q) && (
            <button
              onMouseDown={(e) => e.preventDefault()}
              onClick={() => {
                onCommit?.(value);
                setOpen(false);
                inputRef.current?.blur();
              }}
              className="mb-1 flex w-full items-center gap-1.5 border-b border-border px-2.5 py-1.5 text-left text-[11px] text-accent hover:bg-hover"
            >
              <Icon name="plus" size={10} /> 使用「{value.trim()}」
            </button>
          )}
          {filtered.length === 0 && q === "" && <div className="px-2.5 py-1.5 text-[11px] text-muted-2">无候选</div>}
          {filtered.map((o) => {
            const active = o.toLowerCase() === q;
            return (
              <button
                key={o}
                onMouseDown={(e) => e.preventDefault()}
                onClick={() => {
                  onInput(o);
                  onCommit?.(o);
                  setOpen(false);
                  inputRef.current?.blur();
                }}
                className={cn(
                  "flex h-[26px] w-full items-center gap-1.5 px-2.5 text-left font-mono text-[11px] hover:bg-hover",
                  active ? "text-accent" : "text-text-2",
                )}
                title={o}
              >
                {active ? <span className="text-accent">✓</span> : <span className="w-[10px]" />}
                <span className="truncate">{o}</span>
              </button>
            );
          })}
          {renderFooter && <div className="mt-1 border-t border-border pt-1">{renderFooter()}</div>}
        </div>
      )}
    </div>
  );
}

// 图标（内联 SVG，避免额外依赖）
export function Icon({ name, size = 16, className }: { name: "edit" | "trash" | "plus" | "chevron-down" | "chevron-up" | "search" | "grid" | "list" | "diff" | "folder"; size?: number; className?: string }) {
  const paths: Record<string, ReactNode> = {
    edit: <path d="M11.3 2.7a1 1 0 0 1 1.4 0l.6.6a1 1 0 0 1 0 1.4L6 12l-2.4.6L4.2 10l7.1-7.3z" stroke="currentColor" strokeWidth="1.2" strokeLinejoin="round" fill="none" />,
    trash: <path d="M3.5 4.5h9M6 4.5V3h4v1.5M5 4.5l.6 8h4.8l.6-8" stroke="currentColor" strokeWidth="1.2" strokeLinecap="round" strokeLinejoin="round" fill="none" />,
    plus: <path d="M8 3v10M3 8h10" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round" fill="none" />,
    "chevron-down": <path d="M3 4.5L6 7.5L9 4.5" stroke="currentColor" strokeWidth="1.2" strokeLinecap="round" strokeLinejoin="round" fill="none" />,
    "chevron-up": <path d="M3 7.5L6 4.5L9 7.5" stroke="currentColor" strokeWidth="1.2" strokeLinecap="round" strokeLinejoin="round" fill="none" />,
    search: <><circle cx="7" cy="7" r="4.5" stroke="currentColor" strokeWidth="1.5" fill="none" /><path d="M10.5 10.5L14 14" stroke="currentColor" strokeWidth="1.5" strokeLinecap="round" fill="none" /></>,
    grid: <><rect x="2" y="2" width="5" height="5" rx="1" stroke="currentColor" strokeWidth="1.4" fill="none" /><rect x="9" y="2" width="5" height="5" rx="1" stroke="currentColor" strokeWidth="1.4" fill="none" /><rect x="2" y="9" width="5" height="5" rx="1" stroke="currentColor" strokeWidth="1.4" fill="none" /><rect x="9" y="9" width="5" height="5" rx="1" stroke="currentColor" strokeWidth="1.4" fill="none" /></>,
    list: <path d="M2 4h12M2 8h12M2 12h8" stroke="currentColor" strokeWidth="1.4" fill="none" strokeLinecap="round" />,
    diff: <path d="M8 3v10M4 11l4 2 4-2" stroke="currentColor" strokeWidth="1.4" fill="none" strokeLinecap="round" strokeLinejoin="round" />,
    folder: <path d="M2 4.5A1 1 0 013 3.5h3l1.2 1.4H13a1 1 0 011 1v6a1 1 0 01-1 1H3a1 1 0 01-1-1v-7z" stroke="currentColor" strokeWidth="1.3" fill="none" strokeLinejoin="round" />,
  };
  return (
    <svg viewBox="0 0 16 16" width={size} height={size} className={className} aria-hidden>
      {paths[name]}
    </svg>
  );
}
