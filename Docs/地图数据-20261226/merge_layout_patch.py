#!/usr/bin/env python3
"""合并地图布局补丁并做校验（M9 修订版）。

用法：
    python3 merge_layout_patch.py                 合并并写出两份产物（只在副本里运行）
    python3 merge_layout_patch.py --check-only    只读复验，不创建也不替换任何产物
    python3 merge_layout_patch.py --strict        把第三节的四组现存布局冲突纳入阻断
    python3 merge_layout_patch.py --check-only --strict

输入（相对脚本所在目录，保留原有约定）：
    ../../ArtPreviews/MapDesign/地图摆放数据.json
    地图摆放数据-布局修订补丁-20261226.json
可选只读输入：
    ../../ArtPreviews/模型清单.json（缺失或 rows 为空时，资产库相关项标未验证）
输出：
    地图摆放数据-修订后完整版-20261226.json
    地图摆放数据-校验报告-20261226.json

退出码：
    0  该次启用的检查无错误
    1  补丁或校验发现错误（严格模式下含四组现存布局冲突）
    2  用法、读取、JSON 解析或写入异常（含未预期的内部异常）

错误行格式：[编号] 集合=… 编号=… 字段=… 期望=… 实际=…：说明
警告、风险与未验证项单独汇总；默认模式也会展示风险与未验证项，
默认模式返回 0 不代表地图整体验收通过。
"""

import argparse
import copy
import hashlib
import json
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
BASE = os.path.join(HERE, "../../ArtPreviews/MapDesign/地图摆放数据.json")
PATCH = os.path.join(HERE, "地图摆放数据-布局修订补丁-20261226.json")
OUT_JSON = os.path.join(HERE, "地图摆放数据-修订后完整版-20261226.json")
OUT_REPORT = os.path.join(HERE, "地图摆放数据-校验报告-20261226.json")
MODEL_LIST = os.path.join(HERE, "../../ArtPreviews/模型清单.json")

S1_BAND_AREA = 12_420_000  # 对岸 S1 建筑带：900 深 × 13800 宽
S1_CAP = 35.0
S1_BAND_Y = (-13900, -13000)
S1_MIN_AREA = 100_000

EXPECT_VERTICAL = {
    "waterZ": -120,
    "bridgeClearance": 320,
    "tierRise": 400,
    "stairAngle": 33.7,
    "rampSlope": 14.8,
}

D1_MIN = 500
D1_HARD_MIN = 400
D2_MIN = 400
D3_MIN_X_OVERLAP = 200
D3_MIN_HEIGHT_DIFF = 100
D7_WINDOW = 2000
D7_CAP = 4
D8_MIN = 120

SUPPORTED_COLLECTIONS = (
    "buildings", "stops", "props", "showroom", "stalls",
    "far.buildings", "far.stalls", "far.stops",
)
CREATABLE_COLLECTIONS = ("props", "showroom")
RECT_COLLECTIONS = ("buildings", "far.buildings", "far.stalls", "stalls")
POINT_OR_RECT_COLLECTIONS = ("props", "showroom")

NORTH_SITE_COLLECTIONS = (
    "plazas", "trikeBays", "vanBays", "extraCrossings", "crossBays",
    "crossCrossings", "cliffWalks", "park", "pier", "cable", "deck",
    "angler", "bikeBay",
)
FAR_SITE_COLLECTIONS = (
    "green", "plazas", "crossings", "trikeBays", "vanBays", "pier",
    "deck", "lane", "street", "cliffDeck", "cableStation", "bikeBay",
)
D7_OFFSETS = (0, -1, 1, -D7_WINDOW, -D7_WINDOW + 1, -D7_WINDOW + 0.5, -0.5)


class LoadError(Exception):
    """读取或解析输入失败。"""


class Report:
    """错误、警告、风险与未验证项分开汇总。"""

    def __init__(self):
        self.errors = []
        self.error_details = []
        self.warnings = []
        self.warning_details = []
        self.risks = []
        self.unverified = []
        self.applied_set = []
        self.applied_add = []
        self.diag = {}

    @staticmethod
    def line(code, coll, ident, path, expected, actual, message):
        return "[%s] 集合=%s 编号=%s 字段=%s 期望=%s 实际=%s：%s" % (
            code, coll, ident if ident else "-", path if path else "-",
            expected, actual, message)

    def error(self, code, coll, ident, path, expected, actual, message):
        self.errors.append(self.line(code, coll, ident, path, expected, actual, message))
        self.error_details.append({
            "code": code, "coll": coll, "id": ident, "path": path,
            "expected": expected, "actual": actual, "message": message,
        })

    def warn(self, code, coll, ident, path, expected, actual, message):
        self.warnings.append(self.line(code, coll, ident, path, expected, actual, message))
        self.warning_details.append({
            "code": code, "coll": coll, "id": ident, "path": path,
            "expected": expected, "actual": actual, "message": message,
        })

    def risk(self, group, code, title, items, basis, status="待核定"):
        self.risks.append({
            "group": group, "code": code, "title": title, "items": items,
            "basis": basis, "status": status, "blocking": True,
        })

    def unverified_item(self, text):
        if text not in self.unverified:
            self.unverified.append(text)


