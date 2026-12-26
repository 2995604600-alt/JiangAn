#!/usr/bin/env python3
"""检查仓库文档的引用、用例编号和统计数。

用法：
    python scripts/check_docs.py
    python scripts/check_docs.py --root 副本目录

检查项：
    1. 引用：Markdown 链接和反引号里的仓库路径，是否指向存在的文件或目录
    2. 用例编号：37 里的重复编号、模块内缺号、未登记的缩写，别处引用了不存在的编号
    3. 统计数：文档写的条数、份数、张数、件数是否与实际一致，同一统计多处取值不同

只读，不写任何文件。数值冲突只列双方位置，不选值、不改文档。
退出码：0 无问题；1 有问题；2 用法或读取错误。
"""

import argparse
import json
import re
import sys
from pathlib import Path

DEFAULT_ROOT = Path(__file__).resolve().parents[1]
DESIGN = "Docs/JiangAn-玩法与剧情扩展-20261226"
CASES = DESIGN + "/37-测试用例.md"
TOC = DESIGN + "/00-总目录.md"
SCAN_DIRS = ("Docs", "Tools", "ArtPreviews", "scripts")
SKIP_PARTS = {".git", "Legacy", "Intermediate", "Binaries", "Saved", "DerivedDataCache", "__pycache__"}
TEXT_EXT = (".md", ".json", ".py", ".sh", ".cpp", ".h", ".hpp", ".csv", ".txt")
SKIP_PREFIX = ("http://", "https://", "mailto:", "#", "C:", "c:", "glb/", "Saved/")
REPO_DIRS = ("Docs", "Tools", "Data", "Source", "Legacy", "ArtPreviews", "scripts", "Content", "Config")
KNOWN_SEGMENTS = set(REPO_DIRS) | {
    "交接", "QA", "LogicHarness", "MapDesign", "地图数据-20261226",
    "JiangAn-玩法与剧情扩展-20261226", "Preview", "OriginalImage",
}
TICK = chr(96)
BACKSLASH = chr(92)
CODE_RE = re.compile(TICK + "([^" + TICK + "]+)" + TICK)
CASE_RE = re.compile("T-[A-Z]+-[0-9]{3}")

PROSE_ANCHORS = (
    ("用例总数", "([0-9]+)[ ]*条(?:可执行)?用例", "cases"),
    ("设计文档数", "([0-9]+)[ ]*份文档", "design_docs"),
    ("数据表数", "([0-9]+)[ ]*张(?:内容)?表", "tables"),
    ("数据表总条数", "张表共[ ]*([0-9]+)[ ]*条", "table_rows"),
)

ROW_ANCHORS = (
    ("商品件数", ("商品",), "件", "items"),
    ("家具件数", ("家具",), "件", "furniture"),
    ("载具辆数", ("载具", "乘用车"), "辆", "cars"),
    ("宠物只数", ("宠物",), "只", "pets"),
    ("摊位级数", ("摊位等级",), "级", "stall"),
    ("房产处数", ("房产",), "处", "houses"),
    ("人物数", ("人物", "人物总数"), "位", None),
    ("结局数", ("结局", "结局数量"), "个", None),
    ("可恋爱角色数", ("可恋爱", "可恋爱角色"), "位", None),
)


def rel(root, path):
    try:
        return path.relative_to(root).as_posix()
    except ValueError:
        return path.as_posix()


def read_lines(path):
    return path.read_text(encoding="utf-8").splitlines()


def iter_markdown(root):
    files = list(sorted(root.glob("*.md")))
    for name in SCAN_DIRS:
        base = root / name
        if not base.is_dir():
            continue
        for item in sorted(base.rglob("*.md")):
            if SKIP_PARTS & set(item.relative_to(root).parts):
                continue
            files.append(item)
    return files


def find_links(line):
    targets = []
    index = 0
    while True:
        index = line.find("](", index)
        if index < 0:
            return targets
        start = line.rfind("[", 0, index)
        end = line.find(")", index + 2)
        if start >= 0 and end > index:
            target = line[index + 2:end]
            if target and " " not in target and "(" not in target:
                targets.append(target)
        index += 2


def clean_token(token):
    token = token.strip()
    for cut in ("#", ":"):
        head = token.split(cut)[0]
        if head:
            token = head
    while token and token[-1] in "、。，；：）」』】,.;":
        token = token[:-1]
    while token.startswith("./"):
        token = token[2:]
    return token


def looks_like_path(token):
    if "/" not in token:
        return False
    if any(ch in token for ch in "*?<>{}" + BACKSLASH):
        return False
    segments = token.split("/")
    if token.endswith("/"):
        segments = segments[:-1]
    for seg in segments:
        if seg == "" or (seg.startswith(".") and seg not in (".", "..")):
            return False
    if token.endswith("/"):
        return True
    return token.endswith(TEXT_EXT)


