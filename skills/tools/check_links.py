#!/usr/bin/env python3
"""Markdown 内链校验器。

校验 Skill 包内所有内部链接与页内锚点：
  1. 文件链接目标存在
  2. 页内锚点（#heading）在目标文件的标题中存在
  3. 行内 code 形式的 references 引用存在

输出格式：每条问题都带「文件:行号」，可直接定位。

退出码：
  0 = 全部有效，且确实检查了 >0 个链接
  1 = 存在失效链接或无效锚点
  2 = 检查到的链接数为 0（结构性错误：说明路径错了）

设计说明（来自 SPK-047 / SPK-048 的实证）：
  - **必须排除代码块内的文本**。否则 C++ lambda `[](auto& p)` 会被
    正则误认为 markdown 链接 `[文本](目标)`。
    SPK-047 初次扫描因此报了 9 处假失效。
  - 只接受目标含 `/` 或以 .md/.json/.py/.ps1 结尾的链接，
    避免把说明性括号当路径。

用法：
  python check_links.py --skill <skill_dir>
  python check_links.py --skill <skill_dir> --json
"""

import argparse
import json
import re
import sys
from pathlib import Path

EXIT_OK = 0
EXIT_FAIL = 1
EXIT_EMPTY = 2
EXIT_USAGE = 3

# markdown 链接 [text](target)
LINK_RE = re.compile(r"\[([^\]]*)\]\(([^)\s]+)\)")
# 行内 code 形式的 references 引用
REF_CODE_RE = re.compile(r"`([A-Za-z0-9_\-/]+\.(?:md|json))`")
# 标题
HEADING_RE = re.compile(r"^(#{1,6})\s+(.*)$")

# 跨包引用的前缀：这些路径指向计划工作区（ARTIFACT_ROOT / REPO_ROOT），
# 不属于 Skill 包内容，存在性由各自的产出任务保证。
# 出现了不校验存在性，但会计入 external_refs 统计，避免被当成"已检查且有效"。
EXTERNAL_PREFIXES = (
    "artifacts/",
    "residual-risks.json",   # ARTIFACT_ROOT 下的风险登记
    "design/",
    "tests/",
)


def slugify(text: str) -> str:
    """GitHub 风格的标题 slug（简化版）：小写、去标点、空格转 -。"""
    s = text.strip().lower()
    # 去掉 markdown 行内标记
    s = re.sub(r"[`*_\[\]()#]", "", s)
    # 保留字母、数字、下划线、中文、连字符、空格
    s = re.sub(r"[^\w\u4e00-\u9fff\s\-]", "", s)
    s = s.replace(" ", "-")
    s = re.sub(r"-{2,}", "-", s).strip("-")
    return s


def collect_headings(text: str):
    """返回该文件的全部标题 slug 集合，以及一个「是否在代码块内」辅助。"""
    slugs = set()
    inside = False
    for ln in text.splitlines():
        if ln.strip().startswith("```"):
            inside = not inside
            continue
        if inside:
            continue
        m = HEADING_RE.match(ln)
        if m:
            slugs.add(slugify(m.group(2)))
    return slugs


def iter_outside_code(text: str):
    """逐行产出 (行号, 行文本)，跳过 ``` 代码块。"""
    inside = False
    for i, ln in enumerate(text.splitlines(), 1):
        if ln.strip().startswith("```"):
            inside = not inside
            continue
        if inside:
            continue
        yield i, ln


def looks_like_path(target: str) -> bool:
    """判断链接目标是否像文件路径（而不是说明性括号内容）。"""
    if target.startswith(("http://", "https://", "mailto:", "ftp://")):
        return False
    path = target.split("#")[0]
    if not path:
        return False
    if path.endswith((".md", ".json", ".py", ".ps1", ".txt", ".hpp", ".cpp")):
        return True
    if "/" in path:
        return True
    return False


