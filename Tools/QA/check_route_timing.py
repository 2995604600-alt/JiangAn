#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M12 北岸线与跨江线 L3 的线路几何与计时独立复核（只读检查器）。

只使用 Python 标准库。不导入、不调用任何合并脚本或其他外部程序来计算期望值。
折线长度、路段方向、停靠序列、停靠侧别、首尾间距与班距都由本检查器从输入自身
推导；初版设计文档写明的参数只作为带出处的对照值，不参与复算。不写任何输入文件。

诊断分三级：ERROR（数据不一致或结构错误）、WARN（待裁定）、说明（已核对一致或
仅作记录）。只有 ERROR 影响退出码。

退出码：
    0  已执行的确定性检查全部通过
    1  合法 JSON 内的数据不一致或结构错误（存在 ERROR）
    2  参数、文件读取或 JSON 解析错误

用法：
    python -X utf8 Tools/QA/check_route_timing.py [--root <仓库根目录>]
"""

import argparse
import hashlib
import json
import math
import sys
from fractions import Fraction
from pathlib import Path

REL_ORIGINAL = "ArtPreviews/MapDesign/地图摆放数据.json"
REL_FULL = "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json"

BASELINE_COMMIT = "f7d9eea5bfc0923b51143b91e466948be4e19b73"

NORTH_IDS = ("ST0", "ST1", "ST2", "ST3", "ST4", "ST5", "ST6", "ST7", "ST8")
FAR_IDS = ("ST9", "ST10", "ST11", "ST12", "ST13", "ST14", "ST15", "ST16",
           "ST17")
# 按初版 4.2–4.3 的站位与方向建立对照，实际序列仍由 serve 逐段推导。
NORTH_UP = ("ST0", "ST1", "ST2", "ST3", "ST4", "ST6", "ST5", "ST7", "ST8")
L3_UP = ("ST4", "ST10", "ST9")
MISSING = object()
L3_FORBIDDEN = ("ST17",)
EPS = 1e-9

# 初版设计文档写明的对照值。出处写在 DOC_SRC 里，命中只作说明，偏离记为待裁定。
ACCEL_DECEL_SEC = Fraction(3, 2)
DOC_SRC = {
    "north.cruise": "初版 4.1 车辆方案、4.3 公交线路",
    "north.dwell": "初版 4.3 公交线路",
    "north.buses": "初版 4.1 车辆方案、4.3 公交线路",
    "north.routeLen": "初版 4.3 公交线路",
    "north.oneWay": "初版 4.3 公交线路",
    "north.headway": "初版 4.3 公交线路",
    "north.accelDecel": "初版 4.3 公交线路（进出站加减速各约 1.5 秒，数据中无此字段）",
    "l3.length": "初版 10.4 跨江公交线 L3",
    "l3.turnaround": "初版 10.4 跨江公交线 L3",
    "l3.loopSec": "初版 10.4 跨江公交线 L3",
    "l3.buses": "初版 4.1 车辆方案、10.4 跨江公交线 L3",
    "l3.interval": "初版 10.4 跨江公交线 L3",
    "l3.fare": "初版 4.1 车辆方案、10.4 跨江公交线 L3",
    "l3.hours": "初版 4.1 车辆方案、10.4 跨江公交线 L3",
    "l3.upLen": "初版 10.4 跨江公交线 L3",
    "l3.downLen": "初版 10.4 跨江公交线 L3",
}
DOC_NORTH = {"cruise": 900, "dwell": 4, "buses": 4, "routeLen": 31100,
             "oneWay": 84, "headway": 42}
DOC_L3 = {"length": 27100, "turnaround": 800, "loopSec": 72, "buses": 2,
          "interval": 36, "fare": 2, "hours": "06:00–23:00",
          "upLen": 13150, "downLen": 13150}

UNVERIFIED_ITEMS = [
    "本检查器不读取 git；实际读取的提交号由核验报告另行记录。",
    "北岸线与 L3 的整圈时长、班距均为静态估算，不是引擎实测值；真实行车、停靠与班距待引擎实测。",
    "北岸线数据中没有声明停靠顺序字段，上下行的站点与先后顺序完全由折线几何与站点走廊推导。",
    "北岸单程 84 秒的复算依赖「只计中途站」与「每站 dwell 加进出站各 1.5 秒」两项口径；进出站加减速秒数不在数据内。",
    "L3 整圈 72 秒在数据与初版 10.4 中都没有给出公式，本检查器只核对 36 = 72 / 2 的内部一致性。",
    "L3 声明的回转 800 cm 在数据中没有可复算的几何依据；两处首尾间距合计 600 cm，与 800 相差 200 cm。",
    "旧北岸七站（ST0–ST4、ST7、ST8）的步行距离本轮不重算。",
    "折线只按轴向段处理，不含坡度、桥面抬高、限速分段与真实寻路。",
    "站点走廊由港湾与下车点的 y 间隙推出，不含车道宽度内的实际行驶轨迹。",
]


def to_float(v):
    """把数值安全转成有限浮点；布尔、超大整数、非数值一律返回 None。"""
    if isinstance(v, bool) or not isinstance(v, (int, float)):
        return None
    try:
        f = float(v)
    except (OverflowError, ValueError, TypeError):
        return None
    if not math.isfinite(f):
        return None
    return f


def is_num(v):
    return to_float(v) is not None


def same_num(a, b):
    if isinstance(a, bool) != isinstance(b, bool):
        return False
    fa = to_float(a)
    fb = to_float(b)
    if fa is not None and fb is not None:
        return fa == fb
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


def as_list(v):
    return v if isinstance(v, list) else []


LINE_LABELS = ("北岸线", "L3", "对岸")


def derive_line(target, field):
    """从目标或字段推出线路名，保证每条诊断都带线路。"""
    if target in LINE_LABELS:
        return target
    f = field or ""
    if "routeUp" in f or "routeDown" in f or "checks.timing" in f:
        return "北岸线"
    if "crossLine" in f:
        return "L3"
    if f.startswith("far"):
        return "对岸"
    if f.startswith("stops"):
        return "北岸线"
    return "—"


def derive_direction(field):
    """从字段推出方向；两个方向同时出现时记为双向。"""
    f = field or ""
    up = ("routeUp" in f) or ("crossLine.up" in f) or ("上行" in f)
    dn = ("routeDown" in f) or ("crossLine.down" in f) or ("下行" in f)
    if up and dn:
        return "双向"
    if up:
        return "上行"
    if dn:
        return "下行"
    return "—"


def field_error(fnd, file, target, field, holder, key, want, line=None,
                direction=None):
    """区分「字段缺失」与「字段类型错误」；不计算任何派生结果。"""
    if not isinstance(holder, dict) or key not in holder:
        fnd.error("输入字段缺失", file, target, field, want, "（字段不存在）",
                  line=line, direction=direction)
    else:
        fnd.error("字段类型错误", file, target, field, want, fmt(holder[key]),
                  line=line, direction=direction)


class Findings(object):
    """诊断条目。level 取 ERROR / WARN / 说明。"""

    def __init__(self):
        self.items = []

    def add(self, level, kind, file, target, field, expected, actual,
            note="", line=None, direction=None):
        self.items.append({"level": level, "kind": kind, "file": file,
                           "target": target, "field": field,
                           "expected": expected, "actual": actual,
                           "note": note,
                           "line": line if line is not None
                           else derive_line(target, field),
                           "direction": direction if direction is not None
                           else derive_direction(field)})

    def error(self, kind, file, target, field, expected, actual, note="",
              line=None, direction=None):
        self.add("ERROR", kind, file, target, field, expected, actual, note,
                 line, direction)

    def warn(self, kind, file, target, field, expected, actual, note="",
             line=None, direction=None):
        self.add("WARN", kind, file, target, field, expected, actual, note,
                 line, direction)

    def note(self, kind, file, target, field, expected, actual, note="",
             line=None, direction=None):
        self.add("说明", kind, file, target, field, expected, actual, note,
                 line, direction)

    def count(self, level):
        return sum(1 for it in self.items if it["level"] == level)


class Ctx(object):
    def __init__(self):
        self.fnd = Findings()
        self.seg_rows = []
        self.order_rows = []
        self.timing_rows = []
        self.l3_rows = []

    def out(self, s=""):
        sys.stdout.write(str(s) + "\n")


def rect_ok(o):
    if not isinstance(o, dict):
        return False
    for k in ("x0", "x1", "y0", "y1"):
        if not is_num(o.get(k)):
            return False
    return float(o["x1"]) > float(o["x0"]) and float(o["y1"]) > float(o["y0"])


def collect_stations(fnd, file, src, path, bank):
    """把站点整理成可判定的记录；矩形或 cx 非法时记录错误并跳过该站。"""
    out = []
    if src is MISSING:
        fnd.error("输入字段缺失", file, bank, path, "数组", "（字段不存在）")
        return out
    if not isinstance(src, list):
        fnd.error("字段类型错误", file, bank, path, "数组", fmt(src))
        return out
    if not src:
        fnd.error("空站表", file, bank, path, "至少一个站点", "[]")
    for i, st in enumerate(src):
        entry = "%s[%d]" % (path, i)
        if not isinstance(st, dict):
            fnd.error("字段类型错误", file, bank, entry, "站点对象", fmt(st))
            continue
        if not isinstance(st.get("id"), str) or not st["id"].strip():
            field_error(fnd, file, bank, entry + ".id", st, "id", "非空字符串")
            continue
        sid = st["id"]
        f_src = "%s[%s]" % (path, sid)
        rec = {"id": sid, "bank": "north" if bank == "北岸" else "far",
               "bank_label": bank, "cx": None, "corridor": None,
               "bay_edge": None, "ret_edge": None, "ok": False}
        cx = to_float(st.get("cx"))
        if "cx" not in st:
            fnd.error("输入字段缺失", file, sid, f_src + ".cx", "有限数值",
                      "（字段不存在）")
        elif cx is None:
            fnd.error("坐标非法", file, sid, f_src + ".cx", "有限数值",
                      fmt(st.get("cx")),
                      "拒绝布尔、非数值、非有限值与超大整数")
        else:
            rec["cx"] = cx
        bay = st.get("bay")
        ret = st.get("ret")
        if "bay" not in st:
            fnd.error("输入字段缺失", file, sid, f_src + ".bay",
                      "有限数值且宽高为正", "（字段不存在）")
        elif not rect_ok(bay):
            fnd.error("矩形非法", file, sid, f_src + ".bay",
                      "有限数值且宽高为正", fmt(bay))
        elif "ret" not in st:
            fnd.error("输入字段缺失", file, sid, f_src + ".ret",
                      "有限数值且宽高为正", "（字段不存在）")
        elif not rect_ok(ret):
            fnd.error("矩形非法", file, sid, f_src + ".ret",
                      "有限数值且宽高为正", fmt(ret))
        elif cx is not None:
            by0 = float(bay["y0"])
            by1 = float(bay["y1"])
            ry0 = float(ret["y0"])
            ry1 = float(ret["y1"])
            lo = min(by1, ry1)
            hi = max(by0, ry0)
            if not lo < hi:
                fnd.error("走廊不可判定", file, sid, f_src + ".bay/ret",
                          "港湾与下车点在 y 方向分离",
                          "bay y=%s ret y=%s" % (jdump([by0, by1]),
                                                 jdump([ry0, ry1])))
            else:
                rec["corridor"] = (lo, hi)
                if by1 <= ry0:
                    rec["bay_edge"] = lo
                    rec["ret_edge"] = hi
                else:
                    rec["bay_edge"] = hi
                    rec["ret_edge"] = lo
                rec["ok"] = True
        out.append(rec)
    return out


def analyze_polyline(fnd, file, line, direction, pts):
    """逐段核对折线。返回 (segments, legs, total, ok)。"""
    segs = []
    if pts is MISSING:
        fnd.error("输入字段缺失", file, line, direction, "数组", "（字段不存在）")
        return segs, [], 0.0, False
    if not isinstance(pts, list):
        fnd.error("字段类型错误", file, line, direction, "数组", fmt(pts))
        return segs, [], 0.0, False
    if len(pts) < 2:
        fnd.error("输入字段缺失", file, line, direction, "至少 2 个点", fmt(pts))
        return segs, [], 0.0, False
    p2 = []
    for i, q in enumerate(pts):
        if not (isinstance(q, list) and len(q) == 2
                and is_num(q[0]) and is_num(q[1])):
            fnd.error("坐标非法", file, line, "%s[%d]" % (direction, i),
                      "[x, y] 有限数值", fmt(q),
                      "拒绝布尔、非数值、非有限值与超大整数")
            return segs, [], 0.0, False
        p2.append((to_float(q[0]), to_float(q[1])))
    ok = True
    cum = 0.0
    for i in range(len(p2) - 1):
        a = p2[i]
        b = p2[i + 1]
        dx = b[0] - a[0]
        dy = b[1] - a[1]
        if dx == 0 and dy == 0:
            fnd.error("退化段", file, line, "%s[%d]" % (direction, i),
                      "非退化段", "%s -> %s" % (jdump(list(a)), jdump(list(b))))
            ok = False
            continue
        if dx != 0 and dy != 0:
            fnd.error("斜段", file, line, "%s[%d]" % (direction, i),
                      "轴向段（dx=0 或 dy=0）",
                      "%s -> %s" % (jdump(list(a)), jdump(list(b))))
            ok = False
            continue
        if dy == 0:
            axis = "x"
            const = a[1]
            d = "E" if dx > 0 else "W"
            lo, hi = (a[0], b[0]) if a[0] < b[0] else (b[0], a[0])
        else:
            axis = "y"
            const = a[0]
            d = "N" if dy > 0 else "S"
            lo, hi = (a[1], b[1]) if a[1] < b[1] else (b[1], a[1])
        length = abs(dx) + abs(dy)
        cum += length
        if not math.isfinite(cum):
            fnd.error("里程溢出", file, line, "%s[%d]" % (direction, i),
                      "有限累计里程", jdump([a, b]))
            return [], [], 0.0, False
        segs.append({"index": i, "start": a, "end": b, "axis": axis,
                     "const": const, "lo": lo, "hi": hi, "dir": d,
                     "length": length, "cum": cum})
    for i in range(1, len(segs)):
        p = segs[i - 1]
        q = segs[i]
        if (p["axis"] == q["axis"] and p["const"] == q["const"]
                and p["dir"] != q["dir"]):
            fnd.error("同处折返", file, line, "%s[%d]" % (direction, q["index"]),
                      "相邻段不沿同一直线反向折返",
                      "前段 %s %s；后段 %s %s"
                      % (p["dir"], jdump([p["lo"], p["hi"]]),
                         q["dir"], jdump([q["lo"], q["hi"]])))
            ok = False
    legs = []
    for s in segs:
        if (legs and legs[-1]["axis"] == s["axis"]
                and legs[-1]["const"] == s["const"]
                and legs[-1]["dir"] == s["dir"]):
            legs[-1]["lo"] = min(legs[-1]["lo"], s["lo"])
            legs[-1]["hi"] = max(legs[-1]["hi"], s["hi"])
            legs[-1]["length"] += s["length"]
            legs[-1]["segs"].append(s["index"])
            legs[-1]["end"] = s["end"]
        else:
            legs.append({"axis": s["axis"], "const": s["const"], "lo": s["lo"],
                         "hi": s["hi"], "dir": s["dir"], "length": s["length"],
                         "segs": [s["index"]], "start": s["start"],
                         "end": s["end"]})
    total = sum(s["length"] for s in segs)
    return segs, legs, total, ok


def side_of(const, rec):
    """判定路段落在港湾侧还是下车点侧。"""
    db = abs(const - rec["bay_edge"])
    dr = abs(const - rec["ret_edge"])
    if abs(db - dr) <= EPS:
        return "中线"
    return "港湾侧" if db < dr else "下车点侧"


def serve(legs, stations):
    """按路线顺序推导停靠记录。端点计入：cx 落在路段闭区间内即视为经过。"""
    hits = []
    for li, leg in enumerate(legs):
        if leg["axis"] != "x":
            continue
        for rec in stations:
            if not rec["ok"]:
                continue
            cor = rec["corridor"]
            if not (cor[0] < leg["const"] < cor[1]):
                continue
            if not (leg["lo"] - EPS <= rec["cx"] <= leg["hi"] + EPS):
                continue
            hits.append({"id": rec["id"], "bank": rec["bank"], "leg": li,
                         "dir": leg["dir"], "const": leg["const"],
                         "cx": rec["cx"], "side": side_of(leg["const"], rec)})
    order = []
    for li in sorted(set(h["leg"] for h in hits)):
        grp = [h for h in hits if h["leg"] == li]
        grp.sort(key=lambda h: (h["cx"], h["id"]),
                 reverse=(grp[0]["dir"] == "W"))
        order.extend(grp)
    return order


def report_polyline(ctx, file, line, direction, segs, legs, total):
    ctx.out("  %s %s：%d 个点，%d 段，合并后 %d 条路段，轴向总长 %s cm"
            % (line, direction, len(segs) + 1, len(segs), len(legs), fmt(total)))
    for s in segs:
        ctx.out("    段 %2d  %s -> %s  方向 %s  轴向长度 %s cm  累计 %s cm"
                % (s["index"], jdump(list(s["start"])), jdump(list(s["end"])),
                   s["dir"], fmt(s["length"]), fmt(s["cum"])))
    ctx.seg_rows.append({"file": file, "line": line, "direction": direction,
                         "segments": len(segs), "legs": len(legs),
                         "total": total})


def check_north(ctx, file, ds, stations, stations_ok):
    """北岸上下行折线、停靠顺序与 checks.timing。"""
    fnd = ctx.fnd
    checks = ds.get("checks")
    timing = checks.get("timing") if isinstance(checks, dict) else None
    if not isinstance(checks, dict):
        fnd.error("输入字段缺失" if "checks" not in ds else "字段类型错误",
                  file, "北岸线", "checks", "对象", fmt(checks))
    elif not isinstance(timing, dict):
        fnd.error("输入字段缺失" if "timing" not in checks else "字段类型错误",
                  file, "北岸线", "checks.timing", "对象", fmt(timing))
    if not isinstance(timing, dict):
        timing = {}

    results = {}
    for direction, key, field in (("上行", "routeUp", "routeLen"),
                                  ("下行", "routeDown", "routeDown")):
        segs, legs, total, ok = analyze_polyline(fnd, file, "北岸线", key,
                                                 ds.get(key, MISSING))
        results[direction] = {"segs": segs, "legs": legs, "total": total,
                              "ok": ok, "field": field, "key": key}
        if not ok:
            ctx.out("  北岸线%s：折线含非法段，不列分段，不计算里程与停靠"
                    % direction)
            fnd.note("派生结果受阻", file, "北岸线", key,
                     "折线全部为合法轴向段",
                     "折线含非法段，里程与停靠未核验；另一方向与其余线路继续",
                     direction=direction)
            continue
        report_polyline(ctx, file, "北岸线", direction, segs, legs, total)
        if field not in timing:
            fnd.error("输入字段缺失", file, "北岸线", "checks.timing." + field,
                      "有限数值", "（字段不存在）", direction=direction)
        elif not is_num(timing.get(field)):
            fnd.error("字段类型错误", file, "北岸线", "checks.timing." + field,
                      "有限数值", fmt(timing.get(field)), direction=direction)
        elif not same_num(timing.get(field), total):
            fnd.error("里程不符", file, "北岸线", "checks.timing." + field,
                      "%s cm（由 %s 逐段复算）" % (fmt(total), key),
                      fmt(timing.get(field)), direction=direction)

    orders = {}
    valid_order = stations_ok
    for direction in ("上行", "下行"):
        info = results[direction]
        if not info["ok"]:
            continue
        if not stations_ok:
            fnd.note("派生结果受阻", file, "北岸线", info["key"],
                     "站点走廊全部可判定",
                     "站点记录存在缺失或非法，停靠序列未核验；其余检查继续",
                     direction=direction)
            continue
        order = serve(info["legs"], stations)
        ids = [h["id"] for h in order]
        orders[direction] = ids
        if any(sid in NORTH_IDS for sid in ids):
            want = NORTH_UP if direction == "上行" else NORTH_UP[::-1]
            if tuple(ids) != want:
                valid_order = False
                fnd.error("停靠顺序不符", file, "北岸线", info["key"],
                          jdump(want), jdump(ids), "按站位与行进方向逐站比对")
            side = "港湾侧" if direction == "上行" else "下车点侧"
            for h in order:
                if h["side"] != side:
                    valid_order = False
                    fnd.error("停靠侧别不符", file, h["id"], info["key"],
                              side, h["side"])
        ctx.out("  北岸线%s 推导停靠序列 = %s" % (direction, jdump(ids)))
        ctx.order_rows.append({"file": file, "line": "北岸线",
                               "direction": direction, "ids": ids})
        for rec in stations:
            if not rec["ok"]:
                continue
            n = ids.count(rec["id"])
            if rec["bank"] == "north":
                if n == 0:
                    fnd.error("漏停", file, rec["id"], info["key"],
                              "该方向经过此站的道路走廊", "未经过",
                              direction=direction)
                elif n > 1:
                    fnd.error("重复停靠", file, rec["id"], info["key"],
                              "该方向每站经过 1 次", "经过 %d 次" % n,
                              direction=direction)
            elif n > 0:
                fnd.error("错岸", file, rec["id"], info["key"],
                          "北岸线只经过北岸站点", "经过对岸站点",
                          direction=direction)
        for h in order:
            ctx.out("    %-5s 路段 %d 方向 %s 侧别 %s"
                    % (h["id"], h["leg"], h["dir"], h["side"]))

    up_ids = orders.get("上行")
    dn_ids = orders.get("下行")
    if up_ids and dn_ids:
        if up_ids[0] != dn_ids[-1]:
            fnd.error("端点不一致", file, "北岸线", "routeUp/routeDown",
                      "上行首站与下行末站相同", "%s / %s"
                      % (up_ids[0], dn_ids[-1]), direction="双向")
        if up_ids[-1] != dn_ids[0]:
            fnd.error("端点不一致", file, "北岸线", "routeUp/routeDown",
                      "上行末站与下行首站相同", "%s / %s"
                      % (up_ids[-1], dn_ids[0]), direction="双向")
        if (up_ids[0] == dn_ids[-1] and up_ids[-1] == dn_ids[0]
                and up_ids[1:-1] != dn_ids[-2:0:-1]):
            fnd.error("中途站错序", file, "北岸线", "routeUp/routeDown",
                      jdump(up_ids[::-1]), jdump(dn_ids))
        ctx.out("  端点：上行首站 %s、下行末站 %s；上行末站 %s、下行首站 %s"
                % (up_ids[0], dn_ids[-1], up_ids[-1], dn_ids[0]))
    elif results["上行"]["ok"] and results["下行"]["ok"] and stations_ok:
        fnd.note("派生结果受阻", file, "北岸线", "routeUp/routeDown",
                 "两个方向都推出停靠序列",
                 "至少一个方向没有推出停靠序列，端点未核验")

    check_north_timing(ctx, file, timing, results, stations, orders,
                       valid_order)


def check_north_timing(ctx, file, timing, results, stations, orders,
                       stations_ok):
    fnd = ctx.fnd
    for k in ("routeLen", "routeDown", "cruise", "dwell", "oneWay", "loop",
              "buses", "headway"):
        if not is_num(timing.get(k)):
            field_error(fnd, file, "北岸线", "checks.timing." + k, timing, k,
                        "有限数值")
    cruise = to_float(timing.get("cruise"))
    dwell = to_float(timing.get("dwell"))
    one_way = to_float(timing.get("oneWay"))
    loop = to_float(timing.get("loop"))
    buses = to_float(timing.get("buses"))
    headway = to_float(timing.get("headway"))
    route_len = to_float(timing.get("routeLen"))

    if cruise is not None and cruise <= 0:
        fnd.error("参数非法", file, "北岸线", "checks.timing.cruise",
                  "正数", fmt(timing.get("cruise")))
        cruise = None
    if dwell is not None and dwell < 0:
        fnd.error("参数非法", file, "北岸线", "checks.timing.dwell",
                  "非负数", fmt(timing.get("dwell")))
        dwell = None

    buses_ok = False
    if buses is not None:
        if buses <= 0 or buses != int(buses):
            fnd.error("车辆数非法", file, "北岸线", "checks.timing.buses",
                      "正整数", fmt(timing.get("buses")))
        else:
            buses_ok = True
    if one_way is not None and one_way <= 0:
        fnd.error("参数非法", file, "北岸线", "checks.timing.oneWay",
                  "正数", fmt(one_way))
        one_way = None
    if loop is not None and loop <= 0:
        fnd.error("参数非法", file, "北岸线", "checks.timing.loop",
                  "正数", fmt(loop))
        loop = None
    if headway is not None and headway <= 0:
        fnd.error("参数非法", file, "北岸线", "checks.timing.headway",
                  "正数", fmt(headway))
        headway = None

    if loop is not None and one_way is not None:
        if not same_num(loop, 2 * one_way):
            fnd.error("整圈不符", file, "北岸线", "checks.timing.loop",
                      "%s 秒（上行 %s + 下行 %s）" % (fmt(2 * one_way),
                                                fmt(one_way), fmt(one_way)),
                      fmt(timing.get("loop")))
    if loop is not None and buses_ok:
        exp = math.floor(Fraction(loop) / Fraction(int(buses))
                         + Fraction(1, 2))
        if headway is not None and not same_num(headway, exp):
            fnd.error("班距不符", file, "北岸线", "checks.timing.headway",
                      "%s 秒（整圈 %s / %d 车，四舍五入）" % (fmt(exp), fmt(loop),
                                                     int(buses)),
                      fmt(timing.get("headway")))
    elif headway is not None and not buses_ok:
        fnd.note("派生结果受阻", file, "北岸线", "checks.timing.headway",
                 "车辆数为正整数", "车辆数非法，班距无法核验；其余检查继续")

    north_n = len([r for r in stations if r["bank"] == "north" and r["ok"]])
    up_ids = orders.get("上行") or []
    dn_ids = orders.get("下行") or []
    can_time = (stations_ok and north_n >= 2 and up_ids == dn_ids[::-1]
                and len(up_ids) == len(set(up_ids)) == north_n
                and set(up_ids) == {r["id"] for r in stations if r["bank"] == "north"}
                and route_len == results["上行"]["total"] == results["下行"]["total"]
                and same_num(route_len, timing.get("routeDown")))
    if can_time and cruise is not None and dwell is not None:
        route_len = results["上行"]["total"]
        if not math.isfinite(route_len / cruise + north_n * (dwell + 3)):
            fnd.error("计时溢出", file, "北岸线", "checks.timing.cruise/dwell",
                      "有限单程秒数", jdump([cruise, dwell]))
            can_time = False
    if (route_len is not None and cruise is not None and dwell is not None
            and not can_time):
        fnd.note("派生结果受阻", file, "北岸线", "checks.timing.oneWay",
                 "站点与折线全部可判定",
                 "站点、里程或计时条件不满足，单程秒数未复算；其余检查继续")
    elif route_len is not None and cruise is not None and dwell is not None:
        cruise_time = Fraction(route_len) / Fraction(cruise)
        per_stop = Fraction(dwell) + 2 * ACCEL_DECEL_SEC
        mid = north_n - 2
        all_n = north_n
        v_mid = math.ceil(cruise_time + mid * per_stop)
        v_all = math.ceil(cruise_time + all_n * per_stop)
        ctx.out("  北岸计时：巡航时间 %s cm / %s cm/s = %s 秒；"
                "每站 dwell %s + 进出站各 %s = %s 秒"
                % (fmt(route_len), fmt(cruise), fmt(float(cruise_time)),
                   fmt(dwell), fmt(float(ACCEL_DECEL_SEC)),
                   fmt(float(per_stop))))
        ctx.out("    站数 %d（首站 %s、末站 %s）；只计中途站 %d 站 -> ceil = %s 秒；"
                "计全部 %d 站 -> ceil = %s 秒；表内 oneWay = %s"
                % (all_n, up_ids[0], up_ids[-1], mid, fmt(v_mid), all_n,
                   fmt(v_all), fmt(timing.get("oneWay"))))
        if one_way is not None:
            if same_num(one_way, v_mid):
                fnd.note("单程口径一致", file, "北岸线", "checks.timing.oneWay",
                         "%s 秒（巡航 %s + 中途站 %d × %s，向上取整）"
                         % (fmt(v_mid), fmt(float(cruise_time)), mid,
                            fmt(float(per_stop))),
                         fmt(timing.get("oneWay")),
                         "口径为合理假设：只计非首末站，进出站加减速秒数不在数据内")
            elif same_num(one_way, v_all):
                fnd.note("单程口径一致", file, "北岸线", "checks.timing.oneWay",
                         "%s 秒（巡航 %s + 全部 %d 站 × %s，向上取整）"
                         % (fmt(v_all), fmt(float(cruise_time)), all_n,
                            fmt(float(per_stop))),
                         fmt(timing.get("oneWay")),
                         "口径为合理假设：计全部站，进出站加减速秒数不在数据内")
            else:
                fnd.warn("单程口径待裁定", file, "北岸线",
                         "checks.timing.oneWay",
                         "%s 秒（中途站口径）或 %s 秒（全部站口径）"
                         % (fmt(v_mid), fmt(v_all)),
                         fmt(timing.get("oneWay")),
                         "差额 %s 秒 / %s 秒；数据中没有进出站加减速与计站口径"
                         % (fmt(one_way - v_mid), fmt(one_way - v_all)))
        ctx.timing_rows.append({"file": file, "line": "北岸线",
                                "cruise_time": float(cruise_time),
                                "v_mid": v_mid, "v_all": v_all,
                                "oneWay": one_way, "loop": loop,
                                "buses": buses, "headway": headway})

    for key, want in (("cruise", DOC_NORTH["cruise"]),
                      ("dwell", DOC_NORTH["dwell"]),
                      ("buses", DOC_NORTH["buses"]),
                      ("routeLen", DOC_NORTH["routeLen"]),
                      ("oneWay", DOC_NORTH["oneWay"]),
                      ("headway", DOC_NORTH["headway"])):
        got = timing.get(key)
        if got is None:
            continue
        if same_num(got, want):
            fnd.note("与初版一致", file, "北岸线", "checks.timing." + key,
                     fmt(want), fmt(got), DOC_SRC["north." + key])
        else:
            fnd.warn("与初版不一致", file, "北岸线", "checks.timing." + key,
                     fmt(want), fmt(got), DOC_SRC["north." + key])


def check_l3(ctx, file, ds, stations, stations_ok):
    """跨江线 L3 的双向折线、停靠顺序、侧别与计时。"""
    fnd = ctx.fnd
    cl = ds.get("crossLine")
    if not isinstance(cl, dict):
        fnd.error("输入字段缺失" if "crossLine" not in ds else "字段类型错误",
                  file, "L3", "crossLine", "对象", fmt(cl))
        return
    for key, valid, want in (("id", cl.get("id") == "L3", "L3"),
                             ("fare", is_num(cl.get("fare")), "有限数值"),
                             ("hours", isinstance(cl.get("hours"), str), "字符串")):
        if not valid:
            if key == "id" and isinstance(cl.get(key), str):
                fnd.error("线路编号不符", file, "L3", "crossLine.id", want, cl[key])
            else:
                field_error(fnd, file, "L3", "crossLine." + key, cl, key, want)
    info = {}
    for direction, key in (("上行", "up"), ("下行", "down")):
        segs, legs, total, ok = analyze_polyline(
            fnd, file, "L3", "crossLine." + key, cl.get(key, MISSING))
        info[direction] = {"segs": segs, "legs": legs, "total": total,
                           "ok": ok, "key": key}
        if ok:
            report_polyline(ctx, file, "L3", direction, segs, legs, total)
            ref = key + "Len"
            if not same_num(total, DOC_L3[ref]):
                fnd.warn("分向里程与初版不一致", file, "L3", "crossLine." + key,
                         fmt(DOC_L3[ref]), fmt(total), DOC_SRC["l3." + ref])
        else:
            ctx.out("  L3 %s：折线含非法段，不列分段，不计算里程与停靠"
                    % direction)
            fnd.note("派生结果受阻", file, "L3", "crossLine." + key,
                     "折线全部为合法轴向段",
                     "折线含非法段，里程与停靠未核验；另一方向与其余线路继续",
                     direction=direction)
    geo_ok = info["上行"]["ok"] and info["下行"]["ok"]

    up_total = info["上行"]["total"]
    dn_total = info["下行"]["total"]
    if geo_ok and not math.isfinite(up_total + dn_total):
        fnd.error("里程溢出", file, "L3", "crossLine.up/crossLine.down",
                  "有限双向里程", jdump([up_total, dn_total]))
        geo_ok = False
    turnaround = None
    declared_len = cl.get("length")
    if "length" not in cl:
        fnd.error("输入字段缺失", file, "L3", "crossLine.length", "有限数值",
                  "（字段不存在）")
        declared_len = None
    elif not is_num(declared_len):
        fnd.error("字段类型错误", file, "L3", "crossLine.length", "有限数值",
                  fmt(declared_len))
        declared_len = None
    elif not geo_ok:
        fnd.note("派生结果受阻", file, "L3", "crossLine.length",
                 "两向折线全部为合法轴向段",
                 "折线含非法段，回转里程未核验；其余检查继续")
        declared_len = None
    else:
        turnaround = float(declared_len) - (up_total + dn_total)
        ctx.out("  L3 里程：上行 %s + 下行 %s = %s cm；表内 length = %s cm；"
                "差额（回转）= %s cm"
                % (fmt(up_total), fmt(dn_total), fmt(up_total + dn_total),
                   fmt(declared_len), fmt(turnaround)))
        if turnaround < 0:
            fnd.error("回转里程非法", file, "L3", "crossLine.length",
                      "不小于上行与下行之和 %s cm" % fmt(up_total + dn_total),
                      fmt(declared_len))
        elif not same_num(turnaround, DOC_L3["turnaround"]):
            fnd.warn("回转里程待裁定", file, "L3", "crossLine.length",
                     "回转 %s cm（初版 10.4）" % fmt(DOC_L3["turnaround"]),
                     "%s cm" % fmt(turnaround), DOC_SRC["l3.turnaround"])
        else:
            fnd.note("回转与初版一致", file, "L3", "crossLine.length",
                     "回转 %s cm（初版 10.4）" % fmt(DOC_L3["turnaround"]),
                     "%s cm" % fmt(turnaround), DOC_SRC["l3.turnaround"])
        ctx.l3_rows.append({"file": file, "up": up_total, "down": dn_total,
                            "length": float(declared_len),
                            "turnaround": turnaround})

    up_pts = cl.get("up")
    dn_pts = cl.get("down")
    if (geo_ok and isinstance(up_pts, list) and isinstance(dn_pts, list)
            and len(up_pts) >= 1 and len(dn_pts) >= 1
            and all(isinstance(p, list) and len(p) == 2
                    and is_num(p[0]) and is_num(p[1])
                    for p in (up_pts[-1], dn_pts[0], dn_pts[-1], up_pts[0]))):
        # 端点间的直线距离只给出下界，不能代替回转轨迹。
        gap_far = math.dist(up_pts[-1], dn_pts[0])
        gap_near = math.dist(dn_pts[-1], up_pts[0])
        ctx.out("  L3 首尾间距：上行末点 -> 下行首点 %s cm；下行末点 -> 上行首点 %s cm；"
                "合计 %s cm（折线不含回转）"
                % (fmt(gap_far), fmt(gap_near), fmt(gap_far + gap_near)))
        if declared_len is not None:
            if turnaround >= 0 and turnaround < gap_far + gap_near:
                fnd.error("回转里程不足", file, "L3", "crossLine.length",
                          "回转不小于两处首尾间距之和 %s cm"
                          % fmt(gap_far + gap_near),
                          "%s cm" % fmt(turnaround),
                          "折线不含回转；回转里程必须覆盖上行末点到下行首点、"
                          "下行末点到上行首点两处间距")
            elif turnaround >= 0 and not same_num(turnaround, gap_far + gap_near):
                fnd.warn("回转与首尾间距不一致", file, "L3", "crossLine.length",
                         "回转里程至少覆盖两处直线间距之和 %s cm"
                         % fmt(gap_far + gap_near),
                         "%s cm" % fmt(turnaround),
                         "差额 %s cm；初版 10.4 只给回转 %s cm，数据中无可复算依据"
                         % (fmt(turnaround - (gap_far + gap_near)),
                            fmt(DOC_L3["turnaround"])))
    else:
        fnd.note("派生结果受阻", file, "L3", "crossLine.up/down",
                 "两向折线端点可判定", "端点不可判定，首尾间距未核验")

    stops = cl.get("stops")
    if "stops" not in cl:
        fnd.error("输入字段缺失", file, "L3", "crossLine.stops", "字符串数组",
                  "（字段不存在）")
        stops = []
    elif not isinstance(stops, list) or not all(isinstance(x, str) for x in stops):
        fnd.error("字段类型错误", file, "L3", "crossLine.stops", "字符串数组",
                  fmt(stops))
        stops = []
    elif not stops:
        fnd.error("空站表", file, "L3", "crossLine.stops", "非空站序", "[]")
    elif any(r["id"] in NORTH_IDS for r in stations) and tuple(stops) != L3_UP:
        fnd.error("线路站表不符", file, "L3", "crossLine.stops",
                  jdump(L3_UP), jdump(stops), "初版 10.4 及共站裁定")
    for sid in L3_FORBIDDEN:
        if sid in stops:
            fnd.error("误增站", file, "L3", "crossLine.stops",
                      "不含 %s（跨江线不增站）" % sid, jdump(stops))

    for direction, want in (("上行", list(stops)), ("下行", list(reversed(stops)))):
        if not info[direction]["ok"] or not stations_ok or not stops:
            fnd.note("派生结果受阻", file, "L3",
                     "crossLine." + info[direction]["key"],
                     "折线、站点与 stops 全部可判定",
                     "存在非法项，该方向停靠序列与侧别未核验；其余检查继续",
                     direction=direction)
            continue
        order = serve(info[direction]["legs"], stations)
        ids = [h["id"] for h in order]
        ctx.out("  L3 %s 推导停靠序列 = %s；表内应为 %s"
                % (direction, jdump(ids), jdump(want)))
        ctx.order_rows.append({"file": file, "line": "L3",
                               "direction": direction, "ids": ids})
        for h in order:
            ctx.out("    %-5s 路段 %d 方向 %s 侧别 %s"
                    % (h["id"], h["leg"], h["dir"], h["side"]))
        for sid in want:
            if sid not in ids:
                fnd.error("漏站", file, sid, "crossLine." + info[direction]["key"],
                          "该方向经过此站的道路走廊", "未经过")
        for sid in ids:
            if sid not in want:
                fnd.error("误经站点", file, sid,
                          "crossLine." + info[direction]["key"],
                          "不经过未列入 crossLine.stops 的站点", "经过")
        for h in order:
            expect_side = "下车点侧" if direction == "上行" else "港湾侧"
            if h["side"] != expect_side:
                fnd.error("停靠侧别不符", file, h["id"],
                          "crossLine.%s" % info[direction]["key"],
                          "%s（%s）" % (expect_side, direction), h["side"],
                          "去程停北侧下车点带，返程停南侧港湾站台")
        for rec in stations:
            if not rec["ok"]:
                continue
            n = ids.count(rec["id"])
            if n > 1:
                fnd.error("重复停靠", file, rec["id"],
                          "crossLine." + info[direction]["key"],
                          "该方向每站经过 1 次", "经过 %d 次" % n)
        if ids and want and ids != want:
            fnd.error("停靠顺序不符", file, "L3",
                      "crossLine.stops（%s）" % direction, jdump(want),
                      jdump(ids), "按折线行进方向逐向核对，不比无序集合")

    loop_sec = to_float(cl.get("loopSec"))
    buses = to_float(cl.get("buses"))
    interval = to_float(cl.get("interval"))
    for k in ("loopSec", "buses", "interval"):
        if k not in cl:
            fnd.error("输入字段缺失", file, "L3", "crossLine." + k, "有限数值",
                      "（字段不存在）")
        elif not is_num(cl.get(k)):
            fnd.error("字段类型错误", file, "L3", "crossLine." + k, "有限数值",
                      fmt(cl.get(k)))
    buses_ok = False
    if buses is not None:
        if buses <= 0 or buses != int(buses):
            fnd.error("车辆数非法", file, "L3", "crossLine.buses", "正整数",
                      fmt(cl.get("buses")))
        else:
            buses_ok = True
    if loop_sec is not None and loop_sec <= 0:
        fnd.error("参数非法", file, "L3", "crossLine.loopSec", "正数",
                  fmt(cl.get("loopSec")))
        loop_sec = None
    if interval is not None and interval <= 0:
        fnd.error("参数非法", file, "L3", "crossLine.interval", "正数",
                  fmt(cl.get("interval")))
        interval = None
    if loop_sec is not None and buses_ok:
        exp = math.floor(Fraction(loop_sec) / Fraction(int(buses))
                         + Fraction(1, 2))
        if interval is not None and not same_num(interval, exp):
            fnd.error("班距不符", file, "L3", "crossLine.interval",
                      "%s 秒（整圈 %s / %d 车，四舍五入）"
                      % (fmt(exp), fmt(loop_sec), int(buses)),
                      fmt(cl.get("interval")))
    elif interval is not None and not buses_ok:
        fnd.note("派生结果受阻", file, "L3", "crossLine.interval",
                 "车辆数为正整数", "车辆数非法，班距无法核验；其余检查继续")

    if loop_sec is not None and turnaround is not None and turnaround >= 0:
        base = up_total + dn_total
        cands = []
        for label, dist in (("上行 + 下行", base),
                           ("表内 length", float(declared_len))):
            t = Fraction(dist) / Fraction(900)
            cands.append((label, dist, float(t)))
        ctx.out("  L3 计时：表内 loopSec = %s 秒、buses = %s、interval = %s 秒"
                % (fmt(cl.get("loopSec")), fmt(cl.get("buses")),
                   fmt(cl.get("interval"))))
        for label, dist, t in cands:
            ctx.out("    假设全程不限速，按 %s %s cm / 900 cm/s = %s 秒；与表内差 %s 秒"
                    % (label, fmt(dist), fmt(t), fmt(loop_sec - t)))
        fnd.warn("整圈口径待裁定", file, "L3", "crossLine.loopSec",
                 "数据或初版 10.4 中给出整圈公式",
                 fmt(cl.get("loopSec")),
                 "只有 interval = loopSec / buses 的内部一致性可核；"
                 "折线 %s cm，桥上 500 的适用边界、停靠与回转耗时尚需核实" % fmt(base))

    for key, want in (("length", DOC_L3["length"]), ("loopSec", DOC_L3["loopSec"]),
                      ("buses", DOC_L3["buses"]), ("interval", DOC_L3["interval"]),
                      ("fare", DOC_L3["fare"]), ("hours", DOC_L3["hours"])):
        got = cl.get(key)
        if got is None:
            continue
        if same_num(got, want) or got == want:
            fnd.note("与初版一致", file, "L3", "crossLine." + key, fmt(want),
                     fmt(got), DOC_SRC["l3." + key])
        else:
            fnd.warn("与初版不一致", file, "L3", "crossLine." + key, fmt(want),
                     fmt(got), DOC_SRC["l3." + key])


def build_view(ds):
    """抽取本轮核对的字段，供两份输入互相比较。"""
    if not isinstance(ds, dict):
        return {}
    v = {k: ds[k] for k in ("routeUp", "routeDown", "crossLine") if k in ds}
    checks = ds.get("checks")
    if isinstance(checks, dict) and "timing" in checks:
        v["checks.timing"] = checks["timing"]
    for parent, name in ((ds, "stops"), (ds.get("far"), "far.stops")):
        if isinstance(parent, dict) and isinstance(parent.get("stops"), list):
            v[name] = {r["id"]: {k: r[k] for k in ("cx", "bay", "ret") if k in r}
                       for r in parent["stops"] if isinstance(r, dict)
                       and isinstance(r.get("id"), str)}
    return v


def values_equal(a, b):
    if isinstance(a, bool) != isinstance(b, bool):
        return False
    fa = to_float(a)
    fb = to_float(b)
    if fa is not None and fb is not None:
        return fa == fb
    if isinstance(a, (dict, list)) or isinstance(b, (dict, list)):
        return False
    return a == b


def diff_views(fnd, file, va, vb):
    def rec(a, b, path):
        if isinstance(a, dict) and isinstance(b, dict):
            for k in sorted(set(a) | set(b)):
                if k not in a:
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              path + "." + k, "原图缺失", "完整版存在该字段")
                elif k not in b:
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              path + "." + k, "原图存在该字段", "完整版缺失")
                else:
                    rec(a[k], b[k], path + "." + k)
            return
        if isinstance(a, list) and isinstance(b, list):
            n = max(len(a), len(b))
            for i in range(n):
                if i >= len(a):
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              "%s[%d]" % (path, i), "原图缺失", "完整版存在该元素")
                elif i >= len(b):
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              "%s[%d]" % (path, i), "原图存在该元素", "完整版缺失")
                else:
                    rec(a[i], b[i], "%s[%d]" % (path, i))
            return
        if not values_equal(a, b):
            fnd.error("输入字段不一致", file, "两份输入比较", path, fmt(a),
                      fmt(b), "期望=原图，实际=完整版")

    for k in sorted(set(va) | set(vb)):
        if k in va and k in vb:
            rec(va[k], vb[k], k)
        else:
            fnd.error("输入字段不一致", file, "两份输入比较", k,
                      fmt(va[k]) if k in va else "原图缺失",
                      fmt(vb[k]) if k in vb else "完整版缺失")


def check_dataset(ctx, file, ds):
    fnd = ctx.fnd
    if not isinstance(ds, dict):
        fnd.error("输入结构", file, "整份输入", "<root>", "JSON 对象", fmt(ds))
        return
    ctx.out("")
    ctx.out("---- 输入：%s ----" % file)

    north_src = ds.get("stops", MISSING)
    north = collect_stations(fnd, file, north_src, "stops", "北岸")
    far = ds.get("far")
    far_src = MISSING
    if not isinstance(far, dict):
        fnd.error("输入字段缺失" if "far" not in ds else "字段类型错误",
                  file, "对岸", "far", "对象", fmt(far))
    else:
        far_src = far.get("stops", MISSING)
    far_recs = collect_stations(fnd, file, far_src, "far.stops", "对岸")
    stations = north + far_recs
    # 具名站表按江岸项目清单核对。其他站名的小型网络仍做通用几何检查。
    official = "meta" in ds or any(r["id"].startswith("ST") for r in stations)

    def roster_ok(src, records, field, expected):
        if not isinstance(src, list) or not src:
            return False
        ids = [r["id"] for r in records]
        if len(set(ids)) != len(ids) or (official and set(ids) != set(expected)):
            fnd.error("站点清单不符", file, "站点", field,
                      jdump(expected) if official else "编号唯一", jdump(ids))
            return False
        return len(records) == len(src) and all(r["ok"] for r in records)

    north_ok = roster_ok(north_src, north, "stops", NORTH_IDS)
    far_ok = roster_ok(far_src, far_recs, "far.stops", FAR_IDS)
    stations_ok = north_ok and far_ok
    ctx.out("[1] 站点走廊（北岸 %d 站 / 对岸 %d 站）%s"
            % (len([r for r in north if r["ok"]]),
               len([r for r in far_recs if r["ok"]]),
               "" if stations_ok else "（存在非法项，停靠推导将受阻）"))

    ctx.out("[2] 北岸线 routeUp / routeDown 与 checks.timing")
    check_north(ctx, file, ds, stations if far_ok else north, north_ok)

    ctx.out("[3] 跨江线 L3")
    check_l3(ctx, file, ds, stations, stations_ok)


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
        ctx.out("[%s] %s | 文件=%s | 线路=%s | 方向=%s | 目标=%s | 字段=%s"
                % (it["level"], it["kind"], it["file"], it["line"],
                   it["direction"], it["target"], it["field"]))
        ctx.out("        期望: %s" % it["expected"])
        ctx.out("        实际: %s" % it["actual"])
        if it["note"]:
            ctx.out("        说明: %s" % it["note"])


def main(argv=None):
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="backslashreplace")
        sys.stderr.reconfigure(encoding="utf-8", errors="backslashreplace")
    except (AttributeError, ValueError, OSError):
        pass

    parser = argparse.ArgumentParser(
        prog="check_route_timing.py",
        description="M12 北岸线与跨江线 L3 线路计时独立复核（只读）",
        allow_abbrev=False)
    parser.add_argument("--root", default=None,
                        help="仓库根目录或副本根目录；缺省时从脚本位置推导")
    args = parser.parse_args(argv)

    root = resolve_root(args.root)
    path_a = root / REL_ORIGINAL
    path_b = root / REL_FULL

    ctx = Ctx()
    ctx.out("==== M12 北岸线与跨江线 L3 线路计时独立复核 ====")
    ctx.out("交接基线（M12 任务包）：%s" % BASELINE_COMMIT)
    ctx.out("本检查器不读取 git，也不调用任何外部程序。")
    ctx.out("根目录：%s" % root)

    views = {}
    for rel, path in ((REL_ORIGINAL, path_a), (REL_FULL, path_b)):
        try:
            digest = sha256_of(path)
            data = load_json(path)
        except OSError as exc:
            sys.stderr.write("读取失败：%s（%s）\n" % (path, exc))
            continue
        except (ValueError, RecursionError) as exc:
            sys.stderr.write("JSON 解析失败：%s（%s）\n" % (path, exc))
            continue
        ctx.out("输入 %s" % rel)
        ctx.out("  SHA-256 %s" % digest)
        check_dataset(ctx, rel, data)
        views[rel] = build_view(data) if isinstance(data, dict) else None

    ctx.out("")
    ctx.out("---- 两份输入本轮核对字段比较 ----")
    if len(views) == 2 and all(v is not None for v in views.values()):
        diff_views(ctx.fnd, REL_FULL, views[REL_ORIGINAL], views[REL_FULL])
        ctx.out("  比较范围：routeUp、routeDown、checks.timing、crossLine、两岸各站的 cx/bay/ret。")
        ctx.out("  不对整份 JSON 求相等；店主、室内功能、摆件等无关字段不参与比较。")
    else:
        ctx.out("  文件、JSON 或根节点无效，未作跨文件比较。")

    print_findings(ctx, "ERROR", "错误清单（ERROR）")
    print_findings(ctx, "WARN", "待裁定（WARN，不影响退出码）")
    print_findings(ctx, "说明", "已核对一致（说明，不影响退出码）")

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
    code = 2 if len(views) != 2 else int(n_err != 0)
    ctx.out("结论：%s" % ("通过", "失败", "输入不完整")[code])
    ctx.out("退出码：%d" % code)
    return code


if __name__ == "__main__":
    sys.exit(main())
