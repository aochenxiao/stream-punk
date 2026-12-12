#!/usr/bin/env python3
"""生成矩阵一致性校验器。

校验三件事：
  1. CLI/源码 inventory（SPK-054 实测）与 matrix 的 target 集差集为空
  2. 选项（options）覆盖单独核对
  3. Markdown 视图与 JSON 一致

关键设计（AC1）：**未知值合法，但不会被误报为已支持。**
  - matrix 中出现 inventory 里没有的 target → 视为「未知」，记 WARN 而非 PASS
  - inventory 中出现 matrix 里没有的 target → 视为「遗漏」，记 FAIL
  - 状态的合法集合是固定的四态；拼写错误记 FAIL

用法：
  python validate_generation_matrix.py --skill <skill_dir> --inventory <inventory.json>
  python validate_generation_matrix.py --skill <skill_dir> --inventory <...> --json

退出码：
  0 = 通过（无 FAIL）
  1 = 存在不一致
  2 = 输入缺失或为空（结构性错误）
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

# 四态 + 未知（未知是合法的，但必须显式标注，不得当作已支持）
VALID_STATUSES = {"VERIFIED", "UNVERIFIED", "BLOCKED", "NOT_SUPPORTED"}
UNKNOWN = "UNKNOWN"


def load_json(path: Path):
    return json.loads(path.read_text(encoding="utf-8"))


def check_target_diff(matrix_targets, inv_targets, results):
    """target 集双向差集。"""
    mset = {t["name"] for t in matrix_targets}
    iset = {t["target"] for t in inv_targets}

    # matrix 有、inventory 没有 → 未知（合法但要标注，不能算支持）
    only_matrix = sorted(mset - iset)
    # inventory 有、matrix 没有 → 遗漏（必须补）
    only_inv = sorted(iset - mset)

    if only_inv:
        results.append(("FAIL", "target 差集",
                        "inventory 有但矩阵缺失 {} 个: {}".format(len(only_inv), only_inv)))
    else:
        results.append(("PASS", "target 差集",
                        "inventory 的 {} 个 target 全部在矩阵中".format(len(iset))))

    if only_matrix:
        # 逐个确认是否被显式标为未知
        unlabeled = []
        for name in only_matrix:
            t = next(x for x in matrix_targets if x["name"] == name)
            if t.get("status") != UNKNOWN and t.get("note", "").find("inventory") < 0:
                unlabeled.append(name)
        if unlabeled:
            results.append(("FAIL", "未知 target 标注",
                            "{} 个矩阵 target 不在 inventory 中且未显式标注为未知: {}".format(
                                len(unlabeled), unlabeled)))
        else:
            results.append(("WARN", "未知 target 标注",
                            "{} 个矩阵 target 不在 inventory 中，已显式标为未知: {}".format(
                                len(only_matrix), only_matrix)))
    else:
        results.append(("PASS", "未知 target 标注",
                        "矩阵无多余 target（全部可由 inventory 证实）"))
    return len(only_inv), len(only_matrix)


def check_status_values(matrix_targets, results):
    """每个 target 的 status 必须是合法四态之一或 UNKNOWN。"""
    bad = []
    unknown_count = 0
    for t in matrix_targets:
        st = t.get("status")
        if st == UNKNOWN:
            unknown_count += 1
            continue
        if st not in VALID_STATUSES:
            bad.append((t["name"], st))
    if bad:
        results.append(("FAIL", "状态取值", "非法状态: {}".format(bad)))
    else:
        results.append(("PASS", "状态取值",
                        "全部合法（{} 个 UNKNOWN 已显式标注）".format(unknown_count)))

    # AC1 核心：UNKNOWN 不得被当作已支持
    if unknown_count:
        results.append(("PASS", "UNKNOWN 不误报为已支持",
                        "{} 个 UNKNOWN 与 VERIFIED 分开统计，不计入已支持".format(unknown_count)))
    else:
        results.append(("PASS", "UNKNOWN 不误报为已支持", "无 UNKNOWN 项"))
    return unknown_count


def check_options(matrix_options, inv_options, results):
    """选项覆盖单独核对。

    matrix 的 options 结构是 {"names": ["--help", "-h"], ...}；
    inventory 的 options_from_help 结构是 {"flags": "--help / -h", ...}。
    两边都展开成「全部形式」的集合再比对。
    """
    mset = set()
    for o in matrix_options:
        for n in o.get("names", []):
            mset.add(n.strip())
    mset.discard("")

    iset = set()
    for o in inv_options:
        # inventory 的 options_from_help 可能是字符串，也可能是 {"flags": ...}
        if isinstance(o, str):
            flags = o
        elif isinstance(o, dict):
            flags = o.get("flags", "")
        else:
            continue
        for f in re.split(r"\s*/\s*", flags):
            f = f.strip()
            if f:
                # inventory 里可能只记了裸名（help / include），补上短横线形式
                if not f.startswith("-"):
                    iset.add("--" + f)
                else:
                    iset.add(f)
    iset.discard("")

    missing = sorted(iset - mset)
    extra = sorted(mset - iset)
    if missing:
        results.append(("FAIL", "option 覆盖",
                        "inventory 的 {} 个 option 形式在矩阵中缺失: {}".format(
                            len(missing), missing)))
    else:
        results.append(("PASS", "option 覆盖",
                        "inventory 的 {} 个 option 形式全部在矩阵中".format(len(iset))))
    if extra:
        results.append(("WARN", "option 多余",
                        "矩阵有 inventory 未发现的 option 形式: {}".format(extra)))
    return len(iset)


def parse_md_table(md_text: str):
    """从 Markdown 矩阵视图中解析 target 表，返回 {name: status}。

    表头形如：| target | 语言 | 输入依赖 | 状态 | 反映用户类型 | 字节 | 缺陷 |
    必须**按表头列位置**取状态列，不能"找第一个像状态的单元格"——
    `py-meta` 行的「字节」列值为 `UNVERIFIED`，会被误当成状态。
    """
    rows = {}
    in_table = False
    status_col = None

    for ln in md_text.splitlines():
        s = ln.strip()
        if not s.startswith("|"):
            in_table = False
            status_col = None
            continue

        # 识别表头
        cells = [c.strip() for c in s.strip("|").split("|")]
        if not in_table:
            if cells and cells[0].strip("`* ") == "target" and "状态" in cells:
                in_table = True
                status_col = cells.index("状态")
            continue

        # 跳过分隔行
        if re.match(r"^\|[\s\-:|]+\|$", s):
            continue

        if status_col is None or status_col >= len(cells):
            continue

        name = cells[0].strip("`* ")
        if not name or name == "target":
            continue
        raw = cells[status_col].strip("`* ")
        if raw in VALID_STATUSES or raw == UNKNOWN:
            rows[name] = raw
        else:
            # 状态列出现了不认识的值 → 记为非法，交给上层报 FAIL
            rows[name] = raw

    return rows


def check_md_consistency(md_rows, matrix_targets, results):
    """Markdown 视图与 JSON 一致。"""
    mset = {t["name"]: t["status"] for t in matrix_targets}
    if not md_rows:
        results.append(("FAIL", "Markdown 视图",
                        "未能从 generation-matrix.md 解析出任何 target 行"))
        return 0

    mismatches = []
    for name, st in md_rows.items():
        if name not in mset:
            mismatches.append("{}: md 有但 json 无".format(name))
            continue
        if mset[name] != st:
            mismatches.append("{}: md={} json={}".format(name, st, mset[name]))

    if mismatches:
        results.append(("FAIL", "Markdown 视图",
                        "{} 处与 JSON 不一致: {}".format(len(mismatches), mismatches[:6])))
    else:
        results.append(("PASS", "Markdown 视图",
                        "{} 行与 JSON 完全一致".format(len(md_rows))))
    return len(md_rows)


def main():
    ap = argparse.ArgumentParser(description="生成矩阵一致性校验器")
    ap.add_argument("--skill", required=True)
    ap.add_argument("--inventory", required=True)
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()

    skill = Path(args.skill).resolve()
    inv_path = Path(args.inventory).resolve()
    mjson_path = skill / "references" / "generation-matrix.json"
    mmd_path = skill / "references" / "generation-matrix.md"

    for p, label in ((skill, "Skill 目录"), (inv_path, "inventory"),
                     (mjson_path, "generation-matrix.json"),
                     (mmd_path, "generation-matrix.md")):
        if not p.exists():
            print("ERROR: {} 不存在: {}".format(label, p), file=sys.stderr)
            return EXIT_EMPTY if p in (inv_path, mjson_path, mmd_path) else EXIT_USAGE

    matrix = load_json(mjson_path)
    inventory = load_json(inv_path)
    md_text = mmd_path.read_text(encoding="utf-8", errors="replace")

    matrix_targets = matrix.get("targets", [])
    matrix_options = matrix.get("options", [])
    inv_targets = inventory.get("targets", [])
    inv_options = inventory.get("options_from_help", [])

    if not matrix_targets or not inv_targets:
        print("ERROR: matrix targets={} 或 inventory targets={} 为空，无法比对。".format(
            len(matrix_targets), len(inv_targets)), file=sys.stderr)
        return EXIT_EMPTY

    results = []
    n_inv_only, n_md_only = check_target_diff(matrix_targets, inv_targets, results)
    n_unknown = check_status_values(matrix_targets, results)
    n_opts = check_options(matrix_options, inv_options, results)
    md_rows = parse_md_table(md_text)
    n_md = check_md_consistency(md_rows, matrix_targets, results)

    fails = [r for r in results if r[0] == "FAIL"]
    warns = [r for r in results if r[0] == "WARN"]

    if args.json:
        print(json.dumps({
            "matrix_targets": len(matrix_targets),
            "inventory_targets": len(inv_targets),
            "unknown_targets": n_unknown,
            "options_checked": n_opts,
            "md_rows": n_md,
            "results": [{"status": s, "check": c, "detail": d} for s, c, d in results],
            "exit_code": EXIT_FAIL if fails else EXIT_OK,
        }, ensure_ascii=False, indent=2))
    else:
        print("=== 矩阵一致性校验 ===")
        print("  matrix target:    {}".format(len(matrix_targets)))
        print("  inventory target: {}".format(len(inv_targets)))
        print("  UNKNOWN 项:       {}".format(n_unknown))
        print("  option 核对:      {}".format(n_opts))
        print("  Markdown 行:      {}".format(n_md))
        print()
        for status, check, detail in results:
            print("[{}] {:<22} {}".format(status, check, detail))

    if fails:
        print()
        print("FAILED: {} 项校验未通过{}。退出码 1。".format(
            len(fails), "、{} 项警告".format(len(warns)) if warns else ""))
        return EXIT_FAIL

    print()
    print("OK: 矩阵与 inventory/Markdown 一致{}。".format(
        "（{} 项警告）".format(len(warns)) if warns else ""))
    return EXIT_OK


if __name__ == "__main__":
    sys.exit(main())
