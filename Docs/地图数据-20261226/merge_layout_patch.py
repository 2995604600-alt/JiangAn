#!/usr/bin/env python3
"""合并地图布局补丁并做校验。

用法：
    python3 merge_layout_patch.py

输入：
    ArtPreviews/MapDesign/地图摆放数据.json
    Docs/地图数据-20261226/地图摆放数据-布局修订补丁-20261226.json
输出：
    地图摆放数据-修订后完整版-20261226.json
    地图摆放数据-校验报告-20261226.json
"""

import json
import os
import copy

HERE = os.path.dirname(os.path.abspath(__file__))
BASE = os.path.join(HERE, "../../ArtPreviews/MapDesign/地图摆放数据.json")
PATCH = os.path.join(HERE, "地图摆放数据-布局修订补丁-20261226.json")
OUT_JSON = os.path.join(HERE, "地图摆放数据-修订后完整版-20261226.json")
OUT_REPORT = os.path.join(HERE, "地图摆放数据-校验报告-20261226.json")

S1_BAND_AREA = 12_420_000  # 对岸 S1 建筑带：900 深 × 13800 宽
S1_CAP = 35.0


def resolve(data, coll):
    """把 'far.buildings' 这种路径解析成实际列表。"""
    if coll == "buildings":
        return data["buildings"]
    if coll == "far.buildings":
        return data["far"]["buildings"]
    if coll == "far.stalls":
        return data["far"]["stalls"]
    if coll == "far.stops":
        return data["far"]["stops"]
    if coll in ("props", "showroom"):
        return data.setdefault(coll, [])
    raise KeyError(f"未知集合：{coll}")


def apply_set(data, ops, report):
    for op in ops:
        seq = resolve(data, op["coll"])
        target = next((x for x in seq if x["id"] == op["id"]), None)
        if target is None:
            report["errors"].append(f"set 找不到目标：{op['coll']}/{op['id']}")
            continue
        for k, v in op["fields"].items():
            target[k] = v
        report["applied_set"].append(f"{op['coll']}/{op['id']}")


def apply_add(data, ops, report):
    for op in ops:
        seq = resolve(data, op["coll"])
        if any(x["id"] == op["id"] for x in seq):
            report["errors"].append(f"add 重复 id：{op['coll']}/{op['id']}")
            continue
        seq.append({k: v for k, v in op.items() if k != "coll"})
        report["applied_add"].append(f"{op['coll']}/{op['id']}")


def rect(b):
    return (b["x0"], b["x1"], b["y0"], b["y1"])


def overlap(a, b):
    ax0, ax1, ay0, ay1 = rect(a)
    bx0, bx1, by0, by1 = rect(b)
    w = min(ax1, bx1) - max(ax0, bx0)
    h = min(ay1, by1) - max(ay0, by0)
    return (w > 0 and h > 0), w, h


def gap(a, b):
    """两个矩形的净距（不相交时为最近边距，相交时为负）。"""
    ax0, ax1, ay0, ay1 = rect(a)
    bx0, bx1, by0, by1 = rect(b)
    dx = max(bx0 - ax1, ax0 - bx1)
    dy = max(by0 - ay1, ay0 - by1)
    if dx > 0 and dy > 0:
        return (dx * dx + dy * dy) ** 0.5
    return max(dx, dy)


def check_overlaps(buildings, label, report):
    for i in range(len(buildings)):
        for j in range(i + 1, len(buildings)):
            a, b = buildings[i], buildings[j]
            hit, w, h = overlap(a, b)
            if hit:
                report["errors"].append(
                    f"{label} 重叠：{a['id']} × {b['id']}（{w}×{h} cm）"
                )