def has_known_segment(token):
    for seg in token.split("/"):
        if seg in KNOWN_SEGMENTS:
            return True
    return False


def resolve(root, base, token):
    candidates = []
    if token.split("/")[0] in REPO_DIRS:
        candidates.append(root / token)
    candidates.append(base / token)
    candidates.append(root / token)
    for cand in candidates:
        if cand.exists():
            return cand
    return None


def check_references(root, files, findings):
    checked = 0
    external = 0
    for path in files:
        base = path.parent
        for no, line in enumerate(read_lines(path), 1):
            tokens = [("链接", target) for target in find_links(line)]
            for m in CODE_RE.finditer(line):
                for word in m.group(1).split():
                    tokens.append(("路径", word))
            for kind, raw in tokens:
                if raw.startswith(SKIP_PREFIX):
                    continue
                token = clean_token(raw)
                if not token:
                    continue
                if kind == "路径":
                    if not looks_like_path(token):
                        continue
                    if not has_known_segment(token):
                        external += 1
                        continue
                checked += 1
                if resolve(root, base, token) is None:
                    findings.append(("引用", rel(root, path) + ":" + str(no) + " " + kind + "指向不存在的目标 " + token))
    return checked, external


def check_cases(root, files, findings):
    spec = root / CASES
    if not spec.is_file():
        findings.append(("编号", CASES + " 缺失，无法核对用例编号"))
        return 0, set()
    defined = {}
    declared = set()
    for no, line in enumerate(read_lines(spec), 1):
        cells = [c.strip() for c in line.split("|")]
        if len(cells) < 3:
            continue
        first = cells[1]
        if CASE_RE.fullmatch(first):
            defined.setdefault(first, []).append(no)
        elif len(first) == 5 and first[0] == TICK and first[-1] == TICK:
            if re.fullmatch("[A-Z]{3}", first[1:-1]):
                declared.add(first[1:-1])
    for case in sorted(defined):
        lines = defined[case]
        if len(lines) > 1:
            positions = "、".join(CASES + ":" + str(n) for n in lines)
            findings.append(("编号", "用例编号重复 " + case + "：" + positions))
    modules = {}
    for case in defined:
        parts = case.split("-")
        modules.setdefault(parts[1], set()).add(int(parts[2]))
    for module in sorted(modules):
        numbers = sorted(modules[module])
        missing = [n for n in range(1, numbers[-1] + 1) if n not in modules[module]]
        if missing:
            names = "、".join("T-" + module + "-" + str(n).zfill(3) for n in missing)
            findings.append(("编号", "模块 " + module + " 缺编号 " + names + "（现有 " + str(numbers[0]) + "–" + str(numbers[-1]) + "）"))
    for module in sorted(set(modules) - declared):
        findings.append(("编号", "模块缩写 " + module + " 未在 37 的缩写表登记"))
    for module in sorted(declared - set(modules)):
        findings.append(("编号", "缩写表登记了 " + module + "，但 37 里没有该模块的用例"))
    for path in files:
        for no, line in enumerate(read_lines(path), 1):
            for case in CASE_RE.findall(line):
                if case not in defined:
                    findings.append(("编号", rel(root, path) + ":" + str(no) + " 引用了 37 中不存在的用例编号 " + case))
    return len(defined), set(defined)


def resolve_doc(root, word):
    design = root / DESIGN
    if len(word) == 2 and word.isdigit():
        for item in sorted(design.glob(word + "-*.md")):
            return item
        return None
    for base in (design, root / "Docs", root / "ArtPreviews" / "MapDesign"):
        for name in (word, word + ".md"):
            cand = base / name
            if cand.exists():
                return cand
    return None


def check_toc(root, findings):
    toc = root / TOC
    if not toc.is_file():
        findings.append(("引用", TOC + " 缺失，无法核对文档清单"))
        return 0
    design = root / DESIGN
    by_num = {}
    for item in sorted(design.glob("*.md")):
        by_num.setdefault(item.name.split("-")[0], []).append(item.name)
    listed_nums = set()
    checked = 0
    for no, line in enumerate(read_lines(toc), 1):
        cells = [c.strip() for c in line.split("|")]
        if len(cells) < 5:
            continue
        first = cells[1]
        if not (len(first) == 4 and first[0] == TICK and first[-1] == TICK and first[1:-1].isdigit()):
            continue
        num = first[1:-1]
        expected = num + "-" + cells[2] + ".md"
        listed_nums.add(num)
        checked += 1
        names = by_num.get(num, [])
        if not names:
            findings.append(("引用", TOC + ":" + str(no) + " 列出的文档不存在 " + expected))
        elif expected not in names:
            findings.append(("引用", TOC + ":" + str(no) + " 写的文档名与实际文件名不一致：目录写 " + expected + "，实际 " + "、".join(names)))
        for span in CODE_RE.findall(cells[4]):
            for word in span.split():
                if word.startswith(SKIP_PREFIX):
                    continue
                if resolve_doc(root, word) is None:
                    findings.append(("引用", TOC + ":" + str(no) + " 依赖列引用了不存在的文档 " + word))
    for num in sorted(by_num):
        if num not in listed_nums and by_num[num] != [Path(TOC).name]:
            findings.append(("引用", DESIGN + "/" + "、".join(by_num[num]) + " 存在于目录，但总目录第三节没有列出"))
    return checked


