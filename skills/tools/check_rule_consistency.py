#!/usr/bin/env python3
"""关键规则一致性扫描。

检查两类规则：
  R1  旧 Skill ID 不得被当作独立 Skill 名称或路由目标
  R2  已验证的全局红线在入口与对应 reference 中一致，或明确引用唯一事实源

============================================================================
重要的能力边界（AC1：不把文本匹配当成语义 PASS）
============================================================================

本脚本做的是**文本上下文启发式扫描**，不是语义理解。它的结论必须按以下
方式理解，否则会误用：

【能可靠判定】
  - 某个旧 Skill ID 出现/不出现
  - 出现时同一行/邻行是否有「废弃」「迁移」等明确语境词
  - 同一条红线在多个文件中是否都有陈述
  - 某文件是否链接到唯一事实源（generation-matrix.md）

【不能判定】
  - 「这句话是否真的在引导用户使用旧 Skill」——需要语义理解
  - 「红线的措辞是否**语义等价**」——只能检测关键词共现
  - 「用户读完会不会误解」——无法从文本判断

【已知漏报（false negative）】
  - 用非标准措辞描述旧 Skill 路由，例如只说「用 cpp-types 那个 skill」
    （省掉了 stream-punk- 前缀）→ 本脚本检测不到
  - 把旧名拆成变量拼接、写成图片、写在 HTML 注释外的地方 → 检测不到
  - 红线换了同义词表述（如「必须」改成「务请」）→ 关键词匹配可能失败

【已知误报（false positive）】
  - 在「我们**不再**提供 stream-punk-go」中，若「不再」不在允许词表 → 误报
  - 在迁移表里写 `` `stream-punk-go` → `go.md` `` 若没有 references/ 字样
    → 需要 allowed_contexts 覆盖，否则误报
  - 代码块里示例性地写出旧名 → 会被当成违规（已做代码块排除）

因此：**脚本输出 PASS 只代表"未发现文本层违规"，不代表"规则语义正确"。**
最终判定必须人工复核脚本给出的每一个命中位置。

退出码：
  0 = 未发现问题（在文本启发式意义上）
  1 = 发现疑似违规
  2 = 扫描文件数为 0（结构性错误）
  3 = 用法错误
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

MISMATCH_BOUNDARIES = {
    "reliable": [
        "旧 Skill ID 的出现与缺席",
        "出现时同行/邻行的废弃、迁移、对比语境词",
        "同一条红线在多个文件中的关键词共现",
        "文件是否链接到 generation-matrix.md",
    ],
    "not_judgeable": [
        "某句是否真的在引导用户使用旧 Skill（需语义理解）",
        "红线措辞是否语义等价（只检测关键词共现）",
        "用户是否会误解（无法从文本判断）",
    ],
    "false_negatives": [
        "省略 stream-punk- 前缀的简写路由（如「用 cpp-types 那个 skill」）",
        "变量拼接、图片、非代码块之外的隐式写法",
        "红线换成同义词表述（必须→务请）导致关键词失配",
    ],
    "false_positives": [
        "否定句里的旧名（「不再提供 stream-punk-go」）若否定词不在词表",
        "迁移表缺 references/ 字样时",
        "代码块内示例性写出旧名（已通过代码块排除缓解）",
    ],
}


def iter_outside_code(text: str):
    """逐行产出 (行号, 行文本)，跳过 ``` 代码块与 YAML front matter 之外的说明。"""
    inside = False
    for i, ln in enumerate(text.splitlines(), 1):
        if ln.strip().startswith("```"):
            inside = not inside
            continue
        if inside:
            continue
        yield i, ln


def load_ids(path: Path):
    data = json.loads(path.read_text(encoding="utf-8"))
    ids = [x["id"] for x in data.get("ids", [])]
    ctx = data.get("allowed_contexts", {})
    allowed = set()
    for k in ("deprecation_keywords", "migration_keywords", "comparison_keywords"):
        allowed.update(ctx.get(k, []))
    scope = data.get("scan_scope", {})
    excludes = scope.get("exclude", ["baseline/**"])
    return ids, allowed, excludes


def is_excluded(rel: str, patterns) -> bool:
    for pat in patterns:
        p = pat.replace("**/", "").replace("/**", "")
        if rel.startswith(p.rstrip("*")):
            return True
        if "baseline" in pat and "baseline" in rel:
            return True
    return False