def check_density(data, report):
    # 口径：S1 建筑带，小型设施（占地 < 100,000 cm²）不计入建筑占地。
    def counted(b):
        area = (b["x1"] - b["x0"]) * (b["y1"] - b["y0"])
        return b["y0"] >= -13900 and b["y1"] <= -13000 and area >= 100_000

    s1 = [b for b in data["far"]["buildings"] if counted(b)]
    footprint = sum((b["x1"] - b["x0"]) * (b["y1"] - b["y0"]) for b in s1)
    ratio = footprint / S1_BAND_AREA * 100
    report["density"] = {
        "band": "S1-build",
        "buildings": [b["id"] for b in s1],
        "footprint": footprint,
        "bandArea": S1_BAND_AREA,
        "ratio": round(ratio, 2),
        "cap": S1_CAP,
        "ok": ratio <= S1_CAP,
    }
    if ratio > S1_CAP:
        report["errors"].append(f"S1 密度 {ratio:.2f}% 超过上限 {S1_CAP}%")


def check_clearance(data, report):
    """T1 建筑与崖带吊脚楼、相邻建筑的净距。"""
    t1 = [b for b in data["buildings"] if b.get("tier") == 1]
    cliffs = [b for b in data["buildings"] if b["id"].startswith("H")]
    items = []
    for a in t1:
        for c in cliffs:
            items.append({"pair": f"{a['id']} ↔ {c['id']}", "gap": round(gap(a, c))})
    report["clearance"] = items
    for it in items:
        if it["gap"] < 0:
            report["errors"].append(f"净距为负：{it['pair']}")


def check_vertical(data, report):
    """竖向基准一个都不能变。"""
    want = {"waterZ": -120, "bridgeClearance": 320, "tierRise": 400, "stairAngle": 33.7, "rampSlope": 14.8}
    got = {
        "waterZ": data["meta"]["water"]["z"],
        "tierRise": data["tiers"][1]["z"] - data["tiers"][0]["z"],
        "rampSlope": data["ramps"][0]["slope"],
    }
    ok = got["waterZ"] == want["waterZ"] and got["tierRise"] == want["tierRise"] and abs(got["rampSlope"] - want["rampSlope"]) < 0.01
    report["vertical"] = {"expected": want, "got": got, "ok": ok}
    if not ok:
        report["errors"].append("竖向基准被改动")


def check_assets(data, patch, report):
    """资产清点：只数模型引用，不数摆放实例。"""
    assets = set()
    for coll in ("props", "showroom"):
        for x in data.get(coll, []):
            assets.add(x.get("asset"))
    report["assets"] = {
        "distinctModelsReferenced": sorted(a for a in assets if a),
        "count": len([a for a in assets if a]),
        "budgetNewModels": patch["patch"]["assetBudget"]["newModelFiles"],
        "ok": patch["patch"]["assetBudget"]["newModelFiles"] == 0,
    }


def main():
    base = json.load(open(BASE, encoding="utf-8"))
    patch = json.load(open(PATCH, encoding="utf-8"))

    data = copy.deepcopy(base)
    report = {"errors": [], "applied_set": [], "applied_add": []}

    apply_set(data, patch["ops"]["set"], report)
    apply_add(data, patch["ops"]["add"], report)

    check_overlaps(data["buildings"], "北岸", report)
    check_overlaps(data["far"]["buildings"], "对岸", report)
    check_density(data, report)
    check_clearance(data, report)
    check_vertical(data, report)
    check_assets(data, patch, report)

    with open(OUT_JSON, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent=1)
    with open(OUT_REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)

    print(f"set 应用 {len(report['applied_set'])} 条，add 应用 {len(report['applied_add'])} 条")
    print(f"密度 S1：{report['density']['ratio']}% / 上限 {S1_CAP}%  → {'通过' if report['density']['ok'] else '超标'}")
    print(f"资产引用 {report['assets']['count']} 个模型，新增模型 {report['assets']['budgetNewModels']}")
    print(f"竖向基准：{'未改动' if report['vertical']['ok'] else '被改动'}")
    print(f"错误 {len(report['errors'])} 条")
    for e in report["errors"]:
        print("  ✗", e)


if __name__ == "__main__":
    main()