def is_num(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest().upper()


def load_json(path, label):
    try:
        with open(path, encoding="utf-8") as handle:
            return json.load(handle)
    except FileNotFoundError:
        raise LoadError("找不到输入文件：" + label)
    except json.JSONDecodeError as exc:
        raise LoadError("JSON 解析失败：" + label + " 第 %d 行第 %d 列：%s" % (exc.lineno, exc.colno, exc.msg))
    except UnicodeDecodeError as exc:
        raise LoadError("编码错误：" + label + "：" + str(exc))
    except OSError as exc:
        raise LoadError("读取失败：" + label + "：" + str(exc))


def resolve(data, coll, create=False):
    """把 "far.buildings" 这种路径解析成实际列表；未知或缺失返回 None。"""
    if coll not in SUPPORTED_COLLECTIONS:
        return None
    if not coll.startswith("far."):
        seq = data.get(coll)
        if isinstance(seq, list):
            return seq
        if create and coll in CREATABLE_COLLECTIONS:
            data.setdefault(coll, [])
            return data[coll]
        return None
    far = data.get("far")
    if not isinstance(far, dict):
        return None
    seq = far.get(coll.split(".", 1)[1])
    return seq if isinstance(seq, list) else None


def geo_items(seq):
    """只保留带 id 和完整矩形的条目，缺字段的条目已在字段校验里报错。"""
    out = []
    for item in seq or []:
        if not isinstance(item, dict):
            continue
        ident = item.get("id")
        if not isinstance(ident, str) or not ident:
            continue
        if all(is_num(item.get(k)) for k in ("x0", "x1", "y0", "y1")):
            out.append(item)
    return out


def rect(b):
    return (b["x0"], b["x1"], b["y0"], b["y1"])


def overlap(a, b):
    ax0, ax1, ay0, ay1 = rect(a)
    bx0, bx1, by0, by1 = rect(b)
    w = min(ax1, bx1) - max(ax0, bx0)
    h = min(ay1, by1) - max(ay0, by0)
    return (w > 0 and h > 0), w, h


def gap(a, b):
    """两个矩形的净距（沿用原脚本口径：分离时为欧氏距离，否则取较大分离量）。"""
    ax0, ax1, ay0, ay1 = rect(a)
    bx0, bx1, by0, by1 = rect(b)
    dx = max(bx0 - ax1, ax0 - bx1)
    dy = max(by0 - ay1, ay0 - by1)
    if dx > 0 and dy > 0:
        return (dx * dx + dy * dy) ** 0.5
    return max(dx, dy)


def measure(a, b):
    """按矩形边界计算关系：欧氏净距与相交深度分开，触边单列。"""
    ax0, ax1, ay0, ay1 = rect(a)
    bx0, bx1, by0, by1 = rect(b)
    dx = max(bx0 - ax1, ax0 - bx1)
    dy = max(by0 - ay1, ay0 - by1)
    w = min(ax1, bx1) - max(ax0, bx0)
    h = min(ay1, by1) - max(ay0, by0)
    if w > 0 and h > 0:
        return {"relation": "正面积相交", "gap": 0.0, "overlapW": w, "overlapH": h, "dx": dx, "dy": dy}
    if w >= 0 and h >= 0:
        return {"relation": "仅触边", "gap": 0.0, "overlapW": max(w, 0), "overlapH": max(h, 0), "dx": dx, "dy": dy}
    if dx > 0 and dy > 0:
        value = (dx * dx + dy * dy) ** 0.5
    else:
        value = max(dx, dy)
    return {"relation": "分离", "gap": value, "overlapW": 0, "overlapH": 0, "dx": dx, "dy": dy}


def side_of(r, north_map, far_map):
    for name, bounds in (("north", north_map), ("far", far_map)):
        if is_num(bounds.get("y0")) and is_num(bounds.get("y1")):
            if r["y0"] >= bounds["y0"] and r["y1"] <= bounds["y1"]:
                return name
    return None


def is_cliff(b):
    return b.get("kind") == "吊脚楼"


def is_platform(b):
    return b.get("band") == -1 and not is_cliff(b)


def is_pavilion(b):
    return "亭" in (b.get("name") or "")


def split_pair(text):
    if not isinstance(text, str):
        return None
    for sep in ("↔", "–", " - ", "-"):
        if sep in text:
            parts = [p.strip() for p in text.split(sep)]
            if len(parts) == 2 and parts[0] and parts[1]:
                return parts[0], parts[1]
    return None


def run_axis(text):
    value = text or ""
    if "东" in value or "西" in value:
        return "x"
    if "北" in value or "南" in value:
        return "y"
    return None


def d3_exception(cliff, band, data):
    """初版 D3 贴靠例外：净距必须为 0、x 向重叠 ≥200、高出屋檐 ≥100、上层出入口在上一台地。"""
    m = measure(cliff, band)
    if m["relation"] != "仅触边":
        return {"ok": False, "reason": "关系为%s，不是净距 0 的贴靠" % m["relation"]}
    x_overlap = min(cliff["x1"], band["x1"]) - max(cliff["x0"], band["x0"])
    if x_overlap < D3_MIN_X_OVERLAP:
        return {"ok": False, "reason": "x 向重叠 %s 小于 %s" % (x_overlap, D3_MIN_X_OVERLAP)}
    hc, hb = cliff.get("h"), band.get("h")
    if not (is_num(hc) and is_num(hb)):
        return {"ok": False, "reason": "缺少高度字段，无法核对高出屋檐"}
    height_diff = hc - hb
    if height_diff < D3_MIN_HEIGHT_DIFF:
        return {"ok": False, "reason": "高出屋檐 %s 小于 %s" % (height_diff, D3_MIN_HEIGHT_DIFF)}
    face = str(cliff.get("face") or "")
    floors = str(cliff.get("floors") or "")
    if "上层" not in face and "上层" not in floors:
        return {"ok": False, "reason": "吊脚楼条目没有上层出入口证据"}
    evidence = {"attach": cliff.get("attach"), "face": face, "floors": floors}
    ruleb = ((data.get("checks") or {}).get("ruleB"))
    if isinstance(ruleb, dict):
        evidence["ruleB"] = ruleb
    return {"ok": True, "xOverlap": x_overlap, "heightDiff": height_diff, "evidence": evidence}


def validate_patch(patch, report):
    """ops 结构、字段与集合名；未知集合给可读错误而不是抛异常。"""
    if not isinstance(patch, dict):
        report.error("E-PATCH-STRUCT", "patch", "-", "patch", "对象", type(patch).__name__, "补丁顶层不是对象")
        return
    ops = patch.get("ops")
    if not isinstance(ops, dict):
        report.error("E-PATCH-STRUCT", "ops", "-", "ops", "对象", type(ops).__name__, "补丁缺少 ops 对象")
        return
    for key in ("set", "add", "del"):
        if key not in ops:
            report.error("E-PATCH-STRUCT", "ops", "-", "ops." + key, "列表", "缺失", "ops 缺少 " + key)
        elif not isinstance(ops[key], list):
            report.error("E-PATCH-STRUCT", "ops", "-", "ops." + key, "列表", type(ops[key]).__name__, "ops." + key + " 不是列表")
    del_ops = ops.get("del")
    if isinstance(del_ops, list) and del_ops:
        report.error("E-DEL-NONEMPTY", "ops.del", "-", "ops.del", "[]", "%d 条" % len(del_ops),
                     "ops.del 非空；本工具不定义删除语义，拒绝执行并阻断")
    for kind in ("set", "add"):
        seq = ops.get(kind)
        if not isinstance(seq, list):
            continue
        for index, op in enumerate(seq):
            path = "ops.%s[%d]" % (kind, index)
            if not isinstance(op, dict):
                report.error("E-PATCH-STRUCT", "ops." + kind, "-", path, "对象", type(op).__name__, "操作不是对象")
                continue
            coll = op.get("coll")
            ident = op.get("id")
            ident_text = ident if isinstance(ident, str) else "-"
            if not isinstance(coll, str) or not coll:
                report.error("E-PATCH-STRUCT", "ops." + kind, ident_text, path + ".coll", "非空字符串", repr(coll), "操作缺少 coll")
            elif coll not in SUPPORTED_COLLECTIONS:
                report.error("E-UNKNOWN-COLL", coll, ident_text, path + ".coll",
                             "支持列表 " + "/".join(SUPPORTED_COLLECTIONS), coll, "未知集合")
            if not isinstance(ident, str) or not ident:
                report.error("E-PATCH-STRUCT", "ops." + kind, "-", path + ".id", "非空字符串", repr(ident), "操作缺少 id")
            if kind == "set" and not isinstance(op.get("fields"), dict):
                report.error("E-PATCH-STRUCT", "ops.set", ident_text, path + ".fields", "对象",
                             type(op.get("fields")).__name__, "set 操作缺少 fields 对象")


def apply_set(data, ops, report):
    for index, op in enumerate(ops or []):
        path = "ops.set[%d]" % index
        if not isinstance(op, dict):
            continue
        coll = op.get("coll")
        ident = op.get("id")
        fields = op.get("fields")
        if coll not in SUPPORTED_COLLECTIONS or not isinstance(ident, str) or not ident or not isinstance(fields, dict):
            continue
        seq = resolve(data, coll)
        if seq is None:
            report.error("E-COLL-MISSING", coll, ident, path, "原图中存在该集合", "缺失", "集合在原图中不存在")
            continue
        target = next((x for x in seq if isinstance(x, dict) and x.get("id") == ident), None)
        if target is None:
            report.error("E-SET-TARGET", coll, ident, path, "集合内存在该编号", "未找到", "set 找不到目标")
            continue
        for key, value in fields.items():
            target[key] = value
        report.applied_set.append("%s/%s" % (coll, ident))


def apply_add(data, ops, report):
    for index, op in enumerate(ops or []):
        path = "ops.add[%d]" % index
        if not isinstance(op, dict):
            continue
        coll = op.get("coll")
        ident = op.get("id")
        if coll not in SUPPORTED_COLLECTIONS or not isinstance(ident, str) or not ident:
            continue
        seq = resolve(data, coll, create=True)
        if seq is None:
            report.error("E-COLL-MISSING", coll, ident, path, "原图中存在该集合", "缺失", "集合在原图中不存在")
            continue
        if any(isinstance(x, dict) and x.get("id") == ident for x in seq):
            report.error("E-ADD-DUP", coll, ident, path, "编号唯一", "已存在", "add 重复编号")
            continue
        seq.append({k: v for k, v in op.items() if k != "coll"})
        report.applied_add.append("%s/%s" % (coll, ident))


def validate_items(data, report):
    """几何检查需要的字段；站点字段完整性另由站点检查按风险处理。"""
    for coll in SUPPORTED_COLLECTIONS:
        seq = resolve(data, coll)
        if seq is None:
            continue
        for index, item in enumerate(seq):
            path = "%s[%d]" % (coll, index)
            if not isinstance(item, dict):
                report.error("E-ITEM-TYPE", coll, "-", path, "对象", type(item).__name__, "集合条目不是对象")
                continue
            ident = item.get("id")
            if not isinstance(ident, str) or not ident:
                report.error("E-ITEM-FIELD", coll, "-", path + ".id", "非空字符串", repr(ident), "条目缺少 id")
                continue
            if coll in RECT_COLLECTIONS:
                missing = [k for k in ("x0", "x1", "y0", "y1") if not is_num(item.get(k))]
                if missing:
                    report.error("E-ITEM-FIELD", coll, ident, "%s/%s" % (coll, ident),
                                 "x0/x1/y0/y1 均为数值", "缺 " + "/".join(missing), "几何检查所需字段缺失")
            elif coll in POINT_OR_RECT_COLLECTIONS:
                has_point = is_num(item.get("x")) and is_num(item.get("y"))
                has_rect = all(is_num(item.get(k)) for k in ("x0", "x1", "y0", "y1"))
                if not (has_point or has_rect):
                    report.error("E-ITEM-FIELD", coll, ident, "%s/%s" % (coll, ident),
                                 "点(x,y) 或矩形(x0,x1,y0,y1)", "两者都缺", "摆放条目缺少坐标")


def check_overlaps(data, report):
    for coll, label in (("buildings", "北岸"), ("far.buildings", "对岸")):
        items = geo_items(resolve(data, coll) or [])
        for i in range(len(items)):
            for j in range(i + 1, len(items)):
                a, b = items[i], items[j]
                hit, w, h = overlap(a, b)
                if hit:
                    report.error("E-OVERLAP", coll, "%s × %s" % (a["id"], b["id"]),
                                 "%s/%s × %s/%s" % (coll, a["id"], coll, b["id"]),
                                 "无正面积重叠", "%s×%s cm" % (w, h), label + "建筑矩形重叠")


def check_density(data, report):
    """v3 按可建带统计。v2 的面积阈值保留给历史回归。"""
    fixed = (data.get("meta") or {}).get("version") == "v3"
    in_band = [b for b in geo_items(resolve(data, "far.buildings") or [])
               if b["y0"] >= S1_BAND_Y[0] and b["y1"] <= S1_BAND_Y[1]]
    counted, excluded = [], []
    for b in in_band:
        area = (b["x1"] - b["x0"]) * (b["y1"] - b["y0"])
        # v3 仅排除广场管理亭，未知小建筑不能靠面积阈值逃过密度检查。
        include = (b["id"], b.get("band")) != ("D07", "plaza") if fixed else area >= S1_MIN_AREA
        if include:
            counted.append(b)
        else:
            excluded.append({"id": b["id"], "name": b.get("name"), "kind": b.get("kind"),
                             "band": b.get("band"), "area": area})
    footprint = sum((b["x1"] - b["x0"]) * (b["y1"] - b["y0"]) for b in counted)
    ratio = footprint / S1_BAND_AREA * 100
    if ratio > S1_CAP:
        report.error("E-DENSITY", "far.buildings", "S1-build", "density.ratio", "<= %s" % S1_CAP,
                     round(ratio, 2), "S1 密度超过上限")
    return {
        "band": "S1-build",
        "buildings": [b["id"] for b in counted],
        "footprint": footprint,
        "bandArea": S1_BAND_AREA,
        "ratio": round(ratio, 2),
        "cap": S1_CAP,
        "ok": ratio <= S1_CAP,
        "excluded": excluded,
        "basis": "按 S1 建筑带统计，仅排除广场管理亭 D07" if fixed else "面积阈值：占地 < %d cm² 不计入（沿用原脚本硬条件）；初版 D4 写的是站亭不计入，数据没有权威身份字段，排除名单待核定" % S1_MIN_AREA,
        "status": "v3 建筑带" if fixed else "口径待核",
    }


def check_clearance(data, patch, report):
    """原有 16 对 + verify.clearance 声明的 4 对；D1/D2/D3 适用性另列。"""
    north = geo_items(resolve(data, "buildings") or [])
    t1 = [b for b in north if b.get("tier") == 1]
    cliffs = [b for b in north if str(b.get("id", "")).startswith("H")]
    items = []
    for a in t1:
        for c in cliffs:
            items.append({"pair": "%s ↔ %s" % (a["id"], c["id"]), "gap": round(gap(a, c))})
    for it in items:
        if it["gap"] < 0:
            report.error("E-CLEAR-NEG", "buildings", it["pair"], "clearance", ">= 0", it["gap"], "净距为负")

    index = {}
    for coll in ("buildings", "far.buildings"):
        for b in geo_items(resolve(data, coll) or []):
            index.setdefault(b["id"], []).append((coll, b))
    declared = ((patch.get("verify") or {}).get("clearance")) or []
    rows = []
    if not isinstance(declared, list):
        report.error("E-PATCH-STRUCT", "verify.clearance", "-", "verify.clearance", "列表",
                     type(declared).__name__, "声明的净距不是列表")
        declared = []
    for index_no, entry in enumerate(declared):
        path = "verify.clearance[%d]" % index_no
        if not isinstance(entry, dict):
            report.error("E-PATCH-STRUCT", "verify.clearance", "-", path, "对象",
                         type(entry).__name__, "声明项不是对象")
            continue
        pair = entry.get("pair")
        ids = split_pair(pair)
        if not ids:
            report.error("E-PATCH-STRUCT", "verify.clearance", pair, path + ".pair", "形如 A ↔ B", pair,
                         "声明的净距对无法解析")
            continue
        found = []
        for ident in ids:
            hits = index.get(ident, [])
            if not hits:
                report.error("E-CLEAR-REF", "verify.clearance", pair, path + ".pair",
                             "buildings 或 far.buildings 中存在 %s" % ident, "未找到", "声明引用了不存在的编号")
            elif len(hits) > 1:
                report.error("E-CLEAR-REF", "verify.clearance", pair, path + ".pair", "编号唯一",
                             "出现在 " + "/".join(h[0] for h in hits), "声明引用的编号在多个集合中出现")
            else:
                found.append(hits[0])
        if len(found) != 2:
            continue
        (coll_a, a), (coll_b, b) = found
        m = measure(a, b)
        declared_gap = entry.get("gap")
        row = {
            "pair": pair, "collA": coll_a, "collB": coll_b, "relation": m["relation"],
            "declared": declared_gap, "computed": round(m["gap"], 4),
            "overlap": [m["overlapW"], m["overlapH"]], "okField": entry.get("ok"),
            "note": entry.get("note"),
        }
        row["rule"] = classify_pair(coll_a, a, coll_b, b)
        rows.append(row)
        if not is_num(declared_gap) or abs(float(declared_gap) - m["gap"]) > 0.5:
            report.error("E-CLEAR-DECL", "verify.clearance", pair, path + ".gap", declared_gap,
                         round(m["gap"], 4), "声明净距与按矩形边界计算的结果不一致（关系：%s）" % m["relation"])
    report.diag["declaredClearance"] = rows
    return items


def classify_pair(coll_a, a, coll_b, b):
    if is_cliff(a) != is_cliff(b):
        return {"rule": "D2", "threshold": D2_MIN, "note": "建筑带或平台 vs 崖带"}
    if is_platform(a) and is_platform(b):
        return {"rule": "D2", "threshold": D2_MIN, "note": "平台 vs 平台"}
    if coll_a == coll_b and a.get("band") == b.get("band"):
        return {"rule": "D1", "threshold": D1_MIN, "note": "同带同侧相邻"}
    return {"rule": "待核定", "threshold": None, "note": "初版 D1/D2/D3 未覆盖的组合"}


def check_rule_gaps(data, report):
    """D2 跨带与平台净距（风险①），D1 同带净距只登记。"""
    rows, risk_items, exceptions = [], [], []
    for coll in ("buildings", "far.buildings"):
        items = geo_items(resolve(data, coll) or [])
        for i in range(len(items)):
            for j in range(i + 1, len(items)):
                a, b = items[i], items[j]
                ca, cb = is_cliff(a), is_cliff(b)
                if ca and cb:
                    continue
                if ca != cb:
                    rule, threshold, note = "D2", D2_MIN, "建筑带或平台 vs 崖带"
                elif is_platform(a) and is_platform(b):
                    rule, threshold, note = "D2", D2_MIN, "平台 vs 平台"
                elif a.get("band") == b.get("band"):
                    rule, threshold, note = "D1", D1_MIN, "同带同侧相邻"
                else:
                    continue
                m = measure(a, b)
                row = {
                    "pair": "%s ↔ %s" % (a["id"], b["id"]), "coll": coll, "rule": rule,
                    "threshold": threshold, "note": note, "relation": m["relation"],
                    "gap": round(m["gap"], 4), "overlap": [m["overlapW"], m["overlapH"]],
                    "a": {"id": a["id"], "kind": a.get("kind"), "band": a.get("band"), "h": a.get("h")},
                    "b": {"id": b["id"], "kind": b.get("kind"), "band": b.get("band"), "h": b.get("h")},
                }
                if m["relation"] == "正面积相交":
                    row["status"] = "正面积相交（另有重叠错误）"
                    rows.append(row)
                    continue
                if m["gap"] >= threshold:
                    row["status"] = "符合"
                    rows.append(row)
                    continue
                if ca != cb:
                    cliff, band = (a, b) if ca else (b, a)
                    d3 = d3_exception(cliff, band, data)
                else:
                    d3 = {"ok": False, "reason": "同带或平台之间不适用 D3 贴靠例外"}
                row["d3"] = d3
                if d3.get("ok"):
                    row["status"] = "D3 例外成立（已记录特殊情况）"
                    exceptions.append(row)
                else:
                    row["status"] = "0 净距但未满足 D3 条件" if m["gap"] == 0 else "低于 %s 阈值" % rule
                    if rule == "D2":
                        risk_items.append({
                            "id": row["pair"],
                            "path": "%s/%s × %s/%s" % (coll, a["id"], coll, b["id"]),
                            "expected": ">= %d" % threshold,
                            "actual": round(m["gap"], 4),
                            "detail": row["status"] + "；" + str(d3.get("reason", "")),
                        })
                    else:
                        report.warn("W-D1-GAP", coll, row["pair"], "D1",
                                    ">= %d（硬下限 %d）" % (D1_MIN, D1_HARD_MIN), round(m["gap"], 4),
                                    "同带相邻建筑净距低于 D1 阈值，登记待核定")
                rows.append(row)
    for row in exceptions:
        d3 = row.get("d3") or {}
        report.warn("W-D3-EXCEPTION", row["coll"], row["pair"], "D3",
                    "净距 0、x 向重叠 >= %d、高出屋檐 >= %d、上层出入口在上一台地"
                    % (D3_MIN_X_OVERLAP, D3_MIN_HEIGHT_DIFF),
                    "x 向重叠 %s、高出屋檐 %s" % (d3.get("xOverlap"), d3.get("heightDiff")),
                    "D3 贴靠例外成立，已记录特殊情况，不计入风险①")
    report.diag["ruleGaps"] = {"rows": rows, "exceptions": exceptions}
    if risk_items:
        report.risk("①", "R-D2-GAP", "跨带或平台净距低于初版 D2 的 400", risk_items,
                    "初版 D2：跨带建筑净距（建筑带 vs 崖带、平台 vs 平台）≥ 400；D3 贴靠例外必须同时满足净距 0、x 向重叠 ≥ 200、高出屋檐 ≥ 100、上层出入口在上一台地；22 文档对同一对有不同判断，规则冲突待核定",
                    "待核定")


def check_vertical(data, patch, report):
    """水位、各相邻台地高差、所有适用坡道、桥下净空、各梯坎角度。"""
    want = dict(EXPECT_VERTICAL)
    before = len(report.errors)
    detail = {"water": None, "tierDiffs": [], "farTierDiffs": [], "ramps": [], "stairs": [],
              "bridge": None, "benchmarks": None}
    got = {}

    water = ((data.get("meta") or {}).get("water")) or {}
    water_z = water.get("z")
    detail["water"] = water_z
    got["waterZ"] = water_z
    if water_z != want["waterZ"]:
        report.error("E-VERTICAL", "meta.water", "-", "meta.water.z", want["waterZ"], water_z,
                     "水位与竖向基准不一致")

    def tier_diffs(items, coll):
        out = []
        for i in range(len(items) - 1):
            a, b = items[i], items[i + 1]
            if not (isinstance(a, dict) and isinstance(b, dict) and is_num(a.get("z")) and is_num(b.get("z"))):
                report.error("E-VERTICAL", coll, "-", "%s[%d].z" % (coll, i), "数值",
                             a.get("z") if isinstance(a, dict) else a, "台地缺少 z 字段")
                continue
            rise = b["z"] - a["z"]
            out.append({"from": a.get("id"), "to": b.get("id"), "rise": rise})
            if rise != want["tierRise"]:
                report.error("E-VERTICAL", coll, "%s→%s" % (a.get("id"), b.get("id")),
                             "%s[%d].z - %s[%d].z" % (coll, i + 1, coll, i), want["tierRise"], rise,
                             "相邻台地高差与竖向基准不一致")
        return out

    detail["tierDiffs"] = tier_diffs(data.get("tiers") or [], "tiers")
    detail["farTierDiffs"] = tier_diffs(((data.get("far") or {}).get("tiers")) or [], "far.tiers")
    got["tierRise"] = detail["tierDiffs"][0]["rise"] if detail["tierDiffs"] else None

    bridge_main = ((data.get("bridge") or {}).get("main")) or {}
    clearance = bridge_main.get("clearance")
    detail["bridge"] = clearance
    got["bridgeClearance"] = clearance
    if clearance != want["bridgeClearance"]:
        report.error("E-VERTICAL", "bridge.main", "-", "bridge.main.clearance", want["bridgeClearance"],
                     clearance, "桥下净空与竖向基准不一致")

    ramps = []
    for r in (data.get("ramps") or []):
        if isinstance(r, dict):
            ramps.append(("ramps", r))
    far = data.get("far") or {}
    for key in ("ramp", "rampEast"):
        if isinstance(far.get(key), dict):
            ramps.append(("far." + key, far[key]))
    ramp_rows = []
    for coll, r in ramps:
        rid = r.get("id")
        declared = r.get("slope")
        ex = (r["x1"] - r["x0"]) if is_num(r.get("x0")) and is_num(r.get("x1")) else None
        ey = (r["y1"] - r["y0"]) if is_num(r.get("y0")) and is_num(r.get("y1")) else None
        rise = (r["zHigh"] - r["zLow"]) if is_num(r.get("zHigh")) and is_num(r.get("zLow")) else None
        axis = run_axis(r.get("dir"))
        if axis is None:
            axis = "x" if (ex is not None and ey is not None and ex >= ey) else "y"
            report.warn("W-RAMP-AXIS", coll, rid, "%s/%s.dir" % (coll, rid), "含东/西或南/北",
                        r.get("dir"), "坡道没有方向字段，行程轴按长边判定，口径待核定")
        run = ex if axis == "x" else ey
        computed = (rise / run * 100) if (rise is not None and run) else None
        ramp_rows.append({"id": rid, "coll": coll, "dir": r.get("dir"), "axis": axis, "run": run,
                          "rise": rise, "declared": declared,
                          "computed": round(computed, 4) if computed is not None else None})
        if not is_num(declared) or round(float(declared), 1) != want["rampSlope"]:
            report.error("E-VERTICAL", coll, rid, "%s/%s.slope" % (coll, rid), want["rampSlope"], declared,
                         "坡道声明坡度与竖向基准不一致")
        if computed is None or round(computed, 1) != want["rampSlope"]:
            report.error("E-VERTICAL", coll, rid, "%s/%s 几何坡度" % (coll, rid), want["rampSlope"],
                         round(computed, 1) if computed is not None else None,
                         "按升高与行程算出的坡度与竖向基准不一致")
    detail["ramps"] = ramp_rows
    first_ramps = data.get("ramps") or []
    got["rampSlope"] = first_ramps[0].get("slope") if first_ramps and isinstance(first_ramps[0], dict) else None

    stair_rows = []
    for s in (data.get("stairs") or []):
        if not isinstance(s, dict):
            continue
        sid = s.get("id")
        ex = (s["x1"] - s["x0"]) if is_num(s.get("x0")) and is_num(s.get("x1")) else None
        ey = (s["y1"] - s["y0"]) if is_num(s.get("y0")) and is_num(s.get("y1")) else None
        rise = (s["zB"] - s["zA"]) if is_num(s.get("zA")) and is_num(s.get("zB")) else None
        if ex is None or ey is None or rise is None:
            report.error("E-VERTICAL", "stairs", sid, "stairs/%s" % sid, "x0/x1/y0/y1/zA/zB 均为数值",
                         "字段缺失", "梯坎缺少计算角度所需字段")
            continue
        if ex == ey:
            report.unverified_item("梯坎 %s 的平面两轴尺寸相同，无法判定行程轴，角度未核算" % sid)
            continue
        run, width = (ex, ey) if ex > ey else (ey, ex)
        angle = math.degrees(math.atan2(rise, run))
        stair_rows.append({"id": sid, "rise": rise, "run": run, "width": width,
                           "angle": round(angle, 4), "angleRounded": round(angle, 1)})
        if round(angle, 1) != want["stairAngle"]:
            report.error("E-VERTICAL", "stairs", sid, "stairs/%s 角度（升高 %s / 行程 %s）" % (sid, rise, run),
                         want["stairAngle"], round(angle, 1),
                         "梯坎角度与竖向基准不一致；行程取长边，未用宽度 %s" % width)
    detail["stairs"] = stair_rows
    got["stairAngle"] = stair_rows[0]["angleRounded"] if stair_rows else None

    benchmarks = ((patch.get("verify") or {}).get("verticalBenchmarks"))
    detail["benchmarks"] = benchmarks
    if not isinstance(benchmarks, dict) or not benchmarks:
        report.error("E-VERTICAL-DECL", "verify.verticalBenchmarks", "-", "verify.verticalBenchmarks",
                     "对象", type(benchmarks).__name__, "补丁缺少竖向基准声明")
    else:
        for key, value in want.items():
            if benchmarks.get(key) != value:
                report.error("E-VERTICAL-DECL", "verify.verticalBenchmarks", "-",
                             "verify.verticalBenchmarks." + key, value, benchmarks.get(key),
                             "补丁声明的竖向基准与基准不一致")
        if benchmarks.get("changed") is not False:
            report.error("E-VERTICAL-DECL", "verify.verticalBenchmarks", "-",
                         "verify.verticalBenchmarks.changed", False, benchmarks.get("changed"),
                         "补丁声明竖向基准已变更")

    report.diag["verticalDetail"] = detail
    return {"expected": want, "got": got, "ok": len(report.errors) == before}


def check_assets(data, patch, report):
    """资产清点：资源名、实例数、材质次数与资产库文件数分开；预算超限写入错误。"""
    per = {}
    legacy_names = set()
    for coll in ("props", "showroom", "far.stalls", "far.stops", "stalls"):
        seq = resolve(data, coll) or []
        names, mats = [], []
        for item in seq:
            if not isinstance(item, dict):
                continue
            asset = item.get("asset")
            if isinstance(asset, str) and asset:
                names.append(asset)
            material = item.get("material")
            if isinstance(material, str) and material:
                mats.append(material)
        per[coll] = {"entries": len(seq), "instances": len(names), "distinct": sorted(set(names)),
                     "materialRefs": len(mats), "materials": sorted(set(mats))}
        if coll in ("props", "showroom"):
            legacy_names.update(names)
    full_names = set()
    for coll in per:
        full_names.update(per[coll]["distinct"])

    budget = ((patch.get("patch") or {}).get("assetBudget")) or {}
    budget_rows = {}
    for key in ("newModelFiles", "newSkeletons", "newUVSets"):
        value = budget.get(key)
        budget_rows[key] = value
        if value is None:
            report.error("E-ASSET-BUDGET-MISSING", "patch.assetBudget", "-", "patch.assetBudget." + key,
                         0, "缺失", "资产预算缺少该字段")
        elif value != 0:
            report.error("E-ASSET-BUDGET", "patch.assetBudget", "-", "patch.assetBudget." + key, 0, value,
                         "新增模型、骨骼或 UV 预算必须为 0")

    legacy = {
        "distinctModelsReferenced": sorted(legacy_names),
        "count": len(legacy_names),
        "budgetNewModels": budget.get("newModelFiles"),
        "ok": budget.get("newModelFiles") == 0,
    }

    ops = patch.get("ops") or {}
    adds = [op for op in (ops.get("add") or []) if isinstance(op, dict)]
    sets = [op for op in (ops.get("set") or []) if isinstance(op, dict)]

    def set_has(op, keys):
        fields = op.get("fields")
        return isinstance(fields, dict) and any(k in fields for k in keys)

    measured = {
        "addCount": len(adds),
        "materialSwapCount": sum(1 for op in adds if isinstance(op.get("material"), str) and op.get("material")),
        "coordinateChangedSets": sum(1 for op in sets if set_has(op, ("x0", "x1", "y0", "y1"))),
        "scaleNoteSets": sum(1 for op in sets if op.get("scaleNote")),
        "hostChangedSets": sum(1 for op in sets if set_has(op, ("host",))),
    }
    declared = ((patch.get("verify") or {}).get("assetInventory")) or {}
    pairs = (("newInstantiations", "addCount"), ("materialSwaps", "materialSwapCount"),
             ("translated", "coordinateChangedSets"), ("scaled", "scaleNoteSets"),
             ("hostReassigned", "hostChangedSets"))
    decl_rows = []
    for dkey, mkey in pairs:
        dvalue, mvalue = declared.get(dkey), measured[mkey]
        row = {"declaredKey": dkey, "declared": dvalue, "measuredKey": mkey, "measured": mvalue}
        if dvalue is None:
            row["status"] = "声明缺失"
            report.warn("W-ASSET-DECL", "verify.assetInventory", "-", "verify.assetInventory." + dkey,
                        "数值", "缺失", "补丁未声明该统计，实测为 %s" % mvalue)
        elif dvalue != mvalue:
            row["status"] = "声明与实测不一致"
            report.warn("W-ASSET-DECL", "verify.assetInventory", "-", "verify.assetInventory." + dkey,
                        dvalue, mvalue, "声明与实测不一致；声明范围待核定，实测以 ops 为准")
        else:
            row["status"] = "一致"
        decl_rows.append(row)
    if declared.get("newModelFiles") != budget.get("newModelFiles"):
        report.warn("W-ASSET-DECL", "verify.assetInventory", "-", "verify.assetInventory.newModelFiles",
                    budget.get("newModelFiles"), declared.get("newModelFiles"),
                    "声明的新增模型数与资产预算不一致")

    library = {"name": os.path.basename(MODEL_LIST), "rows": None, "status": "未验证"}
    if os.path.isfile(MODEL_LIST):
        try:
            with open(MODEL_LIST, encoding="utf-8") as handle:
                model_list = json.load(handle)
            rows = model_list.get("rows") if isinstance(model_list, dict) else None
            library["rows"] = len(rows) if isinstance(rows, list) else None
        except (OSError, ValueError) as exc:
            library["status"] = "读取失败：" + str(exc)
    if library["rows"]:
        report.unverified_item("资产清单非空但字段口径未逐条核对：资产名是否存在于资产库仍未验证")
    else:
        report.unverified_item("资产清单为空或缺失：资产名是否存在于资产库、资产库文件数是否与修订前一致未验证")

    has_height = False
    for coll in ("props", "showroom"):
        for item in (resolve(data, coll) or []):
            if isinstance(item, dict) and any(k in item for k in ("h", "height", "zTop", "top")):
                has_height = True
    if not has_height:
        report.unverified_item("摆放数据没有高度字段：verify.sightlines 声明的长椅、路灯、报刊亭高度与视线遮挡未验证")
    report.unverified_item("外部贴图未验证：材质名是否已在资产库、是否涉及新的 UV 集，仓库内无法核对")
    report.unverified_item("网格变换未验证：scaleNote 与占地变化不能证明模型等比缩放，需对照实际网格尺寸与实例变换")

    detail = {
        "perCollection": per,
        "originalScope": {"collections": ["props", "showroom"], "distinct": sorted(legacy_names),
                          "count": len(legacy_names),
                          "instances": per["props"]["instances"] + per["showroom"]["instances"]},
        "fullScope": {"collections": list(per),
                      "distinct": sorted(full_names), "count": len(full_names),
                      "instances": sum(per[c]["instances"] for c in per),
                      "materialRefs": sum(per[c]["materialRefs"] for c in per)},
        "newNames": sorted(full_names - legacy_names),
        "resourceNames": sorted(full_names),
        "instanceCount": sum(per[c]["instances"] for c in per),
        "materialRefCount": sum(per[c]["materialRefs"] for c in per),
        "materialNames": sorted({m for c in per for m in per[c]["materials"]}),
        "libraryFileCount": library["rows"],
        "library": library,
        "budget": budget_rows,
        "measured": measured,
        "declared": declared,
        "declaredVsMeasured": decl_rows,
        "heightFieldsPresent": has_height,
    }
    report.diag["assetsDetail"] = detail
    return legacy


def check_stops(data, base, report):
    """站点必要字段按原图同集合每条都有的字段推导；缺字段列入风险③。"""
    risk_items, rows = [], []
    cross = [c for c in (data.get("crossBays") or [])
             if isinstance(c, dict) and all(is_num(c.get(k)) for k in ("x0", "x1", "y0", "y1"))]
    for coll in ("stops", "far.stops"):
        seq = [x for x in (resolve(data, coll) or []) if isinstance(x, dict)]
        base_dicts = [x for x in (resolve(base, coll) or []) if isinstance(x, dict)]
        if not base_dicts:
            report.unverified_item("%s：原图该集合为空或缺失，无法推导必要字段" % coll)
            required = []
        else:
            required = sorted({k for item in base_dicts for k in item.keys()
                               if all(k in x for x in base_dicts)})
        for item in seq:
            ident = item.get("id")
            missing = [k for k in required if k not in item]
            row = {"coll": coll, "id": ident, "missing": missing, "fields": sorted(item.keys())}
            if missing:
                row["status"] = "缺必要字段"
                risk_items.append({
                    "id": "%s/%s" % (coll, ident), "path": "%s/%s" % (coll, ident),
                    "expected": "具备 " + "/".join(required), "actual": "缺 " + "/".join(missing),
                    "detail": "必要字段按原图同集合每条都有的字段推导",
                })
                if isinstance(item.get("geometry"), str) and not any(
                        isinstance(item.get(k), dict) for k in ("plat", "bay", "ret", "cross")):
                    report.unverified_item("%s/%s：几何只有文字说明（%s），未提供矩形，无法核算占地与重叠"
                                           % (coll, ident, item.get("geometry")))
            else:
                row["status"] = "字段完整"
            rows.append(row)
            for key in ("plat", "bay", "ret", "cross"):
                r = item.get(key)
                if not (isinstance(r, dict) and all(is_num(r.get(k)) for k in ("x0", "x1", "y0", "y1"))):
                    continue
                for c in cross:
                    m = measure(r, c)
                    if m["relation"] == "正面积相交":
                        report.warn("W-STOP-CROSSBAY", coll, "%s/%s" % (ident, key),
                                    "%s/%s.%s × crossBays/%s" % (coll, ident, key, c.get("id")),
                                    "不相交", "%s×%s cm" % (m["overlapW"], m["overlapH"]),
                                    "站台或港湾矩形与玩家车位正面积相交，登记待核定")
    report.diag["stops"] = {"rows": rows, "requiredFields": {
        coll: sorted({k for item in [x for x in (resolve(base, coll) or []) if isinstance(x, dict)]
                      for k in item.keys()
                      if all(k in x for x in [y for y in (resolve(base, coll) or []) if isinstance(y, dict)])})
        for coll in ("stops", "far.stops")}}
    if risk_items:
        report.risk("③", "R-STOP-FIELDS", "站点缺站名或站台、停车港湾等必要字段", risk_items,
                    "必要字段 = 原图同集合每条都有的字段；缺字段的站点无法核算站台、港湾与斑马线",
                    "待核定")


def site_rects(data):
    """收集场地类矩形，并按几何归到北岸或对岸。"""
    north_map = ((data.get("meta") or {}).get("map")) or {}
    far_map = ((data.get("far") or {}).get("map")) or {}
    out, missing = [], []

    def add(coll, items, ident=None):
        if items is None:
            missing.append(coll)
            return
        if isinstance(items, dict):
            items = [items]
        for it in items:
            if isinstance(it, dict) and all(is_num(it.get(k)) for k in ("x0", "x1", "y0", "y1")):
                out.append({"coll": coll, "id": ident or it.get("id") or it.get("name") or "-",
                            "rect": it, "side": side_of(it, north_map, far_map)})

    for coll in NORTH_SITE_COLLECTIONS:
        add(coll, data.get(coll))
    far = data.get("far") or {}
    for coll in FAR_SITE_COLLECTIONS:
        add("far." + coll, far.get(coll))
    fish = far.get("fishing")
    if isinstance(fish, dict):
        for key in ("deck", "pier", "kiosk"):
            add("far.fishing." + key, fish.get(key))
    for coll in ("stops", "far.stops"):
        for st in (resolve(data, coll) or []):
            if not isinstance(st, dict):
                continue
            for key in ("plat", "bay", "ret", "cross"):
                rect_value = st.get(key)
                if isinstance(rect_value, dict):
                    add(coll + "." + key, rect_value, "%s/%s" % (st.get("id"), key))
    return out, missing, north_map, far_map


def check_site_relations(data, report):
    """建筑与场地关系：相交、仅触边、包含分开；只有非包含的正面积相交进入风险②。"""
    sites, missing, north_map, far_map = site_rects(data)
    if missing:
        report.warn("W-SITE-COLL-MISSING", "site", "-", "场地集合", "存在", "缺 " + "/".join(sorted(missing)),
                    "以下场地集合缺失，未纳入建筑与场地关系扫描")
    rows, risk_items, unassigned = [], [], []
    for s in sites:
        if s["side"] is None:
            unassigned.append("%s/%s" % (s["coll"], s["id"]))
    for coll in ("buildings", "far.buildings"):
        for b in geo_items(resolve(data, coll) or []):
            bside = side_of(b, north_map, far_map)
            for s in sites:
                if s["side"] is None or s["side"] != bside:
                    continue
                m = measure(b, s["rect"])
                if m["relation"] == "分离":
                    continue
                contain = False
                if m["relation"] == "正面积相交":
                    r = s["rect"]
                    b_in_r = (b["x0"] >= r["x0"] and b["x1"] <= r["x1"]
                              and b["y0"] >= r["y0"] and b["y1"] <= r["y1"])
                    r_in_b = (r["x0"] >= b["x0"] and r["x1"] <= b["x1"]
                              and r["y0"] >= b["y0"] and r["y1"] <= b["y1"])
                    contain = b_in_r or r_in_b
                row = {"building": "%s/%s" % (coll, b["id"]), "site": "%s/%s" % (s["coll"], s["id"]),
                       "relation": m["relation"], "overlap": [m["overlapW"], m["overlapH"]],
                       "containment": contain}
                if m["relation"] == "正面积相交" and not contain:
                    row["status"] = "正面积相交（非包含）"
                    risk_items.append({
                        "id": "%s × %s" % (b["id"], s["id"]),
                        "path": "%s/%s × %s/%s" % (coll, b["id"], s["coll"], s["id"]),
                        "expected": "不相交、仅触边或合理容纳",
                        "actual": "%s×%s cm" % (m["overlapW"], m["overlapH"]),
                        "detail": "建筑与场地正面积相交且不是包含关系",
                    })
                elif m["relation"] == "正面积相交":
                    row["status"] = "包含（合理容纳候选）"
                else:
                    row["status"] = "仅触边"
                rows.append(row)
    report.diag["siteRelations"] = {"rows": rows, "missing": sorted(missing), "unassigned": unassigned}
    if unassigned:
        report.warn("W-SITE-UNASSIGNED", "site", "-", "场地归属", "落在北岸或对岸地图范围内",
                    "未归类 " + "/".join(unassigned), "以下场地矩形不在任一地图范围内，未参与关系扫描")
    contain_n = sum(1 for r in rows if r["status"].startswith("包含"))
    touch_n = sum(1 for r in rows if r["status"] == "仅触边")
    if contain_n or touch_n:
        report.warn("W-SITE-RELATION", "site", "-", "建筑与场地关系", "仅登记",
                    "包含 %d 处、仅触边 %d 处" % (contain_n, touch_n),
                    "包含关系（码头内建筑等）与仅触边不判错，登记待核定")
    if risk_items:
        report.risk("②", "R-SITE-OVERLAP", "建筑与场地正面积相交", risk_items,
                    "按矩形边界计算；包含关系（码头内建筑等）单列为合理容纳候选，仅触边不算相交",
                    "待核定")


def scan_windows(items, size):
    """正面积相交的窗口扫描；窗口位置取建筑边界临界坐标，不扫固定网格、不用中心点。"""
    xs, ys = set(), set()
    for b in items:
        for v in (b["x0"], b["x1"]):
            xs.update(v + o for o in D7_OFFSETS)
        for v in (b["y0"], b["y1"]):
            ys.update(v + o for o in D7_OFFSETS)
    best, hits = 0, {}
    ylist = sorted(ys)
    for x in sorted(xs):
        cols = [b for b in items if min(b["x1"], x + size) - max(b["x0"], x) > 0]
        if not cols:
            continue
        for y in ylist:
            ids = tuple(sorted(b["id"] for b in cols
                               if min(b["y1"], y + size) - max(b["y0"], y) > 0))
            n = len(ids)
            if n > best:
                best, hits = n, {ids: (x, y)}
            elif n == best and ids not in hits:
                hits[ids] = (x, y)
    return best, hits


def window_rows(hits, size):
    rows = []
    for ids, origin in sorted(hits.items(), key=lambda kv: (-len(kv[0]), kv[0])):
        rows.append({"origin": [origin[0], origin[1]], "far": [origin[0] + size, origin[1] + size],
                     "ids": list(ids), "count": len(ids)})
    return rows


def check_d7(data, base, report):
    """初版 D7：任意 2000×2000 cm 窗口内建筑数（不含站亭）≤ 4。"""
    risk_items = []
    fixed = (data.get("meta") or {}).get("version") == "v3"
    result = {"window": D7_WINDOW, "cap": D7_CAP,
              "rule": "正面积相交；窗口位置取建筑边界临界坐标（含半整数），不扫固定网格、不用中心点、碰边不算重叠",
              "pavilionRule": "按 v3 固定底图中的亭类设施编号排除，同时给出全计峰值" if fixed else "名称含「亭」的建筑视为站亭并排除（口径待核定）",
              "merged": {}, "base": {}}
    for label, coll in (("north", "buildings"), ("far", "far.buildings")):
        for scope_name, source in (("merged", data), ("base", base)):
            items = geo_items(resolve(source, coll) or [])
            pavilions = ({"B06"} if coll == "buildings" else {"D07", "D11", "N09"}) if fixed else {
                b["id"] for b in items if is_pavilion(b)}
            keep = [b for b in items if b["id"] not in pavilions]
            peak_all, hits_all = scan_windows(items, D7_WINDOW)
            peak_np, hits_np = scan_windows(keep, D7_WINDOW)
            result[scope_name][label] = {
                "pavilions": [b["id"] for b in items if b["id"] in pavilions],
                "all": {"peak": peak_all, "windows": window_rows(hits_all, D7_WINDOW)},
                "noPavilion": {"peak": peak_np, "windows": window_rows(hits_np, D7_WINDOW)},
            }
            if scope_name == "merged":
                if peak_np > D7_CAP:
                    for row in window_rows(hits_np, D7_WINDOW):
                        risk_items.append({
                            "id": "%s %s" % (label, "/".join(row["ids"])),
                            "path": "窗口 x %s…%s、y %s…%s" % (row["origin"][0], row["far"][0],
                                                            row["origin"][1], row["far"][1]),
                            "expected": "<= %d" % D7_CAP, "actual": row["count"],
                            "detail": "不计站亭口径下窗口命中 %s" % "/".join(row["ids"]),
                        })
                elif peak_all > D7_CAP:
                    report.warn("W-D7-PAVILION", coll, "-", "D7", "<= %d（不计站亭）" % D7_CAP, peak_all,
                                "计入站亭时峰值 %d，不计站亭时 %d，站亭识别口径待核定" % (peak_all, peak_np))
                table = ((data.get("checks") if coll == "buildings" else data.get("farChecks")) or {}).get("maxWin")
                if isinstance(table, dict):
                    result[scope_name][label]["table"] = table
                    if table.get("n") != peak_np:
                        report.warn("W-SUMMARY-STALE", coll, "maxWin", "D7", peak_np, table.get("n"),
                                    "表内 maxWin 与本轮扫描峰值不一致，口径待核定")
    report.diag["d7"] = result
    if risk_items:
        report.risk("④", "R-D7-WINDOW", "D7 窗口内建筑数超过上限 4", risk_items,
                    "初版 D7：任意 2000×2000 cm 窗口内建筑数（不含站亭）≤ 4；按正面积相交计算",
                    "待核定")


def nearest_of(b, items):
    best, who = None, None
    for o in items:
        if o.get("id") == b.get("id"):
            continue
        value = gap(b, o)
        if best is None or value < best:
            best, who = value, o.get("id")
    return who, best


def recompute(data, base, report):
    """复算受影响的汇总项；只写进报告，不重写正式汇总。"""
    out = {}
    for label, coll, table_key in (("north", "buildings", "checks"), ("far", "far.buildings", "farChecks")):
        merged = geo_items(resolve(data, coll) or [])
        based = geo_items(resolve(base, coll) or [])
        table = ((data.get(table_key) or {}).get("nearest")) or []
        tmap = {row.get("id"): row for row in table if isinstance(row, dict)}
        rows = []
        for b in merged:
            who, value = nearest_of(b, merged)
            base_item = next((x for x in based if x.get("id") == b["id"]), None)
            who0, value0 = nearest_of(base_item, based) if base_item else (None, None)
            t = tmap.get(b["id"])
            row = {"id": b["id"], "nearest": who, "gap": round(value, 4) if value is not None else None,
                   "baseNearest": who0, "baseGap": round(value0, 4) if value0 is not None else None,
                   "tableNearest": t.get("nb") if t else None, "tableGap": t.get("gap") if t else None}
            if t and (t.get("nb") != who or abs((t.get("gap") or 0) - (value or 0)) > 0.5):
                changed = (who0 != who) or (value0 is not None and value is not None
                                            and abs(value0 - value) > 0.5)
                row["tableStatus"] = "结果过时（补丁改变了最近邻）" if changed else "基线既有差异（补丁未改变）"
            rows.append(row)
        out["nearest_" + label] = rows

    stairs = [s for s in (data.get("stairs") or [])
              if isinstance(s, dict) and all(is_num(s.get(k)) for k in ("x0", "x1", "y0", "y1"))]
    north = geo_items(resolve(data, "buildings") or [])
    stair_table = {row.get("id"): row for row in (((data.get("checks") or {}).get("stairClear")) or [])
                   if isinstance(row, dict)}
    stair_rows = []
    for s in stairs:
        best, who = None, None
        for b in north:
            value = gap(s, b)
            if best is None or value < best:
                best, who = value, b["id"]
        t = stair_table.get(s.get("id"))
        row = {"id": s.get("id"), "min": round(best) if best is not None else None, "who": who,
               "tableMin": t.get("min") if t else None, "tableWho": t.get("who") if t else None}
        if t and (t.get("who") != who or abs((t.get("min") or 0) - (best or 0)) > 0.5):
            row["tableStatus"] = "结果过时"
        stair_rows.append(row)
        if best is not None and best < D8_MIN:
            report.warn("W-D8-GAP", "stairs", s.get("id"), "D8", ">= %d" % D8_MIN, round(best, 4),
                        "梯坎与建筑净距低于 D8 阈值，登记待核定")
    out["stairClear"] = stair_rows

    far_all = geo_items(resolve(data, "far.buildings") or [])
    footprint_all = sum((b["x1"] - b["x0"]) * (b["y1"] - b["y0"]) for b in far_all)
    table_dens = ((data.get("farChecks") or {}).get("dens")) or {}
    band_area = ((table_dens.get("all") or {}).get("bandArea"))
    terrace = table_dens.get("terrace") or {}
    out["farDensityAll"] = {
        "count": len(far_all), "footprint": footprint_all,
        "tableFootprint": (table_dens.get("all") or {}).get("footprint"),
        "tableRatio": (table_dens.get("all") or {}).get("ratio"),
        "bandArea": band_area,
        "ratio": round(footprint_all / band_area * 100, 2) if is_num(band_area) and band_area else None,
        "terraceArea": terrace.get("all"),
        "tableTerraceRatio": terrace.get("ratio"),
        "terraceRatio": round(footprint_all / terrace["all"] * 100, 2)
        if is_num(terrace.get("all")) and terrace.get("all") else None,
        "note": "分母取表内 bandArea 与 terrace.all；本轮只复算分子与比值，没有重写正式汇总",
    }

    stalls = geo_items(resolve(data, "far.stalls") or [])
    north_map = ((data.get("meta") or {}).get("map")) or {}
    far_map = ((data.get("far") or {}).get("map")) or {}
    by_geo = {"north": [], "far": [], "other": []}
    north_stalls = geo_items(data.get("stalls") or [])
    for s in stalls + north_stalls:
        side = side_of(s, north_map, far_map) or "other"
        by_geo[side].append(s)
    table_stalls = table_dens.get("stalls") or {}
    out["stalls"] = {
        # 兼容 v2，byCollection 仍只表示 far.stalls。
        "northCollection": {"count": len(north_stalls),
                            "footprint": sum((s["x1"] - s["x0"]) * (s["y1"] - s["y0"]) for s in north_stalls)},
        "byCollection": {"count": len(stalls),
                         "footprint": sum((s["x1"] - s["x0"]) * (s["y1"] - s["y0"]) for s in stalls)},
        "byGeography": {k: {"count": len(v),
                            "footprint": sum((s["x1"] - s["x0"]) * (s["y1"] - s["y0"]) for s in v),
                            "ids": [s["id"] for s in v]} for k, v in by_geo.items()},
        "table": table_stalls,
    }

    for label, coll, table_key in (("north", "stops", "checks"), ("far", "far.stops", "farChecks")):
        seq = [x for x in (resolve(data, coll) or []) if isinstance(x, dict)]
        table = (data.get(table_key) or {})
        trows = [r for r in (table.get("stopRows") or []) if isinstance(r, dict)]
        tids = [r.get("id") for r in trows]
        ids = [x.get("id") for x in seq]
        out["stops_" + label] = {
            "count": len(seq), "ids": ids, "tableCount": table.get("stops"),
            "tableRowIds": tids,
            "missingInTableRows": [i for i in ids if i not in tids],
            "extraInTableRows": [i for i in tids if i not in ids],
        }
    report.diag["recomputed"] = out


def collect_evidence(data, report):
    """树、摆放与摊位重合、室内编号只登记证据。"""
    rows = []
    rect_targets = []
    for coll in ("buildings", "far.buildings", "far.stalls", "stalls"):
        for b in geo_items(resolve(data, coll) or []):
            rect_targets.append((coll, b["id"], b))
    for coll in ("props", "showroom"):
        for p in (resolve(data, coll) or []):
            if isinstance(p, dict) and all(is_num(p.get(k)) for k in ("x0", "x1", "y0", "y1")):
                rect_targets.append((coll, str(p.get("id")), p))
    for side, trees in (("north", data.get("trees") or []),
                        ("far", ((data.get("far") or {}).get("trees")) or [])):
        for t in trees:
            if not (isinstance(t, list) and len(t) >= 2 and is_num(t[0]) and is_num(t[1])):
                continue
            for coll, ident, r in rect_targets:
                if r["x0"] <= t[0] <= r["x1"] and r["y0"] <= t[1] <= r["y1"]:
                    rows.append({"type": "树落在矩形内", "side": side, "tree": [t[0], t[1]],
                                 "target": "%s/%s" % (coll, ident)})
    stalls = geo_items(resolve(data, "far.stalls") or []) + geo_items(data.get("stalls") or [])
    for p in (resolve(data, "props") or []):
        if not isinstance(p, dict):
            continue
        if is_num(p.get("x")) and is_num(p.get("y")):
            for s in stalls:
                if s["x0"] <= p["x"] <= s["x1"] and s["y0"] <= p["y"] <= s["y1"]:
                    rows.append({"type": "点状摆放落在摊位矩形内", "prop": p.get("id"),
                                 "point": [p["x"], p["y"]], "stall": s["id"]})
        elif all(is_num(p.get(k)) for k in ("x0", "x1", "y0", "y1")):
            for s in stalls:
                m = measure(p, s)
                if m["relation"] == "正面积相交":
                    rows.append({"type": "摆放矩形与摊位矩形正面积相交", "prop": p.get("id"),
                                 "stall": s["id"], "overlap": [m["overlapW"], m["overlapH"]]})
    room_refs, pending = {}, []
    for coll in ("buildings", "far.buildings"):
        for b in (resolve(data, coll) or []):
            if not isinstance(b, dict):
                continue
            text = b.get("room")
            if not isinstance(text, str):
                continue
            for token in re.findall(r"room[0-9]+", text):
                room_refs.setdefault(token, []).append("%s/%s" % (coll, b.get("id")))
            if "待核对" in text:
                pending.append({"coll": coll, "id": b.get("id"), "room": text})
    dup = {k: v for k, v in sorted(room_refs.items()) if len(v) > 1}
    report.diag["evidence"] = {"rows": rows, "roomDuplicates": dup, "roomPending": pending}
    if rows:
        report.warn("W-EVIDENCE", "摆放", "-", "树、摆放与摊位", "仅登记", "%d 处重合" % len(rows),
                    "树与新增摆放、摊位重合，只登记证据不判错")
    if dup:
        report.warn("W-ROOM-DUP", "buildings", "-", "room", "编号唯一", "重复 " + "/".join(sorted(dup)),
                    "室内编号在数据内重复引用，只登记证据")
    if pending:
        report.warn("W-ROOM-PENDING", "buildings", "-", "room", "编号确定",
                    "%d 处写明待核对" % len(pending), "室内编号待核对，只登记证据")
    report.unverified_item("室内编号只登记数据内证据：与设计文档、README 和正式室内表的一致性未核对")


def collect_unverified(data, patch, report):
    report.unverified_item("UE 导航与引擎表现未验证：没有在引擎或渲染环境运行")
    report.unverified_item("checks.stopRows 与 farChecks.stopRows 的 near 步行距离未由合并脚本独立复算")
    if (data.get("meta") or {}).get("version") != "v3":
        report.unverified_item("D7 站亭识别按名称含「亭」判定，数据没有权威身份字段，口径待核定")
    report.unverified_item("不同可建带之间的建筑净距未纳入本轮 D2 扫描：初版 D2 只写建筑带与崖带、平台与平台")


def check_summaries(data, density, report):
    rec = report.diag["recomputed"]
    if (data.get("meta") or {}).get("version") == "v3":
        # v3 固定底图已带汇总，不能因版本号而默认通过。
        for label, key in (("north", "checks"), ("far", "farChecks")):
            peak = report.diag["d7"]["merged"][label]["noPavilion"]["peak"]
            recorded = ((data.get(key) or {}).get("maxWin") or {}).get("n")
            if recorded != peak:
                report.error("E-SUMMARY", key, "-", "maxWin.n", peak, recorded, "窗口峰值不符")
        for key in ("nearest_north", "nearest_far", "stairClear"):
            for row in rec[key]:
                if row.get("tableStatus") or row.get("tableGap", row.get("tableMin")) is None:
                    report.error("E-SUMMARY", key, row["id"], key, "与几何一致", row, "汇总缺失或过时")
        for key in ("stops_north", "stops_far"):
            row = rec[key]
            if row["count"] != row["tableCount"] or row["ids"] != row["tableRowIds"]:
                report.error("E-SUMMARY", key, "-", key, "与站点一致", row, "站数或站表不一致")
        totals = rec["farDensityAll"]
        for key, table_key in (("footprint", "tableFootprint"), ("ratio", "tableRatio"),
                               ("terraceRatio", "tableTerraceRatio")):
            if totals[key] is None or totals[key] != totals[table_key]:
                report.error("E-SUMMARY", "farChecks", "-", key, totals[key], totals[table_key], "全岸汇总不符")
        bands = ((data.get("farChecks") or {}).get("dens") or {}).get("bands") or []
        s1 = next((b for b in bands if b.get("key") == "S1-build"), {})
        for key in ("footprint", "bandArea", "ratio"):
            if s1.get(key) != density[key]:
                report.error("E-SUMMARY", "farChecks", "S1-build", key, density[key], s1.get(key), "建筑带汇总不符")
        for bank, coll, table in (("north", "northCollection", (data.get("checks") or {}).get("nightStalls", {})),
                                  ("far", "byCollection", rec["stalls"]["table"])):
            actual = rec["stalls"][coll]
            geo = rec["stalls"]["byGeography"][bank]
            if any(actual[k] != table.get(k) or actual[k] != geo[k] for k in actual):
                report.error("E-SUMMARY", bank, "-", "stalls", actual, table, "摊位集合、位置与汇总不符")
        return
    report.warn("W-SUMMARY-SNAPSHOT", "checks/farChecks", "-", "汇总表", "随补丁重算", "沿用基线快照",
                "本轮只复算并登记差异，没有重写正式汇总")


def print_summary(out, report, args, code):
    print("== merge_layout_patch ==")
    mode = "只读复验" if args.check_only else "合并写入"
    if args.strict:
        mode += "（严格）"
    print("模式：" + mode)
    for label in ("base", "patch"):
        info = out["inputs"][label]
        print("输入 %s：%s 字节 sha256=%s" % (info["name"], info["bytes"], info["sha256"]))
    print("set 应用 %d 条，add 应用 %d 条" % (len(out["applied_set"]), len(out["applied_add"])))
    d = out["density"]
    print("密度 S1：%s%% / 上限 %s%%  → %s（基底 %s / 带面积 %s；排除 %d 条）" % (
        d["ratio"], d["cap"], "通过" if d["ok"] else "超标", d["footprint"], d["bandArea"], len(d["excluded"])))
    a = out["assets"]
    detail = report.diag.get("assetsDetail", {})
    print("资产引用 %d 个模型（原口径），完整口径 %d 个，实例 %s，材质次数 %s，新增模型 %s" % (
        a["count"], detail.get("fullScope", {}).get("count"), detail.get("instanceCount"),
        detail.get("materialRefCount"), a["budgetNewModels"]))
    print("竖向基准：%s" % ("未改动" if out["vertical"]["ok"] else "被改动"))
    print("错误 %d 条" % len(report.errors))
    for line in report.errors:
        print("  ✗ " + line)
    print("警告 %d 条" % len(report.warnings))
    for line in report.warnings:
        print("  ! " + line)
    print("风险 %d 组" % len(report.risks))
    for risk in sorted(report.risks, key=lambda r: r["group"]):
        print("  [%s] %s %s（%s）" % (risk["code"], risk["group"], risk["title"], risk["status"]))
        for item in risk["items"]:
            print("      - %s 期望=%s 实际=%s：%s" % (item.get("id"), item.get("expected"),
                                                    item.get("actual"), item.get("detail")))
    print("未验证 %d 项" % len(report.unverified))
    for text in report.unverified:
        print("  ? " + text)
    if code == 0:
        print("说明：退出码 0 只表示该次启用的检查无错误，不代表地图整体验收通过")
    print("退出码 %d" % code)


def main(argv=None):
    parser = argparse.ArgumentParser(description="合并地图布局补丁并做校验")
    parser.add_argument("--check-only", action="store_true",
                        help="只读复验，不创建也不替换任何产物")
    parser.add_argument("--strict", action="store_true",
                        help="将四类布局风险列为阻断错误")
    args = parser.parse_args(argv)

    try:
        base = load_json(BASE, "原图 地图摆放数据.json")
        patch = load_json(PATCH, "补丁 地图摆放数据-布局修订补丁-20261226.json")
    except LoadError as exc:
        print("输入异常：" + str(exc))
        return 2

    data = copy.deepcopy(base)
    report = Report()
    validate_patch(patch, report)
    header = patch.get("patch") if isinstance(patch, dict) else None
    expected = header.get("baseVersion") if isinstance(header, dict) else None
    actual = (base.get("meta") or {}).get("version")
    if expected != actual:
        report.error("E-BASE-VERSION", "patch", "-", "baseVersion", expected, actual, "补丁与底图版本不符")
    ops = patch.get("ops") if isinstance(patch, dict) else None
    ops = ops if isinstance(ops, dict) else {}
    apply_set(data, ops.get("set") or [], report)
    apply_add(data, ops.get("add") or [], report)
    validate_items(data, report)
    check_overlaps(data, report)
    density = check_density(data, report)
    clearance = check_clearance(data, patch, report)
    check_rule_gaps(data, report)
    vertical = check_vertical(data, patch, report)
    assets = check_assets(data, patch, report)
    check_stops(data, base, report)
    check_site_relations(data, report)
    check_d7(data, base, report)
    recompute(data, base, report)
    collect_evidence(data, report)
    collect_unverified(data, patch, report)
    check_summaries(data, density, report)

    if args.strict:
        for risk in sorted(report.risks, key=lambda r: r["group"]):
            for item in risk["items"]:
                report.error(risk["code"], "风险" + risk["group"], item.get("id"), item.get("path"),
                             item.get("expected"), item.get("actual"),
                             "严格模式阻断：" + risk["title"] + "；" + str(item.get("detail")))

    inputs = {}
    for label, path in (("base", BASE), ("patch", PATCH)):
        try:
            inputs[label] = {"name": os.path.basename(path), "bytes": os.path.getsize(path),
                             "sha256": sha256_of(path)}
        except OSError:
            inputs[label] = {"name": os.path.basename(path), "bytes": None, "sha256": None}

    out = {
        "errors": report.errors,
        "applied_set": report.applied_set,
        "applied_add": report.applied_add,
        "density": density,
        "clearance": clearance,
        "vertical": vertical,
        "assets": assets,
        "errorDetails": report.error_details,
        "warnings": report.warnings,
        "warningDetails": report.warning_details,
        "risks": report.risks,
        "unverified": report.unverified,
        "recomputed": report.diag.get("recomputed", {}),
        "diagnostics": {k: v for k, v in report.diag.items() if k != "recomputed"},
        "mode": {"checkOnly": bool(args.check_only), "strict": bool(args.strict)},
        "inputs": inputs,
    }

    code = 1 if report.errors else 0
    print_summary(out, report, args, code)
    if args.check_only:
        print("只读复验：未创建也未替换任何产物")
        return code
    if report.errors:
        print("存在错误：未写出任何产物，不把失败结果发布为完整版")
        return 1
    try:
        with open(OUT_JSON, "w", encoding="utf-8") as handle:
            json.dump(data, handle, ensure_ascii=False, indent=1)
        with open(OUT_REPORT, "w", encoding="utf-8") as handle:
            json.dump(out, handle, ensure_ascii=False, indent=2)
    except OSError as exc:
        print("写入异常：" + str(exc))
        return 2
    print("已写出：" + os.path.basename(OUT_JSON) + "、" + os.path.basename(OUT_REPORT))
    return code


if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    try:
        sys.exit(main())
    except Exception as exc:  # 未预期的内部异常按退出码 2 处理，避免被当成校验结论
        print("内部异常：" + type(exc).__name__ + "：" + str(exc))
        sys.exit(2)
