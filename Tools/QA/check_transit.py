#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M11 公交站表与步行距离独立校验（只读检查器）。

只使用 Python 标准库。不导入、不调用任何合并脚本或其他外部程序来计算期望值。
站表、矩形、中心、路线几何、停靠序列与步行距离的期望值由本检查器从输入自身推导；
路线总长、整圈秒数、车辆数、班距、有向停靠记录数与 ST17 间隔另与任务包基线常量比对。
不写任何输入文件。

诊断分三级：ERROR（数据不一致或结构错误）、WARN（待裁定）、说明（已确认口径或
已确认落点显示名，仅作记录）。只有 ERROR 影响退出码。

退出码：
    0  已执行的确定性检查全部通过
    1  合法 JSON 内的数据不一致或结构错误（存在 ERROR）
    2  参数、文件读取或 JSON 解析错误

用法：
    python -X utf8 Tools/QA/check_transit.py [--root <仓库根目录>]
"""

import argparse
import hashlib
import json
import math
import re
import sys
from fractions import Fraction
from pathlib import Path

REL_ORIGINAL = "ArtPreviews/MapDesign/地图摆放数据.json"
REL_FULL = "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json"

BASELINE_COMMIT = "252a0f47a704203c33b59cbb9bb032114b7ec0b5"
BASELINE_NORTH_STOPS = 9
BASELINE_FAR_STOPS = 9
BASELINE_ROUTE_LEN = 65000
BASELINE_LOOP_SEC = 136
BASELINE_BUSES = 4
BASELINE_INTERVAL = 34
BASELINE_DIRECTED_RECORDS = 18
BASELINE_ST17_PK2_GAP = 200
CRUISE_CM_PER_S = 900
DWELL_SEC_PER_STATION = 7
NEAR_PER_STATION = 4
WALK_STATIONS = ("ST5", "ST6", "ST9", "ST10", "ST11", "ST12", "ST13",
                 "ST14", "ST15", "ST16", "ST17")
WALK_VALUE_TOTAL = 88
RECT_KEYS = ("plat", "bay", "ret", "cross")
EPS = 1e-9

EXPECTED_VERSION = "v3"
NORTH_STOP_IDS = ("ST0", "ST1", "ST2", "ST3", "ST4", "ST5", "ST6", "ST7", "ST8")
FAR_STOP_IDS = ("ST9", "ST10", "ST11", "ST12", "ST13", "ST14", "ST15", "ST16",
                "ST17")
FAR_SIDES = ("S", "N")
NORTH_WALK_CANDIDATE_IDS = ("B09", "B10", "B11", "B12")
CONFIRMED_NEAR_NAMES = {
    ("ST0", "F02"): "江边钓鱼点",
    ("ST1", "F02"): "江边钓鱼点",
    ("ST2", "F02"): "江边钓鱼点",
    ("ST4", "P01"): "滨江公园入口",
    ("ST9", "M03"): "对岸栈桥（渡船）",
}

CONFIRMED_SOURCE_NAMES = {"F02": "江边钓鱼点（陈伯）", "P01": "滨江公园", "M03": "对岸码头"}

UNVERIFIED_ITEMS = [
    "未导入或调用合并脚本及任何外部程序；站表、矩形、中心、路线几何、停靠序列与步行距离的期望值由本检查器从输入自身推导，路线总长、整圈秒数、车辆数、班距、有向停靠记录数与 ST17 间隔另与任务包基线常量比对。",
    "北岸 ST0–ST4、ST7、ST8 的步行距离未复算：任务包未给出这些旧站的选点规则，只核对站表与 near 目标可定位。",
    "北岸线路（routeUp / routeDown 与 checks.timing）不在 M10 范围，未核对。",
    "跨江线 L3 的 length / loopSec / interval 未复算，只核对停靠点与折线几何是否自洽。",
    "整圈时长与班距是 timingNote 口径下的估算值，不是引擎实测值。",
    "步行距离是轴向折线估算，不含坡道、台阶与真实寻路，未验证实际步行路径。",
    "本检查器不读取 git；实际读取的提交号由核验报告另行记录。",
    "ST17 的 asset / op 字段（模型实例化）未核对。",
    "X3 共享 ST9.cross 的引用、实体计数和步行连接由 M14、M15 分项核对，本脚本只复算站表。",
    "farChecks.doorCheck、checks.nearest 等既有校验产物只供追溯，未作为期望值来源。",
    "不解析 meta.nearNameRule 的自然语言。timingNote 只核关键参数和计时措辞，5 处显示名与班距按定稿独立检查。",
    "北岸 ST5、ST6 的候选范围按 M10 任务书固定为 B09–B12，门点实时读取；未对全部同层建筑重算排名。",
]


def is_num(v):
    if isinstance(v, int):
        return not isinstance(v, bool) and abs(v) <= sys.float_info.max
    return isinstance(v, float) and math.isfinite(v)


def same_num(a, b):
    if isinstance(a, bool) != isinstance(b, bool):
        return False
    if is_num(a) and is_num(b):
        return float(a) == float(b)
    return a == b


def clean(v):
    if isinstance(v, float) and v.is_integer():
        return int(v)
    if isinstance(v, (list, tuple)):
        return [clean(x) for x in v]
    if isinstance(v, dict):
        return dict((k, clean(x)) for k, x in v.items())
    return v


def jdump(v):
    try:
        return json.dumps(clean(v), ensure_ascii=False, sort_keys=True)
    except (TypeError, ValueError):
        return repr(v)


def fmt(v):
    if isinstance(v, str):
        return v
    return jdump(v)


class Findings(object):
    """诊断条目。level 取 ERROR / WARN / 说明。"""

    def __init__(self):
        self.items = []

    def add(self, level, kind, file, target, field, expected, actual, note=""):
        self.items.append({
            "level": level, "kind": kind, "file": file, "target": target,
            "field": field, "expected": expected, "actual": actual,
            "note": note,
        })

    def error(self, kind, file, target, field, expected, actual, note=""):
        self.add("ERROR", kind, file, target, field, expected, actual, note)

    def warn(self, kind, file, target, field, expected, actual, note=""):
        self.add("WARN", kind, file, target, field, expected, actual, note)

    def note(self, kind, file, target, field, expected, actual, note=""):
        self.add("说明", kind, file, target, field, expected, actual, note)

    def count(self, level):
        return sum(1 for it in self.items if it["level"] == level)


class Ctx(object):
    def __init__(self):
        self.fnd = Findings()
        self.station_rows = []
        self.walk_rows = []
        self.route_info = []
        self.timing_info = []
        self.turnarounds = []
        self.walk_values = 0

    def out(self, s=""):
        sys.stdout.write(str(s) + "\n")


def rect_tuple(o):
    return (o["x0"], o["x1"], o["y0"], o["y1"])


def rect_center(o):
    return (o["x0"] / 2.0 + o["x1"] / 2.0, o["y0"] / 2.0 + o["y1"] / 2.0)


def as_list(v):
    """只把真正的数组当作可迭代来源，避免缺损输入触发 Python 异常。"""
    return v if isinstance(v, list) else []


def rect_ok(o):
    """矩形是否为有限数值且宽高为正；未通过时不得求中心。"""
    if not isinstance(o, dict):
        return False
    for k in ("x0", "x1", "y0", "y1"):
        if not is_num(o.get(k)):
            return False
    return o["x1"] > o["x0"] and o["y1"] > o["y0"]


def safe_center(o):
    return rect_center(o) if rect_ok(o) else None


def safe_tuple(o):
    return rect_tuple(o) if rect_ok(o) else None


def blocked_items(sid, bad):
    """矩形非法时列出无法核验的派生结果。"""
    items = []
    if "plat" in bad:
        items.append("站台中心")
    if "ret" in bad:
        items.append("下车点中心")
    if "bay" in bad or "ret" in bad:
        items.append("道路走廊与斑马线 y 范围")
    if "cross" in bad:
        items.append("斑马线中心与步行折线")
    if sid in WALK_STATIONS and any(k in bad for k in ("plat", "ret", "cross")):
        items.append("步行距离复算")
    if not items:
        items.append("站表矩形比对")
    return items


def legal_tiers(fnd, file, ds, bank):
    """由本岸 tiers 数组长度推导合法层级集合；无法推导时返回 None。"""
    if bank == "north":
        label = "北岸"
        path = "tiers"
        lst = ds.get("tiers")
    else:
        label = "对岸"
        path = "far.tiers"
        far = ds.get("far") if isinstance(ds.get("far"), dict) else {}
        lst = far.get("tiers")
    if not isinstance(lst, list) or not lst:
        fnd.error("输入字段缺失", file, label, path, "非空数组", fmt(lst))
        return None
    return set(range(len(lst)))


def check_stop_fields(fnd, file, sid, field_base, obj, bank, tiers):
    """逐份输入核验站点必填字段。缺失、类型错误、取值非法分别报告。"""
    ok = True
    for k in ("name", "cap"):
        if k not in obj:
            fnd.error("输入字段缺失", file, sid, field_base + "." + k,
                      "非空文本", "字段缺失")
            ok = False
        elif not isinstance(obj[k], str):
            fnd.error("字段类型错误", file, sid, field_base + "." + k,
                      "字符串", fmt(obj[k]))
            ok = False
        elif not obj[k].strip():
            fnd.error("字段取值非法", file, sid, field_base + "." + k,
                      "非空文本", fmt(obj[k]))
            ok = False
    if "tier" not in obj:
        fnd.error("输入字段缺失", file, sid, field_base + ".tier", "合法层级",
                  "字段缺失")
        ok = False
    elif not is_num(obj["tier"]):
        fnd.error("字段类型错误", file, sid, field_base + ".tier", "有限数值",
                  fmt(obj["tier"]))
        ok = False
    elif float(obj["tier"]) != int(float(obj["tier"])):
        fnd.error("字段取值非法", file, sid, field_base + ".tier", "整数层级",
                  fmt(obj["tier"]))
        ok = False
    elif tiers is not None and int(float(obj["tier"])) not in tiers:
        fnd.error("字段取值非法", file, sid, field_base + ".tier",
                  "层级属于 %s" % jdump(sorted(tiers)), fmt(obj["tier"]))
        ok = False
    if "term" in obj and not isinstance(obj["term"], bool):
        fnd.error("字段类型错误", file, sid, field_base + ".term", "布尔值",
                  fmt(obj["term"]))
        ok = False
    if bank == "far" and "side" not in obj:
        fnd.error("输入字段缺失", file, sid, field_base + ".side", "S 或 N",
                  "字段缺失")
        ok = False
    elif "side" in obj and not isinstance(obj["side"], str):
        fnd.error("字段类型错误", file, sid, field_base + ".side", "字符串", fmt(obj["side"]))
        ok = False
    elif "side" in obj and obj["side"] not in FAR_SIDES:
        fnd.error("字段取值非法", file, sid, field_base + ".side", "S 或 N",
                  fmt(obj["side"]))
        ok = False
    return ok


def check_near_name(fnd, file, sid, tid, field, src_name, near_name):
    """已确认的落点显示名归为说明；改动即报错；其余名称差异仍作待裁定。"""
    want = CONFIRMED_NEAR_NAMES.get((sid, tid))
    if want is not None:
        source = CONFIRMED_SOURCE_NAMES[tid]
        if src_name != source:
            fnd.warn("场所全名变化", file, sid, field, source, fmt(src_name),
                     "显示名只适用于定稿时的场所，需复核源对象")
        if near_name == want:
            fnd.note("已确认落点显示名", file, sid, field, want, fmt(near_name),
                     "源对象全名 %s；已确认为落点显示名" % fmt(src_name))
        else:
            fnd.error("已确认显示名不符", file, sid, field, want, fmt(near_name),
                      "源对象全名 %s；该记录已确认为落点显示名" % fmt(src_name))
        return
    if not isinstance(near_name, str) or not near_name.strip():
        fnd.error("落点名称非法", file, sid, field, "非空名称", fmt(near_name))
    elif near_name != src_name:
        fnd.warn("名称差异", file, sid, field, fmt(src_name), fmt(near_name),
                 "目标名称与源对象名称不同，待裁定")


def check_meta(ctx, file, ds):
    """逐份输入核验 meta.version。"""
    fnd = ctx.fnd
    meta = ds.get("meta")
    if not isinstance(meta, dict):
        fnd.error("输入字段缺失", file, "整份输入", "meta", "对象", fmt(meta))
        return
    if "version" not in meta:
        fnd.error("输入字段缺失", file, "整份输入", "meta.version",
                  "字符串 %s" % EXPECTED_VERSION, "字段缺失")
        return
    v = meta.get("version")
    if not isinstance(v, str):
        fnd.error("字段类型错误", file, "整份输入", "meta.version", "字符串",
                  fmt(v))
    elif v != EXPECTED_VERSION:
        fnd.error("版本不符", file, "整份输入", "meta.version", EXPECTED_VERSION,
                  fmt(v))


def check_rect(fnd, file, target, field, o):
    """矩形须为有限数值且宽高为正。返回是否可用。"""
    if not isinstance(o, dict):
        fnd.error("矩形非法", file, target, field, "矩形对象 {x0,x1,y0,y1}", fmt(o))
        return False
    ok = True
    for k in ("x0", "x1", "y0", "y1"):
        if not is_num(o.get(k)):
            fnd.error("矩形非法", file, target, field + "." + k, "有限数值", fmt(o.get(k)))
            ok = False
    if not ok:
        return False
    if not o["x1"] > o["x0"]:
        fnd.error("矩形非法", file, target, field, "x1 > x0（宽度为正）", jdump(rect_tuple(o)))
        ok = False
    if not o["y1"] > o["y0"]:
        fnd.error("矩形非法", file, target, field, "y1 > y0（高度为正）", jdump(rect_tuple(o)))
        ok = False
    return ok


def stop_corridor(fnd, file, st, f_src):
    """站点道路走廊 = 港湾与下车点在 y 方向的间隙。不可判定时返回 None。"""
    bay = st.get("bay")
    ret = st.get("ret")
    if not (rect_ok(bay) and rect_ok(ret)):
        return None
    lo = min(bay["y1"], ret["y1"])
    hi = max(bay["y0"], ret["y0"])
    if not lo < hi:
        fnd.error("走廊不可判定", file, st.get("id"), f_src + ".bay/ret",
                  "港湾与下车点在 y 方向分离（可判定道路走廊）",
                  "bay y=%s ret y=%s" % (jdump([bay["y0"], bay["y1"]]),
                                         jdump([ret["y0"], ret["y1"]])))
        return None
    return (float(lo), float(hi))


def check_bank_table(ctx, file, bank, src, rows, other_ids, declared,
                     declared_present, declared_path, tiers):
    """按 id 核对源站点与站表行；返回 {站号: 是否一致} 与源站点映射。"""
    fnd = ctx.fnd
    label = "北岸" if bank == "north" else "对岸"
    p_src = "stops" if bank == "north" else "far.stops"
    p_row = "checks.stopRows" if bank == "north" else "farChecks.stopRows"
    baseline = BASELINE_NORTH_STOPS if bank == "north" else BASELINE_FAR_STOPS
    ok_map = {}

    if not isinstance(src, list):
        fnd.error("输入字段缺失", file, label, p_src, "数组", fmt(src))
        return ok_map, {}
    if not isinstance(rows, list):
        fnd.error("输入字段缺失", file, label, p_row, "数组", fmt(rows))
        return ok_map, {}

    src_map = {}
    for i, s in enumerate(src):
        if not isinstance(s, dict) or not isinstance(s.get("id"), str):
            fnd.error("输入字段缺失", file, label, "%s[%d]" % (p_src, i),
                      "含字符串 id 的对象", fmt(s))
            continue
        src_map.setdefault(s["id"], []).append(i)
    row_map = {}
    for i, r in enumerate(rows):
        if not isinstance(r, dict) or not isinstance(r.get("id"), str):
            fnd.error("输入字段缺失", file, label, "%s[%d]" % (p_row, i),
                      "含字符串 id 的对象", fmt(r))
            continue
        row_map.setdefault(r["id"], []).append(i)

    for sid, idxs in sorted(src_map.items()):
        if len(idxs) > 1:
            fnd.error("重复编号", file, sid, p_src + ".id", "唯一编号",
                      "出现 %d 次，位置 %s" % (len(idxs), idxs))
    for sid, idxs in sorted(row_map.items()):
        if len(idxs) > 1:
            fnd.error("重复编号", file, sid, p_row + ".id", "唯一编号",
                      "出现 %d 次，位置 %s" % (len(idxs), idxs))

    if len(src) != baseline:
        fnd.error("站数不符", file, label, p_src, "%d 个站点（基线）" % baseline,
                  "%d 个" % len(src))
    if len(rows) != baseline:
        fnd.error("站数不符", file, label, p_row, "%d 行（基线）" % baseline,
                  "%d 行" % len(rows))
    if not declared_present:
        fnd.error("输入字段缺失", file, label, declared_path,
                  "%d（%s 应有站数）" % (baseline, label), "字段缺失")
    elif not is_num(declared):
        fnd.error("字段类型错误", file, label, declared_path, "有限数值",
                  fmt(declared))
    elif not same_num(declared, len(src)):
        fnd.error("站数不符", file, label, declared_path, "%d" % len(src), fmt(declared))

    for sid in sorted(set(src_map)):
        if sid in other_ids:
            fnd.error("错岸", file, sid, p_src + ".id", "编号只属于本岸",
                      "两岸同时使用该编号")
    for sid in sorted(set(row_map) - set(src_map)):
        if sid in other_ids:
            fnd.error("错岸", file, sid, p_row, "本岸站点编号",
                      "该编号属于另一岸（错岸）")
        else:
            fnd.error("多余行", file, sid, p_row, "与 %s 对应" % p_src,
                      "源站点无此编号")
    for sid in sorted(set(src_map) - set(row_map)):
        fnd.error("缺行", file, sid, p_row, "存在一行", "缺行")

    exp_ids = NORTH_STOP_IDS if bank == "north" else FAR_STOP_IDS
    exp_set = set(exp_ids)
    for sid in exp_ids:
        if sid not in src_map:
            fnd.error("站点编号缺失", file, sid, p_src, "存在站点 %s" % sid,
                      "缺失")
        if sid not in row_map:
            fnd.error("站点编号缺失", file, sid, p_row, "存在站表行 %s" % sid,
                      "缺失")
    for sid in sorted(set(src_map) - exp_set):
        fnd.error("站点编号多余", file, sid, p_src + ".id",
                  "编号属于 %s" % jdump(list(exp_ids)), "多余编号")
    for sid in sorted(set(row_map) - exp_set):
        fnd.error("站点编号多余", file, sid, p_row + ".id",
                  "编号属于 %s" % jdump(list(exp_ids)), "多余编号")

    for sid in sorted(set(src_map) & set(row_map)):
        s = src[src_map[sid][0]]
        r = rows[row_map[sid][0]]
        f_src = "%s[%s]" % (p_src, sid)
        f_row = "%s[%s]" % (p_row, sid)
        ok = True
        if not check_stop_fields(fnd, file, sid, f_src, s, bank, tiers):
            ok = False
        if not check_stop_fields(fnd, file, sid, f_row, r, bank, tiers):
            ok = False
        for k in ("name", "tier", "cap"):
            if not same_num(s.get(k), r.get(k)):
                fnd.error("字段不符", file, sid, f_row + "." + k,
                          fmt(s.get(k)), fmt(r.get(k)))
                ok = False
        if not same_num(s.get("term", False), r.get("term", False)):
            fnd.error("字段不符", file, sid, f_row + ".term",
                      fmt(s.get("term", False)), fmt(r.get("term", False)))
            ok = False
        if "side" in s:
            if not same_num(r.get("side"), s.get("side")):
                fnd.error("字段不符", file, sid, f_row + ".side",
                          fmt(s.get("side")), fmt(r.get("side")))
                ok = False
        elif "side" in r:
            fnd.error("字段不符", file, sid, f_row + ".side",
                      "源站点无 side 字段", fmt(r.get("side")))
            ok = False

        rects_ok = True
        bad = []
        for k in RECT_KEYS:
            if not check_rect(fnd, file, sid, f_src + "." + k, s.get(k)):
                rects_ok = False
                ok = False
                bad.append(k)
        if not rects_ok:
            fnd.note("派生结果受阻", file, sid, f_src,
                     "plat / bay / ret / cross 均为合法矩形",
                     "矩形 %s 非法，无法核验：%s"
                     % ("、".join(bad), "、".join(blocked_items(sid, bad))))
            ok_map[sid] = False
            continue

        pc = rect_center(s["plat"])
        rc = rect_center(s["ret"])
        got = r.get("plat")
        if not (isinstance(got, list) and len(got) == 2
                and same_num(got[0], pc[0]) and same_num(got[1], pc[1])):
            fnd.error("中心不符", file, sid, f_row + ".plat",
                      jdump([pc[0], pc[1]]), fmt(got),
                      "由源矩形 plat 重算的中心")
            ok = False
        got = r.get("ret")
        if not (isinstance(got, list) and len(got) == 2
                and same_num(got[0], rc[0]) and same_num(got[1], rc[1])):
            fnd.error("中心不符", file, sid, f_row + ".ret",
                      jdump([rc[0], rc[1]]), fmt(got),
                      "由源矩形 ret 重算的中心")
            ok = False
        for k in ("bay", "cross"):
            exp = list(rect_tuple(s[k]))
            got = r.get(k)
            if not (isinstance(got, list) and len(got) == 4
                    and all(same_num(got[i], exp[i]) for i in range(4))):
                fnd.error("矩形不符", file, sid, f_row + "." + k,
                          jdump(exp), fmt(got), "由源矩形重算的 [x0,x1,y0,y1]")
                ok = False
        if "cx" in s and not same_num(s.get("cx"), pc[0]):
            fnd.error("字段不符", file, sid, f_src + ".cx",
                      "站台中心 x = %s" % fmt(pc[0]), fmt(s.get("cx")))
            ok = False
        ok_map[sid] = ok
    return ok_map, src_map


def match_road_band(fnd, file, sid, f_src, tier, corridor, bands):
    lo, hi = corridor
    hits = []
    for b in bands:
        if not isinstance(b, dict):
            continue
        if b.get("key") != "road":
            continue
        if not same_num(b.get("tier"), tier):
            continue
        if same_num(b.get("y0"), lo) and same_num(b.get("y1"), hi):
            hits.append(b)
    if len(hits) != 1:
        fnd.error("走廊不可判定", file, sid, f_src + ".bay/ret",
                  "与 far.bands 中 key=road、tier=%s、y 范围 [%s, %s] 唯一对应"
                  % (fmt(tier), fmt(lo), fmt(hi)),
                  "%d 条匹配" % len(hits))
        return None
    return hits[0]


def build_legs(fnd, file, target, pts, close):
    """拆成轴向段并合并共线同向段。返回 (legs, 是否补了闭合段, 是否可用)。"""
    legs = []
    if not isinstance(pts, list) or len(pts) < 2:
        fnd.error("输入字段缺失", file, target, "route", "至少 2 个点", fmt(pts))
        return legs, False, False
    p2 = []
    for i, q in enumerate(pts):
        if not (isinstance(q, list) and len(q) == 2
                and is_num(q[0]) and is_num(q[1])):
            fnd.error("输入字段缺失", file, target, "route[%d]" % i,
                      "[x, y] 有限数值", fmt(q))
            return legs, False, False
        p2.append((float(q[0]), float(q[1])))
    segs = []
    for i in range(len(p2) - 1):
        segs.append((p2[i], p2[i + 1], i, False))
    closed_added = False
    if close and p2[-1] != p2[0]:
        segs.append((p2[-1], p2[0], len(p2) - 1, True))
        closed_added = True
    ok = True
    for (a, b, i, is_close) in segs:
        dx = b[0] - a[0]
        dy = b[1] - a[1]
        if dx == 0 and dy == 0:
            fnd.error("路线非法", file, target, "route[%d]" % i, "非退化段",
                      "%s -> %s" % (jdump(list(a)), jdump(list(b))))
            ok = False
            continue
        if dx != 0 and dy != 0:
            fnd.error("路线非法", file, target, "route[%d]" % i,
                      "轴向段（dx=0 或 dy=0）",
                      "%s -> %s" % (jdump(list(a)), jdump(list(b))))
            ok = False
            continue
        if dy == 0:
            axis = "x"
            const = a[1]
            direction = "E" if dx > 0 else "W"
            lo, hi = (a[0], b[0]) if a[0] < b[0] else (b[0], a[0])
        else:
            axis = "y"
            const = a[0]
            direction = "N" if dy > 0 else "S"
            lo, hi = (a[1], b[1]) if a[1] < b[1] else (b[1], a[1])
        seg = {"axis": axis, "const": const, "lo": lo, "hi": hi,
               "dir": direction, "length": abs(dx) + abs(dy),
               "segs": [i], "closing": is_close}
        if (legs and legs[-1]["axis"] == axis
                and legs[-1]["const"] == const
                and legs[-1]["dir"] == direction):
            prev = legs[-1]
            prev["lo"] = min(prev["lo"], lo)
            prev["hi"] = max(prev["hi"], hi)
            prev["length"] += seg["length"]
            prev["segs"].append(i)
            prev["closing"] = prev["closing"] or is_close
        else:
            legs.append(seg)
    return legs, closed_added, ok


def corridor_rects(ds):
    far = ds.get("far") if isinstance(ds.get("far"), dict) else {}
    rects = []
    fmap = far.get("map") if isinstance(far.get("map"), dict) else {}
    mx0 = fmap.get("x0")
    mx1 = fmap.get("x1")
    if is_num(mx0) and is_num(mx1):
        for b in as_list(far.get("bands")):
            if (isinstance(b, dict) and b.get("key") == "road"
                    and is_num(b.get("y0")) and is_num(b.get("y1"))):
                rects.append(("band:%s/tier%s" % (b.get("key"), b.get("tier")),
                              float(mx0), float(mx1),
                              float(b["y0"]), float(b["y1"])))
    for key in ("connectors", "plazas"):
        for o in as_list(far.get(key)):
            if isinstance(o, dict) and all(is_num(o.get(k)) for k in ("x0", "x1", "y0", "y1")):
                rects.append(("%s:%s" % (key, o.get("id")),
                              float(o["x0"]), float(o["x1"]),
                              float(o["y0"]), float(o["y1"])))
    for key in ("ramp", "rampEast"):
        o = far.get(key)
        if not isinstance(o, dict):
            continue
        if all(is_num(o.get(k)) for k in ("x0", "x1", "y0", "y1")):
            rects.append(("%s:%s" % (key, o.get("id")),
                          float(o["x0"]), float(o["x1"]),
                          float(o["y0"]), float(o["y1"])))
        for sub in ("pad", "landing"):
            s = o.get(sub)
            if isinstance(s, dict) and all(is_num(s.get(k)) for k in ("x0", "x1", "y0", "y1")):
                rects.append(("%s:%s.%s" % (key, o.get("id"), sub),
                              float(s["x0"]), float(s["x1"]),
                              float(s["y0"]), float(s["y1"])))
    return rects


def cover_leg(leg, rects):
    """把相交走廊裁到轴向路段上，合并区间。耗时只随走廊数变化。"""
    lo, hi = leg["lo"], leg["hi"]
    spans = []
    ids = set()
    for name, x0, x1, y0, y1 in rects:
        if leg["axis"] == "x":
            start, end, low, high = x0, x1, y0, y1
        else:
            start, end, low, high = y0, y1, x0, x1
        if not low - EPS <= leg["const"] <= high + EPS:
            continue
        start, end = max(lo, start), min(hi, end)
        if start <= end:
            spans.append((start, end))
            ids.add(name)

    cursor = lo
    gaps = []
    for start, end in sorted(spans):
        if start > cursor + EPS:
            gaps.append([cursor, start])
        cursor = max(cursor, end)
    if cursor < hi - EPS:
        gaps.append([cursor, hi])
    return ids, gaps


def serve_stops(legs, stops, corridors):
    """按路线顺序推导停靠记录：路段须水平、落在站点道路走廊内、且覆盖站点 cx。"""
    derived = []
    for li, leg in enumerate(legs):
        if leg["axis"] != "x":
            continue
        hits = []
        for st in stops:
            sid = st.get("id")
            cor = corridors.get(sid)
            if cor is None:
                continue
            cx = st.get("cx")
            if not is_num(cx):
                continue
            if not (cor[0] < leg["const"] < cor[1]):
                continue
            if not (leg["lo"] - EPS <= float(cx) <= leg["hi"] + EPS):
                continue
            hits.append((float(cx), sid))
        if not hits:
            continue
        hits.sort(key=lambda t: (t[0], t[1]), reverse=(leg["dir"] == "W"))
        for cx, sid in hits:
            derived.append({"id": sid, "leg": li, "dir": leg["dir"],
                            "const": leg["const"]})
    return derived


def check_route(ctx, file, ds, far_stops, corridors):
    fnd = ctx.fnd
    far = ds.get("far") if isinstance(ds.get("far"), dict) else {}
    fc = ds.get("farChecks") if isinstance(ds.get("farChecks"), dict) else {}
    legs, closed_added, ok = build_legs(fnd, file, "对岸线", far.get("route"), True)
    total = sum(leg["length"] for leg in legs)

    fmap = far.get("map") if isinstance(far.get("map"), dict) else {}
    rects = corridor_rects(ds)
    for li, leg in enumerate(legs):
        if leg["axis"] == "x" and is_num(fmap.get("x0")) and is_num(fmap.get("x1")):
            if leg["lo"] < fmap["x0"] - EPS or leg["hi"] > fmap["x1"] + EPS:
                fnd.error("路线越界", file, "对岸线", "far.route[%d]" % leg["segs"][0],
                          "x 在 [%s, %s] 内" % (fmt(fmap["x0"]), fmt(fmap["x1"])),
                          "x 范围 [%s, %s]" % (fmt(leg["lo"]), fmt(leg["hi"])))
        ids, gaps = cover_leg(leg, rects)
        if gaps:
            fnd.error("路段未覆盖", file, "对岸线", "far.route[%d]" % leg["segs"][0],
                      "全程落在已声明的道路 / 连接道 / 坡道 / 回转场地内",
                      "未覆盖区间 %s" % jdump([[clean(g[0]), clean(g[1])] for g in gaps]))
        ctx.route_info.append({
            "index": li, "axis": leg["axis"], "const": leg["const"],
            "lo": leg["lo"], "hi": leg["hi"], "dir": leg["dir"],
            "length": leg["length"], "corridors": sorted(ids),
            "closing": leg["closing"], "segs": leg["segs"],
        })

    brects = []
    for b in as_list(far.get("buildings")):
        if isinstance(b, dict) and all(is_num(b.get(k)) for k in ("x0", "x1", "y0", "y1")):
            brects.append((str(b.get("id")), float(b["x0"]), float(b["x1"]),
                           float(b["y0"]), float(b["y1"])))
    for leg in legs:
        hits = []
        for (bid, bx0, bx1, by0, by1) in brects:
            if leg["axis"] == "x":
                if (by0 - EPS <= leg["const"] <= by1 + EPS
                        and leg["lo"] <= bx1 + EPS and leg["hi"] >= bx0 - EPS):
                    hits.append(bid)
            else:
                if (bx0 - EPS <= leg["const"] <= bx1 + EPS
                        and leg["lo"] <= by1 + EPS and leg["hi"] >= by0 - EPS):
                    hits.append(bid)
        if hits:
            fnd.error("路线穿过建筑", file, "对岸线",
                      "far.route[%d]" % leg["segs"][0], "不与任何建筑占地相交",
                      "与建筑 %s 相交" % "、".join(sorted(set(hits))))

    if not same_num(total, BASELINE_ROUTE_LEN):
        fnd.error("路线总长不符", file, "对岸线", "far.route",
                  "%d cm（基线轴向总长）" % BASELINE_ROUTE_LEN,
                  "%s cm" % fmt(total))
    if not same_num(fc.get("routeLen"), total):
        fnd.error("路线总长不符", file, "对岸线", "farChecks.routeLen",
                  "%s cm（复算）" % fmt(total), fmt(fc.get("routeLen")))

    derived = serve_stops(legs, far_stops, corridors)
    declared = far.get("stopOrder")
    d_ids = [d["id"] for d in derived]

    if not isinstance(declared, list) or not all(isinstance(x, str) for x in declared):
        fnd.error("输入字段缺失", file, "对岸线", "far.stopOrder", "字符串数组",
                  fmt(declared))
        declared = []

    if len(derived) != BASELINE_DIRECTED_RECORDS:
        fnd.error("停靠记录数不符", file, "对岸线", "far.stopOrder",
                  "%d 条有向停靠记录（基线）" % BASELINE_DIRECTED_RECORDS,
                  "由路线推导 %d 条" % len(derived))

    for sid in sorted(set(d_ids)):
        n = d_ids.count(sid)
        if n != 2:
            fnd.error("停靠记录数不符", file, sid, "far.stopOrder",
                      "推导序列中每站 2 条（去程 + 回程）", "%d 条" % n)
    for sid in sorted(set(d_ids) | set(declared)):
        nd = d_ids.count(sid)
        ns = declared.count(sid)
        if ns < nd:
            fnd.error("漏停", file, sid, "far.stopOrder", "%d 条（与推导一致）" % nd,
                      "表内 %d 条" % ns)
        elif ns > nd:
            fnd.error("多余停靠", file, sid, "far.stopOrder",
                      "%d 条（与推导一致）" % nd, "表内 %d 条" % ns)

    if d_ids != declared:
        n = min(len(d_ids), len(declared))
        k = 0
        while k < n and d_ids[k] == declared[k]:
            k += 1
        exp = d_ids[k] if k < len(d_ids) else "（序列结束）"
        act = declared[k] if k < len(declared) else "（序列结束）"
        note = ""
        if k < len(derived):
            note = "推导依据：路段 y=%s、方向 %s" % (fmt(derived[k]["const"]),
                                              derived[k]["dir"])
        fnd.error("错序", file, "对岸线", "far.stopOrder[%d]" % k, exp, act, note)
        fnd.error("错序", file, "对岸线", "far.stopOrder", jdump(d_ids),
                  jdump(declared), "完整序列对照（期望=由路线推导，实际=表内）")

    for i in range(1, len(derived)):
        if derived[i]["id"] == derived[i - 1]["id"]:
            if derived[i]["dir"] == derived[i - 1]["dir"]:
                fnd.error("错误重复", file, derived[i]["id"],
                          "far.stopOrder[%d]" % i, "调头前后方向不同",
                          "连续两次同向（%s）" % derived[i]["dir"])
            else:
                ctx.turnarounds.append({
                    "id": derived[i]["id"], "index": i,
                    "dir_in": derived[i - 1]["dir"], "dir_out": derived[i]["dir"],
                    "y_in": derived[i - 1]["const"], "y_out": derived[i]["const"],
                })
    for i in range(1, len(declared)):
        if declared[i] == declared[i - 1]:
            if not (i < len(d_ids) and d_ids[i] == d_ids[i - 1] == declared[i]):
                fnd.error("错误重复", file, declared[i], "far.stopOrder[%d]" % i,
                          "与推导一致的连续重复（合法调头）",
                          "表内连续重复但路线推导不支持")

    ctx.route_info.append({"derived": derived, "declared": declared,
                           "total": total, "closed_added": closed_added})
    return total


def check_l3(ctx, file, ds, all_stops, corridors):
    fnd = ctx.fnd
    cl = ds.get("crossLine")
    if not isinstance(cl, dict):
        fnd.error("输入字段缺失", file, "L3", "crossLine", "对象", fmt(cl))
        return
    ids = cl.get("stops")
    if not isinstance(ids, list) or not all(isinstance(x, str) for x in ids):
        fnd.error("输入字段缺失", file, "L3", "crossLine.stops", "字符串数组",
                  fmt(ids))
        return
    known = {}
    for s in all_stops:
        if isinstance(s, dict) and isinstance(s.get("id"), str):
            known[s["id"]] = s
    for sid in ids:
        if sid not in known:
            fnd.error("L3 停靠点不可达", file, sid, "crossLine.stops",
                      "两岸站点编号", "未找到该站点")
    if "ST17" in ids:
        fnd.error("L3 误增站", file, "L3", "crossLine.stops",
                  "不含 ST17（跨江线不增站）", jdump(ids))
    served = set()
    for key in ("up", "down"):
        legs, _closed, _ok = build_legs(fnd, file, "L3." + key, cl.get(key), False)
        for d in serve_stops(legs, all_stops, corridors):
            served.add(d["id"])
    for sid in ids:
        if sid in known and sid not in served:
            fnd.error("L3 停靠点不可达", file, sid, "crossLine.up/down",
                      "L3 折线经过该站的道路走廊", "未经过")
    for sid in sorted(known):
        if sid in ids:
            continue
        if sid in served:
            fnd.error("L3 误经站点", file, sid, "crossLine.up/down",
                      "不经过未列入 crossLine.stops 的站点",
                      "L3 折线经过该站道路走廊")


def check_st17_pk2(ctx, file, ds, far_stops):
    fnd = ctx.fnd
    bays = ds.get("crossBays")
    if not isinstance(bays, list):
        fnd.error("输入字段缺失", file, "PK2", "crossBays", "数组", fmt(bays))
        return
    pk2 = None
    for b in bays:
        if isinstance(b, dict) and b.get("id") == "PK2":
            pk2 = b
    if pk2 is None or not all(is_num(pk2.get(k)) for k in ("x0", "x1", "y0", "y1")):
        fnd.error("输入字段缺失", file, "PK2", "crossBays[PK2]",
                  "含有限数值的矩形", fmt(pk2))
        return
    st17 = None
    for s in far_stops:
        if isinstance(s, dict) and s.get("id") == "ST17":
            st17 = s
    if st17 is None:
        fnd.error("输入字段缺失", file, "ST17", "far.stops", "存在 ST17", "未找到")
        return
    for key in ("bay", "plat"):
        r = st17.get(key)
        field = "far.stops[ST17].%s" % key
        if not isinstance(r, dict) or not all(is_num(r.get(k)) for k in ("x0", "x1", "y0", "y1")):
            fnd.error("矩形非法", file, "ST17", field, "矩形", fmt(r))
            continue
        if not (r["y1"] > pk2["y0"] and r["y0"] < pk2["y1"]):
            fnd.warn("PK2 间隔不可判定", file, "ST17", field,
                     "与 PK2 的 y 范围重叠（可判定水平间隔）",
                     "y 范围不重叠", "无法判定水平间隔，待裁定")
            continue
        if r["x0"] < pk2["x1"] and r["x1"] > pk2["x0"]:
            fnd.error("PK2 侵入", file, "ST17", field, "与 PK2 不相交",
                      "x 范围相交（侵入 PK2）")
            continue
        gap = max(r["x0"], pk2["x0"]) - min(r["x1"], pk2["x1"])
        if not same_num(gap, BASELINE_ST17_PK2_GAP):
            fnd.error("PK2 间隔不符", file, "ST17", field,
                      "%d cm（基线）" % BASELINE_ST17_PK2_GAP, "%s cm" % fmt(gap))

    for b in bays:
        if not isinstance(b, dict) or not all(is_num(b.get(k)) for k in ("x0", "x1", "y0", "y1")):
            continue
        for st in far_stops:
            if not isinstance(st, dict):
                continue
            sid = st.get("id")
            for key in RECT_KEYS:
                r = st.get(key)
                if not isinstance(r, dict) or not all(is_num(r.get(k)) for k in ("x0", "x1", "y0", "y1")):
                    continue
                if (r["x0"] < b["x1"] and r["x1"] > b["x0"]
                        and r["y0"] < b["y1"] and r["y1"] > b["y0"]):
                    fnd.error("PK2 侵入", file, sid,
                              "far.stops[%s].%s" % (sid, key),
                              "不与车位 %s 相交" % fmt(b.get("id")),
                              "矩形相交")


def check_timing(ctx, file, ds, route_len, n_stations):
    """班距复算。车辆数无效时只跳过班距，其余独立检查继续。"""
    fnd = ctx.fnd
    if not isinstance(ds.get("farChecks"), dict):
        fnd.error("输入字段缺失", file, "对岸线", "farChecks", "对象",
                  fmt(ds.get("farChecks")))
        return
    fc = ds.get("farChecks")
    for k in ("routeLen", "loopSec", "buses", "interval"):
        if not is_num(fc.get(k)):
            fnd.error("输入字段缺失", file, "对岸线", "farChecks." + k,
                      "有限数值", fmt(fc.get(k)))
    if not is_num(route_len):
        fnd.error("输入字段缺失", file, "对岸线", "far.route",
                  "可复算的轴向总长", fmt(route_len))
        return
    loop = math.ceil(Fraction(route_len) / CRUISE_CM_PER_S
                     + Fraction(n_stations * DWELL_SEC_PER_STATION))
    if loop != BASELINE_LOOP_SEC:
        fnd.error("班距估算不符", file, "对岸线", "farChecks.loopSec",
                  "%d 秒（基线）" % BASELINE_LOOP_SEC, "%d 秒（复算）" % loop)
    if is_num(fc.get("loopSec")) and not same_num(fc.get("loopSec"), loop):
        fnd.error("班距估算不符", file, "对岸线", "farChecks.loopSec",
                  "%d 秒（复算）" % loop, fmt(fc.get("loopSec")))

    buses = fc.get("buses")
    buses_ok = (is_num(buses) and float(buses) > 0
                and float(buses) == int(float(buses)))
    if not buses_ok:
        fnd.error("车辆数非法", file, "对岸线", "farChecks.buses",
                  "正整数（车辆数必须为正）", fmt(buses))
    elif not same_num(buses, BASELINE_BUSES):
        fnd.error("班距估算不符", file, "对岸线", "farChecks.buses",
                  "%d 辆（基线）" % BASELINE_BUSES, fmt(buses))

    interval = None
    if buses_ok:
        nb = int(float(buses))
        interval = math.floor(Fraction(loop) / Fraction(nb) + Fraction(1, 2))
        if interval != BASELINE_INTERVAL:
            fnd.error("班距估算不符", file, "对岸线", "farChecks.interval",
                      "%d 秒（基线）" % BASELINE_INTERVAL,
                      "%d 秒（复算）" % interval)
        if is_num(fc.get("interval")) and not same_num(fc.get("interval"),
                                                       interval):
            fnd.error("班距估算不符", file, "对岸线", "farChecks.interval",
                      "%d 秒（复算）" % interval, fmt(fc.get("interval")))
    else:
        fnd.note("派生结果受阻", file, "对岸线", "farChecks.interval",
                 "车辆数为正整数",
                 "车辆数非法，班距无法核验；路线总长与整圈时长等独立检查继续")

    loop18 = math.ceil(Fraction(route_len) / CRUISE_CM_PER_S
                       + Fraction(BASELINE_DIRECTED_RECORDS * DWELL_SEC_PER_STATION))
    int18 = None
    if buses_ok:
        int18 = math.floor(Fraction(loop18) / Fraction(int(float(buses)))
                           + Fraction(1, 2))
    fnd.note("班距口径已确认", file, "对岸线", "farChecks.timingNote",
             "按 %d 个站点计时，每站每圈双向合计 %d 秒"
             % (n_stations, DWELL_SEC_PER_STATION),
             "表内口径 %d 站 x %d 秒 -> %d 秒 / %s 秒；未采纳口径 %d 条有向停靠记录 x %d 秒 -> %d 秒 / %s 秒"
             % (n_stations, DWELL_SEC_PER_STATION, loop, fmt(interval),
                BASELINE_DIRECTED_RECORDS, DWELL_SEC_PER_STATION, loop18,
                fmt(int18)),
             "口径已确认；18 条有向记录只描述停靠顺序。整圈时长与班距为静态估算，待引擎实测")

    note = fc.get("timingNote")
    if not isinstance(note, str) or not note.strip():
        fnd.error("输入字段缺失", file, "对岸线", "farChecks.timingNote",
                  "非空说明文字", fmt(note))
    else:
        tokens = re.findall(r"\d+(?:\.\d+)?", note)
        missing = [t for t in ("900", "7", "4") if t not in tokens]
        if missing:
            fnd.warn("班距口径参数缺失", file, "对岸线", "farChecks.timingNote",
                     "含估算参数 900 / 7 / 4", "缺少 %s" % "、".join(missing),
                     "检查器按 900 cm/s、每站 7 秒、4 车复算")
        compact = "".join(note.split())
        if not all(t in compact for t in ("按9个站点计时", "每站每圈双向合计7秒",
                                           "18条有向记录表示停靠顺序")):
            fnd.warn("班距口径待复核", file, "对岸线", "farChecks.timingNote",
                     "按 9 站计时，18 条有向记录仅表示顺序", note,
                     "计时说明与定稿措辞不一致，需人工复核")

    ctx.timing_info.append({
        "route_len": route_len, "stations": n_stations, "loop": loop,
        "buses": buses, "interval": interval, "loop18": loop18, "int18": int18,
        "declared_loop": fc.get("loopSec"), "declared_interval": fc.get("interval"),
        "declared_buses": buses, "declared_route_len": fc.get("routeLen"),
    })


def walk_len(x, y, u, v, cx, cy):
    """轴向折线长度：cy 严格介于 y 与 v 之间时经斑马线中心线，否则直连。"""
    lo, hi = (y, v) if y <= v else (v, y)
    if lo < cy < hi:
        return abs(x - cx) + abs(u - cx) + abs(y - v)
    return abs(x - u) + abs(y - v)


def walk_candidates(fnd, file, ds, bank, st, f_src):
    """北岸按 M10 任务书固定 B09–B12 并实时读门点；对岸取同层且有 door 的建筑。

    S0 另含两处栈桥岸端中点，S1 另含索道锚点。
    """
    cands = {}
    sid = st.get("id")
    tier = st.get("tier")
    if bank == "north":
        found = {}
        for b in as_list(ds.get("buildings")):
            if isinstance(b, dict) and b.get("id") in NORTH_WALK_CANDIDATE_IDS:
                found.setdefault(b.get("id"), []).append(b)
        for bid in NORTH_WALK_CANDIDATE_IDS:
            hits = found.get(bid)
            if not hits:
                fnd.error("候选目标缺失", file, sid, "buildings[%s]" % bid,
                          "存在指定候选建筑 %s" % bid, "未找到")
                continue
            if len(hits) > 1:
                fnd.error("重复编号", file, sid, "buildings[%s].id" % bid,
                          "唯一编号", "出现 %d 次" % len(hits))
            b = hits[0]
            if not same_num(b.get("tier"), tier):
                fnd.error("候选层级不符", file, sid, "buildings[%s].tier" % bid,
                          fmt(tier), fmt(b.get("tier")),
                          "指定候选必须与站点同层")
                continue
            door = b.get("door")
            if door is None:
                fnd.error("候选门点缺失", file, sid, "buildings[%s].door" % bid,
                          "门点 [x, y]", fmt(door))
                continue
            if not (isinstance(door, list) and len(door) >= 2
                    and is_num(door[0]) and is_num(door[1])):
                fnd.error("门点非法", file, sid, "buildings[%s].door" % bid,
                          "门点 [x, y]", fmt(door))
                continue
            cands[bid] = ((float(door[0]), float(door[1])), b.get("name"),
                          "指定候选建筑门点")
        return cands

    def add_candidate(obj, path, point, kind):
        tid = obj.get("id")
        if not isinstance(tid, str) or not tid.strip():
            fnd.error("候选编号非法", file, sid, path + ".id", "非空字符串", fmt(tid))
        elif tid in cands:
            fnd.error("重复编号", file, sid, path + ".id", "唯一候选编号", tid)
        else:
            cands[tid] = (point, obj.get("name"), kind)

    far = ds.get("far") if isinstance(ds.get("far"), dict) else {}
    for i, b in enumerate(as_list(far.get("buildings"))):
        if not isinstance(b, dict):
            continue
        if not same_num(b.get("tier"), tier):
            continue
        door = b.get("door")
        if door is None:
            continue
        if not (isinstance(door, list) and len(door) >= 2
                and is_num(door[0]) and is_num(door[1])):
            fnd.error("门点非法", file, sid, "far.buildings[%d].door" % i,
                      "门点 [x, y]", fmt(door))
            continue
        add_candidate(b, "far.buildings[%d]" % i, (float(door[0]), float(door[1])),
                      "同层建筑门点")
    fmap = far.get("map") if isinstance(far.get("map"), dict) else {}
    shore = fmap.get("y1")
    if same_num(tier, 0):
        for key, sub in (("pier", "gangway"), ("fishing", "pier")):
            o = far.get(key)
            if not isinstance(o, dict):
                fnd.error("输入字段缺失", file, sid, "far." + key, "对象", fmt(o))
                continue
            r = o.get(sub)
            if not isinstance(r, dict) or not all(is_num(r.get(k)) for k in ("x0", "x1", "y0", "y1")):
                fnd.error("矩形非法", file, sid, "far.%s.%s" % (key, sub),
                          "矩形", fmt(r))
                continue
            if not is_num(shore):
                fnd.error("输入字段缺失", file, sid, "far.map.y1", "有限数值",
                          fmt(shore))
                continue
            if not (same_num(r["y0"], shore) or same_num(r["y1"], shore)):
                fnd.error("走廊不可判定", file, sid, "far.%s.%s" % (key, sub),
                          "一端位于岸线 y=%s" % fmt(shore),
                          "y 范围 %s" % jdump([r["y0"], r["y1"]]),
                          "岸端不可判定")
                continue
            add_candidate(o, "far." + key, (r["x0"] / 2.0 + r["x1"] / 2.0, float(shore)),
                          "栈桥岸端中点")
    elif same_num(tier, 1):
        o = far.get("cableStation")
        a = o.get("anchor") if isinstance(o, dict) else None
        if not (isinstance(a, list) and len(a) >= 2 and is_num(a[0]) and is_num(a[1])):
            fnd.error("输入字段缺失", file, sid, "far.cableStation.anchor",
                      "[x, y, ...]", fmt(a))
        else:
            add_candidate(o, "far.cableStation", (float(a[0]), float(a[1])),
                          "索道锚点平面坐标")
    return cands


def check_walk_station(ctx, file, ds, bank, st, row, f_src, f_row):
    fnd = ctx.fnd
    sid = st.get("id")
    for k in ("plat", "ret", "cross"):
        if not rect_ok(st.get(k)):
            fnd.error("矩形非法", file, sid, f_src + "." + k, "矩形", fmt(st.get(k)))
            return 0
    pc = rect_center(st["plat"])
    rc = rect_center(st["ret"])
    cc = rect_center(st["cross"])
    cands = walk_candidates(fnd, file, ds, bank, st, f_src)
    if not cands:
        fnd.error("候选集为空", file, sid, f_src, "至少 1 个候选目标", "0 个")
        return 0

    scored = []
    for tid, (pt, nm, kind) in cands.items():
        up = walk_len(pc[0], pc[1], pt[0], pt[1], cc[0], cc[1])
        dn = walk_len(rc[0], rc[1], pt[0], pt[1], cc[0], cc[1])
        scored.append({"id": tid, "min": min(up, dn), "up": up, "down": dn,
                       "name": nm, "kind": kind, "pt": pt})
    scored.sort(key=lambda d: (d["min"], d["id"]))
    by_id = dict((d["id"], d) for d in scored)

    near = row.get("near")
    if not isinstance(near, list):
        fnd.error("输入字段缺失", file, sid, f_row + ".near", "数组", fmt(near))
        return 0
    if len(near) != NEAR_PER_STATION:
        fnd.error("目标数不符", file, sid, f_row + ".near",
                  "%d 个目标" % NEAR_PER_STATION, "%d 个" % len(near))

    seen = {}
    for i, n in enumerate(near):
        if not isinstance(n, dict) or not isinstance(n.get("id"), str):
            fnd.error("输入字段缺失", file, sid, "%s.near[%d]" % (f_row, i),
                      "含字符串 id 的对象", fmt(n))
            continue
        seen.setdefault(n["id"], []).append(i)
    for tid, idxs in sorted(seen.items()):
        if len(idxs) > 1:
            fnd.error("重复目标", file, sid, "%s.near[%s]" % (f_row, tid),
                      "目标不重复", "出现 %d 次，位置 %s" % (len(idxs), idxs))

    if len(scored) >= NEAR_PER_STATION:
        m4 = scored[NEAR_PER_STATION - 1]["min"]
        must = [d["id"] for d in scored if d["min"] < m4]
        tie = [d["id"] for d in scored if d["min"] == m4]
    else:
        must = [d["id"] for d in scored]
        tie = []
    if len(must) < NEAR_PER_STATION and len(must) + len(tie) > NEAR_PER_STATION:
        fnd.warn("第四名并列", file, sid, f_row + ".near", "第四名唯一",
                 "第四名同分候选：%s" % "、".join(tie),
                 "并列不判失败，列出候选")

    row_ids = [n["id"] for n in near if isinstance(n, dict) and isinstance(n.get("id"), str)]
    for tid in must:
        if tid not in row_ids:
            fnd.error("漏选目标", file, sid, "%s.near[%s]" % (f_row, tid),
                      "入选（min=%s）" % fmt(by_id[tid]["min"]), "未列入")
    if len(row_ids) < NEAR_PER_STATION:
        for tid in tie:
            if tid not in row_ids:
                fnd.error("漏选目标", file, sid, "%s.near[%s]" % (f_row, tid),
                          "入选（min=%s，并列候选）" % fmt(by_id[tid]["min"]),
                          "未列入")
    for tid in row_ids:
        if tid not in must and tid not in tie:
            if tid in by_id:
                fnd.error("选错目标", file, sid, "%s.near[%s]" % (f_row, tid),
                          "不入选（min=%s）" % fmt(by_id[tid]["min"]), "已列入")
            else:
                fnd.error("选错目标", file, sid, "%s.near[%s]" % (f_row, tid),
                          "属于候选集 %s" % jdump(sorted(cands)), "不在候选集内")

    prev = None
    for i, n in enumerate(near):
        if not isinstance(n, dict) or not isinstance(n.get("id"), str):
            continue
        d = by_id.get(n["id"])
        if d is None:
            continue
        if prev is not None and d["min"] < prev - EPS:
            fnd.error("排序不符", file, sid, "%s.near[%d]" % (f_row, i),
                      "按 min(up,down) 不减排序",
                      "本项 min=%s 小于前一项 min=%s" % (fmt(d["min"]), fmt(prev)))
        prev = d["min"]

    values = 0
    for n in near:
        if not isinstance(n, dict) or not isinstance(n.get("id"), str):
            continue
        tid = n["id"]
        d = by_id.get(tid)
        if d is None:
            continue
        f_n = "%s.near[%s]" % (f_row, tid)
        up = n.get("up")
        dn = n.get("down")
        if not (is_num(up) and is_num(dn)):
            fnd.error("距离偏差", file, sid, f_n, "有限数值 up / down",
                      "%s / %s" % (fmt(up), fmt(dn)))
            continue
        swapped = (same_num(up, d["down"]) and same_num(dn, d["up"])
                   and not same_num(up, d["up"]))
        if swapped:
            fnd.error("方向颠倒", file, sid, f_n,
                      "up=%s（自 plat 中心）、down=%s（自 ret 中心）"
                      % (fmt(d["up"]), fmt(d["down"])),
                      "up=%s、down=%s" % (fmt(up), fmt(dn)))
        else:
            if not same_num(up, d["up"]):
                fnd.error("距离偏差", file, sid, f_n + ".up", fmt(d["up"]), fmt(up))
            if not same_num(dn, d["down"]):
                fnd.error("距离偏差", file, sid, f_n + ".down", fmt(d["down"]),
                          fmt(dn))
        check_near_name(fnd, file, sid, tid, f_n + ".name",
                        d["name"], n.get("name"))
        values += 2
        ctx.walk_rows.append({
            "station": sid, "target": tid, "name": d["name"], "kind": d["kind"],
            "pt": d["pt"], "up": d["up"], "down": d["down"], "min": d["min"],
            "row_up": up, "row_down": dn,
            "match": same_num(up, d["up"]) and same_num(dn, d["down"]),
        })
    return values


def build_id_index(obj, skip=()):
    index = {}

    def walk(node, path):
        if isinstance(node, dict):
            if isinstance(node.get("id"), str):
                index.setdefault(node["id"], []).append((path, node))
            for k, v in node.items():
                if k in skip:
                    continue
                walk(v, path + "/" + k)
        elif isinstance(node, list):
            for i, v in enumerate(node):
                walk(v, path + "[%d]" % i)

    if isinstance(obj, dict):
        walk(obj, "")
    return index


def check_near_locatable(ctx, file, ds, bank, rows, p_row):
    fnd = ctx.fnd
    if bank == "north":
        root = dict((k, v) for k, v in ds.items() if k not in ("checks", "far", "farChecks"))
        index = build_id_index(root)
    else:
        index = build_id_index(ds.get("far"))
    for r in rows:
        if not isinstance(r, dict) or not isinstance(r.get("id"), str):
            continue
        sid = r["id"]
        near = r.get("near")
        if not isinstance(near, list):
            fnd.error("输入字段缺失", file, sid, "%s[%s].near" % (p_row, sid),
                      "数组", fmt(near))
            continue
        for i, n in enumerate(near):
            if not isinstance(n, dict) or not isinstance(n.get("id"), str):
                fnd.error("输入字段缺失", file, sid,
                          "%s[%s].near[%d]" % (p_row, sid, i),
                          "含字符串 id 的对象", fmt(n))
                continue
            tid = n["id"]
            hits = index.get(tid)
            if not hits:
                fnd.error("目标不可定位", file, sid,
                          "%s[%s].near[%s]" % (p_row, sid, tid),
                          "可在本岸数据中定位的对象编号", "未找到")
                continue
            src = hits[0][1]
            check_near_name(fnd, file, sid, tid,
                            "%s[%s].near[%s].name" % (p_row, sid, tid),
                            src.get("name"), n.get("name"))


def bld_view(lst):
    out = []
    for b in as_list(lst):
        if isinstance(b, dict):
            out.append({"id": b.get("id"), "name": b.get("name"),
                        "tier": b.get("tier"), "door": b.get("door")})
    return out


def build_view(ds):
    """抽取公交相关字段，供两份输入互相比较（不对整份 JSON 求相等）。"""
    if not isinstance(ds, dict):
        return ds
    v = {}
    meta = ds.get("meta") if isinstance(ds.get("meta"), dict) else {}
    v["meta.version"] = meta.get("version")
    v["meta.title"] = meta.get("title")
    v["stops"] = ds.get("stops")
    ck = ds.get("checks") if isinstance(ds.get("checks"), dict) else {}
    v["checks.stopRows"] = ck.get("stopRows")
    v["checks.stops"] = ck.get("stops")
    v["checks.walkNote"] = ck.get("walkNote")
    far = ds.get("far") if isinstance(ds.get("far"), dict) else {}
    for k in ("stops", "route", "stopOrder", "stopOrderNote", "pier", "fishing",
              "cableStation", "map", "river", "tiers", "bands", "connectors",
              "ramp", "rampEast", "plazas"):
        v["far." + k] = far.get(k)
    fc = ds.get("farChecks") if isinstance(ds.get("farChecks"), dict) else {}
    for k in ("stopRows", "stops", "routeLen", "loopSec", "buses", "interval",
              "timingNote", "walkNote"):
        v["farChecks." + k] = fc.get(k)
    v["crossBays"] = ds.get("crossBays")
    v["crossLine"] = ds.get("crossLine")
    v["buildings"] = bld_view(ds.get("buildings"))
    v["far.buildings"] = bld_view(far.get("buildings"))
    loc = {}
    for key in ("park", "angler", "deck", "pier", "cable"):
        o = ds.get(key)
        if isinstance(o, dict):
            rec = {"id": o.get("id"), "name": o.get("name")}
            for k in ("x0", "x1", "y0", "y1", "entry", "anchor", "boat"):
                if k in o:
                    rec[k] = o[k]
            loc[key] = rec
    v["northLocators"] = loc
    return v


def values_equal(a, b):
    if isinstance(a, bool) != isinstance(b, bool):
        return False
    if is_num(a) and is_num(b):
        return float(a) == float(b)
    if isinstance(a, (dict, list)) or isinstance(b, (dict, list)):
        return False
    return a == b


def diff_views(fnd, file, va, vb):
    def rec(a, b, path):
        if isinstance(a, dict) and isinstance(b, dict):
            for k in sorted(set(a) | set(b)):
                if k not in a:
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              path + "." + k, "完整版存在该字段", "原图缺失")
                elif k not in b:
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              path + "." + k, "原图存在该字段", "完整版缺失")
                else:
                    rec(a[k], b[k], path + "." + k)
            return
        if isinstance(a, list) and isinstance(b, list):
            a_ids = [x.get("id") for x in a
                     if isinstance(x, dict) and isinstance(x.get("id"), str)]
            b_ids = [x.get("id") for x in b
                     if isinstance(x, dict) and isinstance(x.get("id"), str)]
            if (a_ids and len(a_ids) == len(a) and len(b_ids) == len(b)
                    and len(set(a_ids)) == len(a_ids)
                    and len(set(b_ids)) == len(b_ids)):
                am = dict((x["id"], x) for x in a)
                bm = dict((x["id"], x) for x in b)
                for k in sorted(set(am) | set(bm)):
                    if k not in am:
                        fnd.error("输入字段不一致", file, "两份输入比较",
                                  "%s[%s]" % (path, k), "完整版存在该元素", "原图缺失")
                    elif k not in bm:
                        fnd.error("输入字段不一致", file, "两份输入比较",
                                  "%s[%s]" % (path, k), "原图存在该元素", "完整版缺失")
                    else:
                        rec(am[k], bm[k], "%s[%s]" % (path, k))
                if a_ids != b_ids:
                    fnd.warn("顺序差异", file, "两份输入比较", path,
                             "元素顺序一致", "顺序不同",
                             "按 id 匹配，不按位置，不判失败")
                return
            n = max(len(a), len(b))
            for i in range(n):
                if i >= len(a):
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              "%s[%d]" % (path, i), "完整版存在该元素", "原图缺失")
                elif i >= len(b):
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              "%s[%d]" % (path, i), "原图存在该元素", "完整版缺失")
                else:
                    rec(a[i], b[i], "%s[%d]" % (path, i))
            return
        if not values_equal(a, b):
            fnd.error("输入字段不一致", file, "两份输入比较", path, fmt(a),
                      fmt(b), "期望=原图，实际=完整版")

    rec(va, vb, "" if isinstance(va, dict) and isinstance(vb, dict) else "<root>")


def check_dataset(ctx, file, ds):
    fnd = ctx.fnd
    if not isinstance(ds, dict):
        fnd.error("输入结构", file, "整份输入", "<root>", "JSON 对象", fmt(ds))
        return
    ctx.out("")
    ctx.out("---- 输入：%s ----" % file)

    check_meta(ctx, file, ds)
    for obj, key in ((ds, "buildings"), (ds.get("far"), "far.buildings")):
        if isinstance(obj, dict) and not isinstance(obj.get("buildings"), list):
            fnd.error("字段类型错误" if "buildings" in obj else "输入字段缺失",
                      file, "建筑", key, "数组", fmt(obj.get("buildings")))

    far = ds.get("far") if isinstance(ds.get("far"), dict) else {}
    ck = ds.get("checks") if isinstance(ds.get("checks"), dict) else {}
    fc = ds.get("farChecks") if isinstance(ds.get("farChecks"), dict) else {}
    if not isinstance(ds.get("checks"), dict):
        fnd.error("输入字段缺失", file, "北岸", "checks", "对象",
                  fmt(ds.get("checks")))
    if not isinstance(ds.get("far"), dict):
        fnd.error("输入字段缺失", file, "对岸", "far", "对象", fmt(ds.get("far")))
    north_src = ds.get("stops")
    far_src = far.get("stops")
    north_rows = ck.get("stopRows")
    far_rows = fc.get("stopRows")

    north_ids = set()
    if isinstance(north_src, list):
        north_ids = set(s.get("id") for s in north_src
                        if isinstance(s, dict) and isinstance(s.get("id"), str))
    far_ids = set()
    if isinstance(far_src, list):
        far_ids = set(s.get("id") for s in far_src
                      if isinstance(s, dict) and isinstance(s.get("id"), str))

    ctx.out("[1] 站表核对（北岸 %d 站 / 对岸 %d 站）"
            % (BASELINE_NORTH_STOPS, BASELINE_FAR_STOPS))
    tiers_n = legal_tiers(fnd, file, ds, "north")
    tiers_f = legal_tiers(fnd, file, ds, "far")
    ok_n, map_n = check_bank_table(ctx, file, "north", north_src, north_rows,
                                   far_ids, ck.get("stops"), "stops" in ck,
                                   "checks.stops", tiers_n)
    ok_f, map_f = check_bank_table(ctx, file, "far", far_src, far_rows,
                                   north_ids, fc.get("stops"), "stops" in fc,
                                   "farChecks.stops", tiers_f)

    corridors = {}
    all_stops = []
    for bank, src, p_src, ok_map in (("north", north_src, "stops", ok_n),
                                     ("far", far_src, "far.stops", ok_f)):
        if not isinstance(src, list):
            continue
        for st in src:
            if not isinstance(st, dict) or not isinstance(st.get("id"), str):
                continue
            sid = st["id"]
            all_stops.append(st)
            f_src = "%s[%s]" % (p_src, sid)
            cor = stop_corridor(fnd, file, st, f_src)
            if cor is None:
                continue
            corridors[sid] = cor
            if "roadS" in st and not same_num(st.get("roadS"), cor[0]):
                fnd.error("字段不符", file, sid, f_src + ".roadS", fmt(cor[0]),
                          fmt(st.get("roadS")), "应等于港湾与下车点的 y 间隙下界")
            if "roadN" in st and not same_num(st.get("roadN"), cor[1]):
                fnd.error("字段不符", file, sid, f_src + ".roadN", fmt(cor[1]),
                          fmt(st.get("roadN")), "应等于港湾与下车点的 y 间隙上界")
            cr = st.get("cross")
            if isinstance(cr, dict) and all(is_num(cr.get(k)) for k in ("y0", "y1")):
                if not (same_num(cr["y0"], cor[0]) and same_num(cr["y1"], cor[1])):
                    fnd.error("矩形不符", file, sid, f_src + ".cross",
                              "y 范围 [%s, %s]（横跨车行道）" % (fmt(cor[0]), fmt(cor[1])),
                              "y 范围 [%s, %s]" % (fmt(cr["y0"]), fmt(cr["y1"])))
            if not is_num(st.get("cx")):
                fnd.error("输入字段缺失", file, sid, f_src + ".cx", "有限数值",
                          fmt(st.get("cx")))
            bands = far.get("bands") if isinstance(far.get("bands"), list) else []
            if bank == "far":
                match_road_band(fnd, file, sid, f_src, st.get("tier"), cor, bands)
            ctx.station_rows.append({
                "file": file, "bank": bank, "id": sid, "name": st.get("name"),
                "tier": st.get("tier"), "term": st.get("term", False),
                "side": st.get("side"), "plat": safe_center(st.get("plat")),
                "ret": safe_center(st.get("ret")),
                "bay": safe_tuple(st.get("bay")),
                "cross": safe_tuple(st.get("cross")),
                "ok": ok_map.get(sid),
            })

    for row in ctx.station_rows:
        if row["file"] != file:
            continue
        ctx.out("  %-5s %-12s tier=%s term=%s side=%s plat=%s ret=%s bay=%s cross=%s 站表=%s"
                % (row["id"], fmt(row["name"]), fmt(row["tier"]),
                   fmt(row["term"]), fmt(row["side"]) if row["side"] is not None else "-",
                   jdump(row["plat"]), jdump(row["ret"]), jdump(row["bay"]),
                   jdump(row["cross"]), "一致" if row["ok"] else "不一致"))

    ctx.out("[2] 线路与停靠顺序（far.route 闭合后复算）")
    far_stops = [s for s in as_list(far_src)
                 if isinstance(s, dict) and isinstance(s.get("id"), str)]
    route_before = len(ctx.route_info)
    turn_before = len(ctx.turnarounds)
    route_len = check_route(ctx, file, ds, far_stops, corridors)
    for item in ctx.route_info[route_before:]:
        if "derived" in item:
            continue
        fixed = "y" if item["axis"] == "x" else "x"
        along = "沿 x 行进" if item["axis"] == "x" else "沿 y 行进"
        ctx.out("  路段 %2d  %s=%-7s（%s）范围 [%s, %s] 方向 %s 长 %s cm%s 走廊 %s"
                % (item["index"], fixed, fmt(item["const"]), along,
                   fmt(item["lo"]), fmt(item["hi"]), item["dir"],
                   fmt(item["length"]), "（闭合段）" if item["closing"] else "",
                   "、".join(item["corridors"]) if item["corridors"] else "无"))
    tail = (ctx.route_info[-1] if len(ctx.route_info) > route_before
            and "derived" in ctx.route_info[-1] else None)
    if tail:
        ctx.out("  轴向总长（复算）= %s cm" % fmt(tail["total"]))
        ctx.out("  推导停靠序列 = %s" % jdump([d["id"] for d in tail["derived"]]))
        ctx.out("  表内停靠序列 = %s" % jdump(tail["declared"]))
        ctx.out("  合法调头重复 = %s"
                % ("、".join("%s(%s->%s)" % (t["id"], t["dir_in"], t["dir_out"])
                             for t in ctx.turnarounds[turn_before:]) or "无"))

    ctx.out("[3] 跨江线 L3")
    check_l3(ctx, file, ds, all_stops, corridors)

    ctx.out("[4] ST17 与 PK2")
    check_st17_pk2(ctx, file, ds, far_stops)

    ctx.out("[5] 班距估算")
    n_stations = len(far_stops)
    if n_stations != BASELINE_FAR_STOPS:
        fnd.error("站数不符", file, "对岸", "far.stops",
                  "%d 个站点（基线）" % BASELINE_FAR_STOPS, "%d 个" % n_stations)
    t_before = len(ctx.timing_info)
    check_timing(ctx, file, ds, route_len, n_stations)
    if len(ctx.timing_info) > t_before:
        t = ctx.timing_info[t_before]
        ctx.out("  复算：%s cm / %d cm/s + %d 站 x %d s -> ceil = %d 秒；%s 车 -> %s 秒一班"
                % (fmt(t["route_len"]), CRUISE_CM_PER_S, t["stations"],
                   DWELL_SEC_PER_STATION, t["loop"], fmt(t["buses"]),
                   fmt(t["interval"])))
        ctx.out("  表内：routeLen=%s loopSec=%s buses=%s interval=%s"
                % (fmt(t["declared_route_len"]), fmt(t["declared_loop"]),
                   fmt(t["declared_buses"]), fmt(t["declared_interval"])))
        ctx.out("  替代口径（18 条有向记录 x 7 秒）：%d 秒 / %s 秒一班"
                % (t["loop18"], fmt(t["int18"])))

    ctx.out("[6] 步行距离复算（11 站 x 4 目标 x 2 方向）")
    values = 0
    before = len(ctx.walk_rows)
    for sid in WALK_STATIONS:
        bank = None
        st = None
        row = None
        if sid in map_n:
            bank = "north"
            st = north_src[map_n[sid][0]]
            p_src = "stops"
            p_row = "checks.stopRows"
            if isinstance(north_rows, list):
                for r in north_rows:
                    if isinstance(r, dict) and r.get("id") == sid:
                        row = r
                        break
        elif sid in map_f:
            bank = "far"
            st = far_src[map_f[sid][0]]
            p_src = "far.stops"
            p_row = "farChecks.stopRows"
            if isinstance(far_rows, list):
                for r in far_rows:
                    if isinstance(r, dict) and r.get("id") == sid:
                        row = r
                        break
        if st is None or row is None:
            fnd.error("输入字段缺失", file, sid, "stops/stopRows",
                      "站点与站表行同时存在", "站点=%s 行=%s"
                      % ("有" if st is not None else "无",
                         "有" if row is not None else "无"))
            continue
        values += check_walk_station(ctx, file, ds, bank, st, row,
                                     "%s[%s]" % (p_src, sid),
                                     "%s[%s]" % (p_row, sid))
    for item in ctx.walk_rows[before:]:
        ctx.out("  %-5s %-5s %-14s 目标%s up=%-6s down=%-6s min=%-6s 表内 up=%-6s down=%-6s %s"
                % (item["station"], item["target"], fmt(item["name"]),
                   jdump(item["pt"]), fmt(item["up"]), fmt(item["down"]),
                   fmt(item["min"]), fmt(item["row_up"]), fmt(item["row_down"]),
                   "一致" if item["match"] else "不一致"))
    ctx.out("  本输入实算距离值 = %d 项（要求 %d 项）" % (values, WALK_VALUE_TOTAL))
    if values != WALK_VALUE_TOTAL:
        fnd.error("目标数不符", file, "步行距离", "checks/farChecks.stopRows",
                  "%d 项距离值" % WALK_VALUE_TOTAL, "%d 项" % values)

    ctx.out("[7] 其余北岸站 near 目标可定位性")
    rest = [r for r in as_list(north_rows)
            if isinstance(r, dict) and r.get("id") not in WALK_STATIONS]
    check_near_locatable(ctx, file, ds, "north", rest, "checks.stopRows")
    ctx.out("  已核对 %d 行的 near 引用" % len(rest))


def resolve_root(arg_root):
    if arg_root:
        return Path(arg_root)
    here = Path(__file__).resolve()
    cands = []
    if len(here.parents) >= 3:
        cands.append(here.parents[2])
    cands.append(Path.cwd())
    for c in cands:
        if (c / REL_ORIGINAL).is_file() and (c / REL_FULL).is_file():
            return c
    return cands[0]


def sha256_of(path):
    h = hashlib.sha256()
    with open(str(path), "rb") as fh:
        while True:
            chunk = fh.read(1 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def load_json(path):
    with open(str(path), "r", encoding="utf-8") as fh:
        return json.load(fh)


def print_findings(ctx, level, title):
    ctx.out("")
    ctx.out("==== %s ====" % title)
    items = [it for it in ctx.fnd.items if it["level"] == level]
    if not items:
        ctx.out("  （无）")
        return
    for it in items:
        ctx.out("[%s] %s | 文件=%s | 目标=%s | 字段=%s"
                % (it["level"], it["kind"], it["file"], it["target"], it["field"]))
        ctx.out("        期望: %s" % it["expected"])
        ctx.out("        实际: %s" % it["actual"])
        if it["note"]:
            ctx.out("        说明: %s" % it["note"])


def main(argv=None):
    try:
        sys.stdout.reconfigure(encoding="utf-8")
        sys.stderr.reconfigure(encoding="utf-8")
    except (AttributeError, ValueError, OSError):
        pass

    parser = argparse.ArgumentParser(
        prog="check_transit.py",
        description="M11 公交站表与步行距离独立校验（只读）",
        allow_abbrev=False)
    parser.add_argument("--root", default=None,
                        help="仓库根目录或副本根目录；缺省时从脚本位置推导")
    args = parser.parse_args(argv)

    root = resolve_root(args.root)
    path_a = root / REL_ORIGINAL
    path_b = root / REL_FULL

    ctx = Ctx()
    ctx.out("==== M11 公交站表与步行距离独立校验 ====")
    ctx.out("交接基线（M11 任务包）：%s" % BASELINE_COMMIT)
    ctx.out("本检查器不读取 git，也不调用任何外部程序。")
    ctx.out("根目录：%s" % root)

    for rel, path in ((REL_ORIGINAL, path_a), (REL_FULL, path_b)):
        if not path.is_file():
            sys.stderr.write("读取失败：%s 不存在\n" % path)
            ctx.out("退出码：2")
            return 2
        try:
            digest = sha256_of(path)
        except OSError as exc:
            sys.stderr.write("读取失败：%s（%s）\n" % (path, exc))
            ctx.out("退出码：2")
            return 2
        ctx.out("输入 %s" % rel)
        ctx.out("  SHA-256 %s" % digest)

    try:
        ds_a = load_json(path_a)
        ds_b = load_json(path_b)
    except (OSError, ValueError) as exc:
        sys.stderr.write("JSON 解析失败：%s\n" % exc)
        ctx.out("退出码：2")
        return 2

    meta_a = ds_a.get("meta") if isinstance(ds_a, dict) and isinstance(ds_a.get("meta"), dict) else {}
    meta_b = ds_b.get("meta") if isinstance(ds_b, dict) and isinstance(ds_b.get("meta"), dict) else {}
    ctx.out("版本：原图 version=%s；完整版 version=%s"
            % (fmt(meta_a.get("version")), fmt(meta_b.get("version"))))
    ctx.out("标题：原图 %s" % fmt(meta_a.get("title")))
    ctx.out("标题：完整版 %s" % fmt(meta_b.get("title")))

    check_dataset(ctx, REL_ORIGINAL, ds_a)
    check_dataset(ctx, REL_FULL, ds_b)

    ctx.out("")
    ctx.out("---- 两份输入公交相关字段比较 ----")
    diff_views(ctx.fnd, REL_FULL, build_view(ds_a), build_view(ds_b))
    ctx.out("  比较范围：stops、far.stops、checks.stopRows、farChecks.stopRows、"
            "far.route、far.stopOrder、far.pier、far.fishing、far.cableStation、"
            "crossBays、crossLine、far.bands、far.connectors、far.ramp、far.rampEast、"
            "far.plazas、班距字段、建筑 id/name/tier/door、北岸 near 目标定位对象。")
    ctx.out("  不对整份 JSON 求相等；店主、室内功能、摆件等非公交字段不参与比较。")

    print_findings(ctx, "ERROR", "错误清单（ERROR）")
    print_findings(ctx, "WARN", "待裁定（WARN，不影响退出码）")
    print_findings(ctx, "说明", "已确认口径与显示名（说明，不影响退出码）")

    ctx.out("")
    ctx.out("==== 未验证项 ====")
    for s in UNVERIFIED_ITEMS:
        ctx.out("  - %s" % s)

    n_err = ctx.fnd.count("ERROR")
    n_warn = ctx.fnd.count("WARN")
    n_note = ctx.fnd.count("说明")
    ctx.out("")
    ctx.out("==== 结论 ====")
    ctx.out("ERROR %d 项，WARN %d 项，说明 %d 项，未验证项 %d 条"
            % (n_err, n_warn, n_note, len(UNVERIFIED_ITEMS)))
    ctx.out("结论：%s" % ("通过" if n_err == 0 else "失败"))
    ctx.out("退出码：%d" % (0 if n_err == 0 else 1))
    return 0 if n_err == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
