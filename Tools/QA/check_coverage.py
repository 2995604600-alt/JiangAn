"""核对 37 的编号、C++ 断言和本次 LogicHarness 实测日志。"""
import argparse
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DESIGN = ROOT / "Docs/JiangAn-玩法与剧情扩展-20261226"
REPORT = Path(__file__).with_name("用例覆盖矩阵.md")
PHASE = {
    **dict.fromkeys(("REC", "ERR", "STL", "REP", "ECO", "VIT"), "R2"),
    "SAV": "R1", "ITM": "R3", "AST": "R3", "HOM": "R3",
    "ACT": "R4", "REL": "R4", "STR": "R4",
}


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def build(log):
    spec = (DESIGN / "37-测试用例.md").read_text(encoding="utf-8")
    cases = re.findall(r"^\| (T-[A-Z]+-\d{3}) \| ([^|\n]+) \|", spec, re.M)
    ids = {case for case, _ in cases}
    require(len(cases) == len(ids) == 105, "37 的用例总数或唯一性不符")
    check = (DESIGN / "36-验收清单.md").read_text(encoding="utf-8")
    r1 = re.findall(r"^\| R1-(\d+) \|", check, re.M)
    require(sorted(map(int, r1)) == list(range(1, 42)), "36 的 R1 编号不完整")
    r2 = re.findall(r"^\| R2-(\d+) \|", check, re.M)
    require(sorted(map(int, r2)) == list(range(1, 23)), "36 的 R2 编号不完整")
    r3 = re.findall(r"^\| R3-(\d+) \|", check, re.M)
    require(sorted(map(int, r3)) == list(range(1, 18)), "36 的 R3 编号不完整")
    evidence = {}
    for source in sorted((ROOT / "Tools/LogicHarness").glob("test_*.cpp")):
        for line, code in enumerate(source.read_text(encoding="utf-8").splitlines(), 1):
            match = re.search(r'\bCASE\("(T-[A-Z]+-\d{3})",', code)
            if match:
                key = match[1]
                require(key in ids, f"{source.name}:{line} 未登记的编号 {key}")
                evidence.setdefault(key, []).append((source.name, line))

    passed = re.findall(rb"^PASS (T-[A-Z]+-\d{3})\r?$", log, re.M)
    actual = {case.decode("ascii") for case in passed}
    require(log.rstrip().endswith(b"=== ALL PASS ==="), "未取得完整成功日志")
    require(len(actual) == len(passed), "日志含重复编号")
    require(actual == set(evidence), f"断言与实测编号不一致 {sorted(actual ^ set(evidence))}")
    legacy = {key for key, refs in evidence.items() if all(f == "test_legacy.cpp" for f, _ in refs)}
    core = actual - legacy
    require({f"T-SAV-{n:03}" for n in range(1, 16)} <= core, "缺少存档验收")
    require({f"T-VIT-{n:03}" for n in range(1, 10)} <= core, "缺少状态验收")
    require({case for case in ids if PHASE[case.split("-")[1]] == "R2"} <= actual, "缺少 R2 回归")
    cases_r3 = {case for case in ids if PHASE[case.split("-")[1]] == "R3"}
    require(len(cases_r3) == 23 and cases_r3 <= core, "缺少 R3 商品、资产或家居的实测编号")
    lines = [
        "# 用例覆盖矩阵",
        "",
        "按 37 的编号去重统计。批次沿用设计文档。原型通过只证明旧版行为，新核心层能提前验证部分后续批次的数据条件。",
        "",
        f"共 {len(ids)} 条。新代码通过 {len(core)} 条，仅旧原型通过 {len(legacy)} 条，"
        f"未完整覆盖 {len(ids - actual)} 条。未执行项不计入通过。",
        "",
        "原型用例按 37 第一至五节单列。正式经济交易见 [R2 验收](R2-验收.md)。"
        "商品、资产与家居的同档联调见 [R3 验收](R3-验收.md)。T-ACT-002、004 及 T-REL-004 需先核定数据来源。",
        "",
        "| 编号 | 批次 | 核对目标 | 原型 | 新代码 | 断言位置 |",
        "|---|---|---|---|---|---|",
    ]
    for case, name in cases:
        refs = evidence.get(case, [])
        old = "通过" if any(f == "test_legacy.cpp" for f, _ in refs) else "—"
        new = "通过" if case in core else "未覆盖"
        locations = "、".join(f"[{f}:{n}](../LogicHarness/{f}#L{n})" for f, n in refs)
        phase = PHASE[case.split("-")[1]]
        lines.append(f"| {case} | {phase} | {name} | {old} | {new} | {locations or '—'} |")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="本次 ./build.sh 完整标准输出")
    parser.add_argument("--write", action="store_true", help="显式更新报告，默认只核对")
    args = parser.parse_args()
    result = build(args.log.read_bytes())
    if args.write:
        REPORT.write_bytes(result.encode("utf-8"))
    require(REPORT.read_text(encoding="utf-8") == result, "报告有差异，请核对后用 --write 更新")
    print(result.splitlines()[4])


if __name__ == "__main__":
    main()