def check(skill_dir: Path, verbose=False):
    md_files = sorted(skill_dir.rglob("*.md"))
    existing = {p.relative_to(skill_dir).as_posix()
                for p in skill_dir.rglob("*") if p.is_file()}

    # 预收集所有 md 的标题，供锚点校验
    headings_cache = {}
    for f in md_files:
        headings_cache[f.relative_to(skill_dir).as_posix()] = collect_headings(
            f.read_text(encoding="utf-8", errors="replace"))

    problems = []   # (file, line, kind, detail)
    stats = {"file_links": 0, "anchors": 0, "ref_code": 0,
             "external_refs": 0, "files": len(md_files)}

    for f in md_files:
        text = f.read_text(encoding="utf-8", errors="replace")
        frel = f.relative_to(skill_dir).as_posix()

        for lineno, ln in iter_outside_code(text):
            # ---- markdown 链接 ----
            for m in LINK_RE.finditer(ln):
                target = m.group(2).strip()

                # 纯页内锚点
                if target.startswith("#") and len(target) > 1:
                    stats["anchors"] += 1
                    anchor = target[1:].lower()
                    if anchor not in headings_cache[frel]:
                        problems.append((frel, lineno, "无效锚点",
                                         "{} 在本文件中不存在".format(target)))
                    continue

                if not looks_like_path(target):
                    continue

                path_part, _, frag = target.partition("#")
                stats["file_links"] += 1

                try:
                    tgt_rel = (f.parent / path_part).resolve().relative_to(
                        skill_dir).as_posix()
                except ValueError:
                    problems.append((frel, lineno, "链接越界",
                                     "{} 指向包外".format(target)))
                    continue

                if tgt_rel not in existing:
                    problems.append((frel, lineno, "目标缺失",
                                     "{} → {}".format(target, tgt_rel)))
                    continue

                # 跨文件锚点
                if frag:
                    stats["anchors"] += 1
                    if tgt_rel.endswith(".md"):
                        if frag.lower() not in headings_cache.get(tgt_rel, set()):
                            problems.append((frel, lineno, "无效锚点",
                                             "{} 的 #{} 不存在".format(tgt_rel, frag)))

            # ---- 行内 code 形式的文件引用 ----
            # 裸文件名（如 `spoi.md`）在文档里是「同目录或 references/ 下的文件」，
            # 需要按上下文解析，不能只匹配带路径的形式。
            for m in REF_CODE_RE.finditer(ln):
                rel = m.group(1)
                stats["ref_code"] += 1

                # 跨包引用：以 artifacts/ 或其它已知外部根开头的，属于 ARTIFACT_ROOT
                # 这类引用不在 Skill 包内，不校验存在性（它们由计划工作区提供）。
                if rel.startswith(EXTERNAL_PREFIXES):
                    stats["external_refs"] += 1
                    continue

                if rel in existing:
                    continue
                # 尝试若干合理位置
                candidates = [
                    (f.parent / rel).resolve(),                    # 同目录
                    (skill_dir / rel).resolve(),                   # 包根
                    (skill_dir / "references" / rel).resolve(),    # references 下
                ]
                resolved = False
                for c in candidates:
                    try:
                        crel = c.relative_to(skill_dir).as_posix()
                    except ValueError:
                        continue
                    if crel in existing:
                        resolved = True
                        break
                if not resolved:
                    problems.append((frel, lineno, "引用缺失",
                                     "`{}` 在同目录/包根/references 下均不存在".format(rel)))

    return problems, stats


def main():
    ap = argparse.ArgumentParser(description="Markdown 内链校验器")
    ap.add_argument("--skill", required=True, help="Skill 目录")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    skill_dir = Path(args.skill).resolve()
    if not skill_dir.is_dir():
        print("ERROR: 目录不存在: {}".format(skill_dir), file=sys.stderr)
        return EXIT_USAGE

    problems, stats = check(skill_dir, args.verbose)
    total_checked = stats["file_links"] + stats["anchors"] + stats["ref_code"]

    if args.json:
        print(json.dumps({
            "skill": str(skill_dir),
            "stats": stats,
            "total_checked": total_checked,
            "problems": [{"file": f, "line": l, "kind": k, "detail": d}
                         for f, l, k, d in problems],
            "exit_code": (EXIT_EMPTY if total_checked == 0
                          else EXIT_FAIL if problems else EXIT_OK),
        }, ensure_ascii=False, indent=2))
    else:
        print("=== 内链检查 ===")
        print("  扫描 markdown 文件: {}".format(stats["files"]))
        print("  文件链接:           {}".format(stats["file_links"]))
        print("  页内/跨文件锚点:     {}".format(stats["anchors"]))
        print("  references 引用:     {}".format(stats["ref_code"]))
        print("  其中跨包引用:        {}（不计入存在性校验）".format(stats["external_refs"]))
        print("  合计检查:            {}".format(total_checked))
        print()
        if problems:
            print("=== 问题（{} 处）===".format(len(problems)))
            for f, l, k, d in problems:
                print("  {}:{}  [{}] {}".format(f, l, k, d))
        else:
            print("=== 未发现问题 ===")

    # ---- 零检查绝不返回 0 ----
    if total_checked == 0:
        print()
        print("=" * 60)
        print("ERROR: 检查到的链接数为 0。")
        print("       这不代表通过——说明路径错误或包为空。")
        print("       退出码 2（结构性错误）。")
        print("=" * 60)
        return EXIT_EMPTY

    if problems:
        print()
        print("FAILED: {} 处问题。退出码 1。".format(len(problems)))
        return EXIT_FAIL

    print()
    print("OK: {} 个文件的 {} 处链接/锚点全部有效。".format(
        stats["files"], total_checked))
    return EXIT_OK


if __name__ == "__main__":
    sys.exit(main())