def check_legacy_ids(skill_dir: Path, ids, allowed_ctx, excludes, results):
    """R1：旧 Skill ID 不得被当作独立 Skill 名称或路由。"""
    md_files = [p for p in sorted(skill_dir.rglob("*.md"))
                if not is_excluded(p.relative_to(skill_dir).as_posix(), excludes)]

    hits = []          # 合法语境命中（仅记录）
    violations = []    # 疑似违规

    for f in md_files:
        text = f.read_text(encoding="utf-8", errors="replace")
        frel = f.relative_to(skill_dir).as_posix()
        lines = text.splitlines()
        for lineno, ln in iter_outside_code(text):
            found = [x for x in ids if x in ln]
            if not found:
                continue
            # 检查同行或上下 2 行是否含允许语境词
            window = []
            for d in (-2, -1, 0, 1, 2):
                idx = lineno - 1 + d
                if 0 <= idx < len(lines):
                    window.append(lines[idx])
            ctx_text = "\n".join(window)
            has_ctx = any(w in ctx_text for w in allowed_ctx)
            if has_ctx:
                hits.append((frel, lineno, found))
            else:
                violations.append((frel, lineno, found, ln.strip()[:100]))

    if violations:
        for frel, lineno, found, snippet in violations:
            results.append(("FAIL", "旧 Skill ID",
                            "{}:{} 把 {} 当作独立 Skill 使用（无废弃/迁移语境）: {}".format(
                                frel, lineno, found, snippet)))
    else:
        results.append(("INFO", "旧 Skill ID",
                        "{} 个文件扫描完毕，{} 处提及全在废弃/迁移语境中，无路由违规".format(
                            len(md_files), len(hits))))
    return len(hits), len(violations)


def check_four_state_rule(skill_dir: Path, results):
    """R2b：SKILL.md 规则 2「能力状态必须带四态标注」在 reference 中的落地。

    判定原则（AC4「一致或明确引用唯一事实源」）：
      - 一份 reference 若**讨论 target 可用性**，就必须出现状态词；
      - 若只是纯语法/协议说明（不含 target 概念），标记为「不适用」而非遗漏。
    「不适用」与「遗漏」必须区分，否则会产生大量无意义告警。
    """
    refs = sorted((skill_dir / "references").glob("*.md"))
    states = ("VERIFIED", "UNVERIFIED", "BLOCKED", "NOT SUPPORTED")

    has_state = []
    not_applicable = []
    missing = []
    for f in refs:
        t = f.read_text(encoding="utf-8", errors="replace")
        mentioned = [s for s in states if s in t]
        if mentioned:
            has_state.append((f.name, len(mentioned)))
            continue

        # 未标状态时，先看是否明确把状态判断**委托**给唯一事实源
        delegates = ("generation-matrix.md" in t
                     or "generation-matrix.json" in t)
        if delegates:
            not_applicable.append(f.name + "(引用事实源)")
            continue

        # 再看是否真的在讨论「某个 target 可用不可用」。
        # 仅出现 `sp-gen` 工具名不算——那只说明提到了这个命令，
        # 不代表在陈述 target 的可用性。必须出现具体的 target 命名形态。
        target_name_pat = re.compile(
            r"`-t\s+[a-z][a-z0-9\-]*`"      # -t ts-meta 这种具体 target
            r"|`(?:ts|py|java|go|kotlin|rust|js)(?:-meta)?`"  # 裸 target 名
            r"|spoi-[a-z]+(?:-[a-z]+)?`"    # spoi-xxx
        )
        if target_name_pat.search(t):
            missing.append(f.name)
        else:
            not_applicable.append(f.name)

    if missing:
        results.append(("FAIL", "四态规则落地",
                        "{} 份 reference 讨论 target 但未标注任何状态: {}".format(
                            len(missing), missing)))
    else:
        results.append(("PASS", "四态规则落地",
                        "{} 份标注状态，{} 份为纯语法/协议说明（不适用），无遗漏".format(
                            len(has_state), len(not_applicable))))
    return len(has_state), len(not_applicable), len(missing)


def check_redlines(skill_dir: Path, results):
    """R2：全局红线在入口与 reference 中一致，或引用唯一事实源。

    检测 SKILL.md 声明的每条红线，是否在至少一个 reference 中有对应陈述，
    或者 SKILL.md/该 reference 明确链接到唯一事实源。
    """
    skill_md = skill_dir / "SKILL.md"
    if not skill_md.is_file():
        results.append(("FAIL", "红线一致性", "SKILL.md 不存在"))
        return 0
    text = skill_md.read_text(encoding="utf-8", errors="replace")

    # 从 SKILL.md 的「全局规则」段提取规则标题
    rules = []
    in_rules = False
    for ln in text.splitlines():
        if re.match(r"^##\s*全局规则", ln):
            in_rules = True
            continue
        if in_rules and re.match(r"^##\s", ln):
            break
        if in_rules:
            m = re.match(r"^###\s+(.+)$", ln)
            if m:
                rules.append(m.group(1).strip())

    if not rules:
        results.append(("INFO", "红线一致性", "SKILL.md 未找到「全局规则」小节标题"))
        return 0

    refs = [p for p in sorted((skill_dir / "references").glob("*.md"))]
    missing = []
    for r in rules:
        # 取规则标题里的关键词（去掉序号与标点）
        core = re.sub(r"^[\d\.\s]+", "", r).strip()
        key_terms = [w for w in re.split(r"[\s、（）()]+", core) if len(w) >= 2][:3]
        if not key_terms:
            continue
        found_in = None
        for f in refs:
            ft = f.read_text(encoding="utf-8", errors="replace")
            if any(t in ft for t in key_terms):
                found_in = f.name
                break
        if not found_in:
            # 允许「引用唯一事实源」作为替代
            if "generation-matrix.md" in text:
                continue
            missing.append(r)

    if missing:
        results.append(("WARN", "红线一致性",
                        "{} 条规则未在 reference 中找到对应陈述（可能依赖唯一事实源）: {}".format(
                            len(missing), missing)))
    else:
        results.append(("INFO", "红线一致性",
                        "SKILL.md 的 {} 条全局规则均能在 reference 找到对应或引用唯一事实源".format(
                            len(rules))))
    return len(rules)


