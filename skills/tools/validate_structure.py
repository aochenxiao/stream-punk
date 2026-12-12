#!/usr/bin/env python3
"""StreamPunk Skill 结构与元数据校验器。

校验内容：
  1. SKILL.md 存在且 front matter 合法（name / description 齐全且非空）
  2. references/ 存在且非空
  3. 全部内部链接目标存在（排除代码块）
  4. MANIFEST.json 每个条目的 size_bytes 与 SHA-256 正确
  5. MANIFEST 覆盖全部应纳入的文件，不许漏
  6. MANIFEST 自身不自哈希（显式声明）

退出码：
  0  = 全部通过，且**确实扫描到了文件**
  1  = 存在校验失败
  2  = 扫描文件数为 0（结构性错误：说明路径错了或包空了）
  3  = 用法错误 / 目标目录不存在

核心设计原则（针对旧校验器的假绿问题）：
  **扫描文件数为 0 时绝不返回 0。** 返回 2 并明确说明。
  旧 .test/verify_skill_api.ps1 在 7 个语言全部跳过的情况下输出
  「全部通过：共校验 0 个」并 exit 0，这是必须消除的失败模式。

用法：
  python validate_structure.py --skill <skill_dir> [--manifest <MANIFEST.json>] [--json]
"""

import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

EXIT_OK = 0
EXIT_FAIL = 1
EXIT_EMPTY = 2
EXIT_USAGE = 3

# 纳入校验的文件扩展名（references 下应只有这些）
ALLOWED_EXT = {".md", ".json"}

# MANIFEST 自身文件名（不自哈希）
MANIFEST_NAME = "MANIFEST.json"