def table_rows(root, name):
    path = root / "Data" / (name + ".json")
    if not path.is_file():
        return None
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    rows = data.get("rows")
    return len(rows) if isinstance(rows, list) else None


def load_sources(root):
    sources = {}
    spec_path = root / "Data" / "schema.json"
    tables = None
    if spec_path.is_file():
        try:
            tables = json.loads(spec_path.read_text(encoding="utf-8")).get("tables")
        except (OSError, ValueError):
            tables = None
    if isinstance(tables, dict):
        sources["tables"] = (len(tables), "Data/schema.json 的 tables 数")
        total = 0
        complete = True
        for name in tables:
            rows = table_rows(root, name)
            if rows is None:
                complete = False
                total += tables[name].get("expectedCount", 0)
            else:
                total += rows
        where = "Data/*.json 的 rows 合计" if complete else "Data/schema.json 的 expectedCount 合计"
        sources["table_rows"] = (total, where)
    for key in ("items", "furniture", "cars", "pets", "stall", "houses"):
        rows = table_rows(root, key)
        if rows is not None:
            sources[key] = (rows, "Data/" + key + ".json 的 rows 数")
    return sources


def check_counts(root, files, sources, findings):
    statements = {}
    for path in files:
        if path.name == "PROGRESS.md":
            continue
        for no, line in enumerate(read_lines(path), 1):
            pos = rel(root, path) + ":" + str(no)
            for name, pattern, _ in PROSE_ANCHORS:
                for m in re.finditer(pattern, line):
                    statements.setdefault(name, []).append((pos, int(m.group(1))))
            cells = [c.strip() for c in line.split("|")]
            if len(cells) >= 3:
                for name, labels, unit, _ in ROW_ANCHORS:
                    if cells[1] in labels:
                        m = re.match("([0-9]+)[ ]*" + unit, cells[2])
                        if m:
                            statements.setdefault(name, []).append((pos, int(m.group(1))))
    anchor_source = {}
    for name, _, key in PROSE_ANCHORS:
        anchor_source[name] = key
    for name, _, _, key in ROW_ANCHORS:
        anchor_source[name] = key
    total = 0
    for name in sorted(statements):
        items = statements[name]
        total += len(items)
        groups = {}
        for pos, value in items:
            groups.setdefault(value, []).append(pos)
        key = anchor_source.get(name)
        source = sources.get(key) if key else None
        if source:
            value, where = source
            for stated in sorted(groups):
                if stated != value:
                    findings.append(("统计", name + "：" + "、".join(groups[stated]) + " 写 " + str(stated) + "；" + where + " 为 " + str(value)))
        elif len(groups) > 1:
            parts = []
            for stated in sorted(groups):
                parts.append("、".join(groups[stated]) + " 写 " + str(stated))
            findings.append(("统计", name + " 多处取值不一致：" + "；".join(parts)))
    return total


def main():
    parser = argparse.ArgumentParser(description="检查文档引用、用例编号和统计数")
    parser.add_argument("--root", type=Path, default=DEFAULT_ROOT, help="仓库根目录，默认取脚本上一级")
    args = parser.parse_args()
    root = args.root.resolve()
    if not root.is_dir():
        print("根目录不存在：" + str(root))
        return 2
    findings = []
    files = iter_markdown(root)
    refs, external = check_references(root, files, findings)
    cases, defined = check_cases(root, files, findings)
    listed = check_toc(root, findings)
    sources = load_sources(root)
    design = root / DESIGN
    if design.is_dir():
        sources["design_docs"] = (len(list(design.glob("*.md"))), DESIGN + " 目录内 .md 文件数")
    if defined:
        sources["cases"] = (len(defined), CASES + " 的唯一编号数")
    counts = check_counts(root, files, sources, findings)
    print("扫描 " + str(len(files)) + " 个 Markdown 文件")
    print("检查了 " + str(refs) + " 处引用、" + str(cases) + " 个用例编号、" + str(listed) + " 条目录条目、" + str(counts) + " 处统计数")
    print("另有 " + str(external) + " 处路径引用不含仓库目录名，视为仓库外或外部库，未计入")
    if not findings:
        print("全部通过：引用、用例编号、统计数均一致")
        return 0
    print("发现 " + str(len(findings)) + " 处问题：")
    for kind, message in findings:
        print("  [" + kind + "] " + message)
    return 1


if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main())