def check_single_source(skill_dir: Path, results):
    """唯一事实源：入口是否明确指向 generation-matrix.md。"""
    skill_md = skill_dir / "SKILL.md"
    if not skill_md.is_file():
        return False
    text = skill_md.read_text(encoding="utf-8", errors="replace")
    ok = "generation-matrix.md" in text
    if ok:
        results.append(("PASS", "唯一事实源",
                        "SKILL.md 明确指向 generation-matrix.md 作为状态依据"))
    else:
        results.append(("FAIL", "唯一事实源",
                        "SKILL.md 未引用 generation-matrix.md 作为唯一事实源"))
    return ok


def main():
    ap = argparse.ArgumentParser(description="关键规则一致性扫描")
    ap.add_argument("--skill", required=True)
    ap.add_argument("--ids", default=None,
                    help="legacy-skill-ids.json 路径，默认 <skill>/tools/legacy-skill-ids.json")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--boundaries", action="store_true",
                    help="打印误报/漏报边界说明")
    args = ap.parse_args()

    skill = Path(args.skill).resolve()
    ids_path = Path(args.ids).resolve() if args.ids else skill / "tools" / "legacy-skill-ids.json"

    if not skill.is_dir():
        print("ERROR: Skill 目录不存在: {}".format(skill), file=sys.stderr)
        return EXIT_USAGE
    if not ids_path.is_file():
        print("ERROR: legacy-skill-ids.json 不存在: {}".format(ids_path), file=sys.stderr)
        return EXIT_EMPTY

    ids, allowed_ctx, excludes = load_ids(ids_path)
    if not ids:
        print("ERROR: legacy-skill-ids.json 的 ids 为空", file=sys.stderr)
        return EXIT_EMPTY

    results = []
    n_hits, n_viol = check_legacy_ids(skill, ids, allowed_ctx, excludes, results)
    n_rules = check_redlines(skill, results)
    n_state, n_na, n_missing = check_four_state_rule(skill, results)
    check_single_source(skill, results)

    scanned = len([p for p in skill.rglob("*.md")
                   if not is_excluded(p.relative_to(skill).as_posix(), excludes)])
    fails = [r for r in results if r[0] == "FAIL"]

    if args.json:
        print(json.dumps({
            "skill": str(skill),
            "scanned_markdown": scanned,
            "legacy_ids_checked": len(ids),
            "legacy_mentions_allowed": n_hits,
            "legacy_violations": n_viol,
            "global_rules": n_rules,
            "results": [{"level": l, "check": c, "detail": d} for l, c, d in results],
            "boundaries": MISMATCH_BOUNDARIES,
            "exit_code": EXIT_EMPTY if scanned == 0 else (EXIT_FAIL if fails else EXIT_OK),
        }, ensure_ascii=False, indent=2))
    else:
        print("=== 关键规则一致性扫描 ===")
        print("  扫描 markdown:     {}".format(scanned))
        print("  旧 Skill ID:       {} 个".format(len(ids)))
        print("  合法语境提及:       {} 处".format(n_hits))
        print("  疑似违规:           {} 处".format(n_viol))
        print("  SKILL.md 全局规则:  {} 条".format(n_rules))
        print()
        for level, check, detail in results:
            print("[{}] {:<14} {}".format(level, check, detail))

    if args.boundaries and not args.json:
        print()
        print("=== 能力边界（务必阅读）===")
        print("能可靠判定:")
        for x in MISMATCH_BOUNDARIES["reliable"]:
            print("  + {}".format(x))
        print("不能判定:")
        for x in MISMATCH_BOUNDARIES["not_judgeable"]:
            print("  - {}".format(x))
        print("已知漏报:")
        for x in MISMATCH_BOUNDARIES["false_negatives"]:
            print("  ! {}".format(x))
        print("已知误报:")
        for x in MISMATCH_BOUNDARIES["false_positives"]:
            print("  ! {}".format(x))

    if scanned == 0:
        print()
        print("ERROR: 扫描到的 markdown 文件数为 0，退出码 2。")
        return EXIT_EMPTY

    if fails:
        print()
        print("FAILED: {} 项疑似违规。退出码 1。".format(len(fails)))
        print("注意：本脚本是文本启发式，每个命中都需人工复核后再判定。")
        return EXIT_FAIL

    print()
    print("OK: 未发现文本层违规，退出码 0。")
    print("注意：PASS 只代表「未发现文本层违规」，不代表规则语义正确。")
    return EXIT_OK


if __name__ == "__main__":
    sys.exit(main())