def sha256_of(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def parse_front_matter(text: str):
    """返回 (dict, error)。要求文件以 --- 开头，第二段 --- 结束。"""
    lines = text.splitlines()
    if not lines or lines[0].strip() != "---":
        return None, "文件未以 --- 开头（缺少 front matter）"
    end = None
    for i in range(1, len(lines)):
        if lines[i].strip() == "---":
            end = i
            break
    if end is None:
        return None, "front matter 未闭合（缺少结束的 ---）"
    fm = {}
    for ln in lines[1:end]:
        if not ln.strip() or ln.strip().startswith("#"):
            continue
        if ":" not in ln:
            return None, "front matter 行缺少冒号：{!r}".format(ln[:60])
        k, v = ln.split(":", 1)
        fm[k.strip()] = v.strip()
    return fm, None


def check_front_matter(skill_dir: Path, results):
    """检查 SKILL.md 的 front matter。"""
    skill_md = skill_dir / "SKILL.md"
    if not skill_md.is_file():
        results.append(("FAIL", "SKILL.md", "文件不存在"))
        return False
    text = skill_md.read_text(encoding="utf-8", errors="replace")
    fm, err = parse_front_matter(text)
    if err:
        results.append(("FAIL", "SKILL.md", err))
        return False
    ok = True
    for key in ("name", "description"):
        if key not in fm:
            results.append(("FAIL", "SKILL.md", "front matter 缺少 {}".format(key)))
            ok = False
        elif not fm[key]:
            results.append(("FAIL", "SKILL.md", "front matter 的 {} 为空".format(key)))
            ok = False
    if ok:
        results.append(("PASS", "SKILL.md",
                        "front matter 合法（name={}, description {} 字符）".format(
                            fm.get("name"), len(fm.get("description", "")))))
    return ok


def check_references_exist(skill_dir: Path, results):
    refs = skill_dir / "references"
    if not refs.is_dir():
        results.append(("FAIL", "references/", "目录不存在"))
        return 0
    files = sorted(p for p in refs.iterdir() if p.is_file())
    if not files:
        results.append(("FAIL", "references/", "目录为空"))
        return 0
    results.append(("PASS", "references/", "存在 {} 个文件".format(len(files))))
    return len(files)


def check_allowed_ext(skill_dir: Path, results):
    """references 下不应有非 md/json 文件（防止误放脚本）。"""
    refs = skill_dir / "references"
    if not refs.is_dir():
        return
    bad = [p.name for p in refs.iterdir()
           if p.is_file() and p.suffix.lower() not in ALLOWED_EXT]
    if bad:
        results.append(("FAIL", "references/ 扩展名",
                        "含不允许的文件类型: {}".format(bad)))
    else:
        results.append(("PASS", "references/ 扩展名", "全部为 .md/.json"))


def iter_text_outside_code(text: str):
    """逐行产出 (行号, 行文本)，跳过 ``` 代码块内的行。"""
    inside = False
    for i, ln in enumerate(text.splitlines(), 1):
        if ln.strip().startswith("```"):
            inside = not inside
            continue
        if inside:
            continue
        yield i, ln


def check_links(skill_dir: Path, results):
    """校验全部内部链接目标存在。返回检查到的链接数。"""
    existing = {p.relative_to(skill_dir).as_posix()
                for p in skill_dir.rglob("*") if p.is_file()}
    link_md = re.compile(r"\[([^\]]*)\]\(([^)\s]+)\)")
    ref_code = re.compile(r"`(references/[A-Za-z0-9_\-]+\.(?:md|json))`")

    total = 0
    broken = []
    for f in sorted(skill_dir.rglob("*.md")):
        text = f.read_text(encoding="utf-8", errors="replace")
        frel = f.relative_to(skill_dir).as_posix()
        for lineno, ln in iter_text_outside_code(text):
            for m in ref_code.finditer(ln):
                total += 1
                if m.group(1) not in existing:
                    broken.append("{}:{} -> {}（目标不存在）".format(frel, lineno, m.group(1)))
            for m in link_md.finditer(ln):
                target = m.group(2).strip()
                if target.startswith(("http://", "https://", "mailto:")):
                    continue
                path_part = target.split("#")[0]
                if not path_part:
                    continue
                if not (path_part.endswith((".md", ".json", ".py", ".ps1")) or "/" in path_part):
                    continue
                total += 1
                try:
                    rel = (f.parent / path_part).resolve().relative_to(skill_dir).as_posix()
                except ValueError:
                    broken.append("{}:{} -> {}（超出包根目录）".format(frel, lineno, target))
                    continue
                if rel not in existing:
                    broken.append("{}:{} -> {}（目标不存在: {}）".format(
                        frel, lineno, target, rel))
    if broken:
        for b in broken:
            results.append(("FAIL", "内链", b))
    else:
        results.append(("PASS", "内链", "{} 处引用全部有效".format(total)))
    return total


def check_manifest(skill_dir: Path, manifest_path: Path, results):
    """校验 MANIFEST 的 size_bytes 与 SHA-256，并检查覆盖完整性。返回条目数。"""
    if not manifest_path.is_file():
        results.append(("FAIL", "MANIFEST", "文件不存在: {}".format(manifest_path)))
        return 0
    try:
        mf = json.loads(manifest_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as e:
        results.append(("FAIL", "MANIFEST", "JSON 解析失败: {}".format(e)))
        return 0

    # 4.1 自身不自哈希的显式声明
    self_hash = mf.get("self_hash", None)
    declares = mf.get("note_self_not_hashed") or mf.get("self_not_hashed")
    if declares:
        results.append(("PASS", "MANIFEST 自哈希声明",
                        "显式声明不自哈希: {!r}".format(str(declares)[:80])))
    else:
        results.append(("FAIL", "MANIFEST 自哈希声明",
                        "缺少 note_self_not_hashed / self_not_hashed 字段，"
                        "无法确认 manifest 不自哈希"))
    if self_hash:
        results.append(("FAIL", "MANIFEST 自哈希声明",
                        "存在 self_hash 字段，manifest 不应哈希自身"))

    entries = mf.get("files") or mf.get("entries") or []
    if not isinstance(entries, list):
        results.append(("FAIL", "MANIFEST", "files/entries 不是数组"))
        return 0
    if not entries:
        results.append(("FAIL", "MANIFEST", "条目数为 0"))
        return 0

    # 4.2 逐条校验
    bad_size, bad_hash, missing = [], [], []
    listed = set()
    for e in entries:
        rel = e.get("path") or e.get("name")
        if not rel:
            results.append(("FAIL", "MANIFEST", "存在缺少 path 的条目"))
            continue
        listed.add(rel)
        p = skill_dir / rel
        if not p.is_file():
            missing.append(rel)
            continue
        real_size = p.stat().st_size
        if e.get("size_bytes") != real_size:
            bad_size.append("{}: 记录 {} 实际 {}".format(rel, e.get("size_bytes"), real_size))
        real_hash = sha256_of(p)
        recorded = (e.get("sha256") or "").lower()
        if recorded != real_hash:
            bad_hash.append("{}: 记录 {} 实际 {}".format(rel, recorded[:16], real_hash[:16]))

    for x in missing:
        results.append(("FAIL", "MANIFEST 条目", "文件不存在: {}".format(x)))
    for x in bad_size:
        results.append(("FAIL", "MANIFEST size_bytes", x))
    for x in bad_hash:
        results.append(("FAIL", "MANIFEST sha256", x))
    if not (missing or bad_size or bad_hash):
        results.append(("PASS", "MANIFEST 条目",
                        "{} 条全部 size_bytes 与 SHA-256 相符".format(len(entries))))

    # 4.3 覆盖完整性：包内每个文件都必须在 MANIFEST 中（manifest 自身除外）
    actual = {p.relative_to(skill_dir).as_posix()
              for p in skill_dir.rglob("*") if p.is_file()}
    actual.discard(MANIFEST_NAME)
    extra = sorted(actual - listed)
    ghost = sorted(listed - actual)
    if extra:
        results.append(("FAIL", "MANIFEST 覆盖",
                        "{} 个文件未纳入 MANIFEST: {}".format(len(extra), extra[:6])))
    if ghost:
        results.append(("FAIL", "MANIFEST 覆盖",
                        "{} 个条目指向不存在的文件: {}".format(len(ghost), ghost[:6])))
    if not extra and not ghost:
        results.append(("PASS", "MANIFEST 覆盖",
                        "{} 个文件全部纳入且无多余条目".format(len(actual))))
    return len(entries)


def main():
    ap = argparse.ArgumentParser(description="StreamPunk Skill 结构与元数据校验器")
    ap.add_argument("--skill", required=True, help="Skill 目录（含 SKILL.md 与 references/）")
    ap.add_argument("--manifest", default=None,
                    help="MANIFEST.json 路径，默认 <skill>/MANIFEST.json")
    ap.add_argument("--json", action="store_true", help="以 JSON 输出结果")
    args = ap.parse_args()

    skill_dir = Path(args.skill).resolve()
    if not skill_dir.is_dir():
        print("ERROR: Skill 目录不存在: {}".format(skill_dir), file=sys.stderr)
        return EXIT_USAGE

    manifest_path = (Path(args.manifest).resolve() if args.manifest
                     else skill_dir / MANIFEST_NAME)

    results = []
    ok_fm = check_front_matter(skill_dir, results)
    nref = check_references_exist(skill_dir, results)
    check_allowed_ext(skill_dir, results)
    nlinks = check_links(skill_dir, results)
    nentries = check_manifest(skill_dir, manifest_path, results)

    fails = [r for r in results if r[0] == "FAIL"]

    # 扫描规模
    scanned = len([p for p in skill_dir.rglob("*") if p.is_file()])
    md_scanned = len(list(skill_dir.rglob("*.md")))

    if args.json:
        print(json.dumps({
            "skill": str(skill_dir),
            "scanned_files": scanned,
            "scanned_markdown": md_scanned,
            "references_files": nref,
            "links_checked": nlinks,
            "manifest_entries": nentries,
            "results": [{"status": s, "check": c, "detail": d} for s, c, d in results],
            "exit_code": (EXIT_EMPTY if (md_scanned == 0 or nref == 0)
                          else EXIT_FAIL if fails else EXIT_OK),
        }, ensure_ascii=False, indent=2))
    else:
        for status, check, detail in results:
            print("[{}] {:<24} {}".format(status, check, detail))
        print()
        print("=== 统计 ===")
        print("  扫描文件总数:", scanned)
        print("  markdown 文件:", md_scanned)
        print("  references 文件:", nref)
        print("  内链检查数:", nlinks)
        print("  MANIFEST 条目:", nentries)
        print()
        print("=== 结论 ===")
        print("  PASS: {}".format(len([r for r in results if r[0] == "PASS"])))
        print("  FAIL: {}".format(len(fails)))

    # ---- 关键：零覆盖时绝不返回 0，也不混同为普通检查失败 ----
    # 退出码语义必须严格区分：
    #   1 = 检查跑了、发现内容有问题（如 front matter 缺字段）
    #   2 = 根本无法检查（references 为空 / 没有任何 markdown）
    # 只统计包内全部 md 是不够的：空包仍有 SKILL.md，md_scanned 会是 1，
    # 从而把「结构性空包」误报成 exit 1。必须同时看 references/ 的文件数。
    zero_coverage = (md_scanned == 0 or nref == 0)
    if zero_coverage:
        if not args.json:
            print()
            print("=" * 60)
            print("ERROR: 零覆盖，无法进行有效校验。")
            print("       markdown 文件数 = {}，references 文件数 = {}".format(
                md_scanned, nref))
            print("       这不代表通过——说明路径错误或包为空。")
            print("       退出码 2（结构性错误，而非检查失败）。")
            print("=" * 60)
        return EXIT_EMPTY

    if fails:
        if not args.json:
            print()
            print("=" * 60)
            print("FAILED: {} 项校验未通过。退出码 1。".format(len(fails)))
            print("=" * 60)
        return EXIT_FAIL

    if not args.json:
        print()
        print("=" * 60)
        print("OK: {} 个文件、{} 处内链、{} 个 MANIFEST 条目全部通过。".format(
            scanned, nlinks, nentries))
        print("=" * 60)
    return EXIT_OK


if __name__ == "__main__":
    sys.exit(main())
