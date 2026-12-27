#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M13 跨江大桥 BR1 与跨江线 L3 分段复核（只读检查器）。

只使用 Python 标准库。不导入、不调用任何合并脚本或其他外部程序来计算期望值。
桥的外框、车道、人行道、引道与主桥的拼接，以及 L3 折线与各分区的几何裁切，
都由本检查器从输入自身推导。另按 22 第 4.4 节核定 L3 里程、调度与整桥限速。
不写任何输入文件。

诊断分三级：ERROR（数据不一致或结构错误）、WARN（待裁定）、说明（已核对一致或
仅作记录）。只有 ERROR 影响退出码。

退出码：
    0  已执行的确定性检查全部通过
    1  合法 JSON 内的数据不一致或结构错误（存在 ERROR）
    2  参数、文件读取或 JSON 解析错误

用法：
    python -X utf8 Tools/QA/check_bridge_route.py [--root <仓库根目录>]
"""

import argparse
import hashlib
import json
import math
from fractions import Fraction
import sys
from pathlib import Path

REL_ORIGINAL = "ArtPreviews/MapDesign/地图摆放数据.json"
REL_FULL = "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json"

BASELINE_COMMIT = "8dc885d3d24a13299d43a4354001e3204ba3f055"

EPS = 1e-9
CRUISE_SPEED = 900.0
BRIDGE_SPEED = 500
# 22 第 4.4 节。里程由两向折线独立求和后再核对两端预留。
L3_PLAN = {"length": 27100, "turnaround": 800, "oneWay": 13150,
           "loopSec": 72, "buses": 2, "interval": 36}

DOC_SRC = {
    "cruise": "初版 4.1 车辆方案：跨江线小巴巡航 900 cm/s",
    "bridgeSpeed": "22 第 4.4 节：BR1 全段含南北引道限速 500 cm/s",
    "playerCar": "初版 4.1、10.5、10.7：玩家轿车桥上 500、桥头回转 300，只适用于玩家车辆",
    "turnaround": "初版 10.4 跨江公交线 L3：回转 800 cm",
    "rightDrive": "初版 10.4 跨江公交线 L3：靠右行驶",
    "noStop": "初版 10.2、10.4：桥上不设站台，不作站点停靠，遇人仍须停车",
    "noUturn": "初版 10.2、10.5、10.7：引道段禁止掉头",
    "crossing": "初版 10.6 桥头斑马线与让行：入口前 300 cm 开始减速，穿越时至多 300 cm/s，遇人停车，耗时计入实际行程",
    "width": "初版 10.2 桥位与尺寸：总宽 800、车行道 600、双向各 300、人行道各 100",
    "vertical": "初版 10.3 竖向：主桥 8 段、每段 462.5、每段抬升 50、中段 z 200、纵坡 10.8%、净空 320",
}

UNVERIFIED_ITEMS = [
    "本检查器不读取 git；实际读取的提交号由核验报告另行记录。",
    "限速口径的匀速时间不是实速；真实行车、停靠、班距与加减速待引擎实测。",
    "桥下净空 320 只能由桥面中段 z 与水面 z 复算，模型实物净空未核。",
    "主桥斜长只按数据给出的段数、段长与每段抬升计算，不含桥面横坡与伸缩缝。",
    "L3 在 ST4 按 72 秒周期调度。两端回转轨迹、等发与停靠耗时待实测。",
    "桥区内停靠与引道掉头只查静态几何与站点走廊，不含动态调度。",
    "初版 10.5、10.7 的玩家驾驶规则不适用于小巴，本轮未套用。",
    "X4、X5 的减速、穿越、停车让行和恢复加速计入实际行程，动态耗时待实测。",
]


# ------------------------------------------------------------------ 基础工具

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
    fa = to_float(a)
    fb = to_float(b)
    if fa is not None and fb is not None:
        return abs(fa - fb) <= EPS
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


def fmt_num(v):
    f = to_float(v)
    if f is None:
        return fmt(v)
    if abs(f) >= 1e15:
        s = repr(f)
        return s[:-2] if s.endswith(".0") else s
    if abs(f - round(f)) <= EPS:
        return str(int(round(f)))
    return ("%.4f" % f).rstrip("0").rstrip(".")


def fmt_pt(p):
    return "[%s, %s]" % (fmt_num(p[0]), fmt_num(p[1]))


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
                           "line": line if line is not None else "—",
                           "direction": direction if direction is not None
                           else "—"})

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

    def out(self, s=""):
        sys.stdout.write(str(s) + "\n")


def get_container(fnd, file, line, target, field, parent, key, want):
    """区分「字段缺失」与「字段类型错误」，返回容器或 None。"""
    if not isinstance(parent, dict) or key not in parent:
        fnd.error("输入字段缺失", file, target, field, want, "（字段不存在）",
                  line=line)
        return None
    val = parent[key]
    if val is None:
        fnd.error("字段类型错误", file, target, field, want, "null", line=line)
        return None
    if not isinstance(val, dict):
        fnd.error("字段类型错误", file, target, field, want, fmt(val),
                  line=line)
        return None
    return val


def get_number(fnd, file, line, target, field, parent, key, want="有限数值"):
    """读取一个数值字段；缺失、null、布尔、非有限值与超大整数都拒绝。"""
    if not isinstance(parent, dict) or key not in parent:
        fnd.error("输入字段缺失", file, target, field, want, "（字段不存在）",
                  line=line)
        return None
    raw = parent[key]
    val = to_float(raw)
    if val is None:
        kind = "字段类型错误" if isinstance(raw, bool) or raw is None \
            else "坐标非法"
        fnd.error(kind, file, target, field, want, fmt(raw), line=line,
                  note="拒绝布尔、null、非数值、非有限值与超大整数")
        return None
    return val


def read_span(fnd, file, line, target, field, holder, k0, k1):
    """读取一段区间 {k0, k1}，返回 (lo, hi) 或 None。"""
    if not isinstance(holder, dict):
        fnd.error("字段类型错误", file, target, field,
                  "含 %s 与 %s 的对象" % (k0, k1), fmt(holder), line=line)
        return None
    a = get_number(fnd, file, line, target, field + "." + k0, holder, k0)
    if a is None:
        return None
    b = get_number(fnd, file, line, target, field + "." + k1, holder, k1)
    if b is None:
        return None
    if not a < b or not math.isfinite(b - a):
        fnd.error("区间非法", file, target, field, "%s 小于 %s" % (k0, k1),
                  fmt([a, b]), line=line)
        return None
    return (a, b)


def overlap(a0, a1, b0, b1):
    """两个闭区间的重叠。返回 (区间, 形态)；形态为 正长度 / 触边 / 无。"""
    lo = max(min(a0, a1), min(b0, b1))
    hi = min(max(a0, a1), max(b0, b1))
    if hi - lo > EPS:
        return (lo, hi), "正长度"
    if abs(hi - lo) <= EPS:
        return (lo, hi), "触边"
    return None, "无"


def split_by_bounds(lo, hi, bounds):
    """把 [lo, hi] 按 bounds 切成升序子区间。"""
    cuts = sorted(set([lo, hi] + [b for b in bounds if lo + EPS < b < hi - EPS]))
    return [(cuts[i], cuts[i + 1]) for i in range(len(cuts) - 1)]


def union_runs(intervals):
    """把区间合并成互不相交的连续段。"""
    if not intervals:
        return []
    iv = sorted(intervals)
    runs = [list(iv[0])]
    for lo, hi in iv[1:]:
        if lo <= runs[-1][1] + EPS:
            runs[-1][1] = max(runs[-1][1], hi)
        else:
            runs.append([lo, hi])
    return [(r[0], r[1]) for r in runs]


# ------------------------------------------------------------------ 桥结构

def check_id(fnd, file, obj, field, expected):
    if obj.get("id") != expected:
        fnd.error("编号不符" if "id" in obj else "输入字段缺失", file,
                  expected, field + ".id", expected, fmt(obj.get("id")),
                  line=expected)


def load_bridge(fnd, file, ds):
    """读取并校验 BR1 的几何结构；返回规范化字典或 None。"""
    if not isinstance(ds, dict):
        fnd.error("输入结构", file, "整份输入", "<root>", "JSON 对象", fmt(ds))
        return None
    br = get_container(fnd, file, "BR1", "BR1", "bridge", ds, "bridge",
                       "对象")
    if br is None:
        return None
    ok = True
    b = {"ok": True}
    check_id(fnd, file, br, "bridge", "BR1")

    for k in ("x0", "x1", "y0", "y1"):
        v = get_number(fnd, file, "BR1", "BR1", "bridge." + k, br, k)
        if v is None:
            ok = False
        else:
            b[k] = v
    if ok and not (b["x0"] < b["x1"]):
        fnd.error("区间非法", file, "BR1", "bridge.x0/x1", "x0 小于 x1",
                  fmt([b["x0"], b["x1"]]), line="BR1")
        ok = False
    if ok and not (b["y0"] < b["y1"]):
        fnd.error("区间非法", file, "BR1", "bridge.y0/y1", "y0 小于 y1",
                  fmt([b["y0"], b["y1"]]), line="BR1")
        ok = False

    if ok and not all(math.isfinite(b[k + "1"] - b[k + "0"]) for k in "xy"):
        fnd.error("区间溢出", file, "BR1", "bridge", "有限宽度和长度",
                  fmt(b), line="BR1")
        ok = False

    for key in ("road", "walkW", "walkE"):
        holder = get_container(fnd, file, "BR1", "BR1", "bridge." + key,
                               br, key, "含 x0 与 x1 的对象")
        span = read_span(fnd, file, "BR1", "BR1", "bridge." + key, holder,
                         "x0", "x1") if holder is not None else None
        if span is None:
            ok = False
        else:
            b[key] = span

    lanes = get_container(fnd, file, "BR1", "BR1", "bridge.lanes", br,
                         "lanes", "含 south 与 north 的对象")
    if lanes is None:
        ok = False
    else:
        for key in ("south", "north"):
            holder = get_container(fnd, file, "BR1", "BR1",
                                   "bridge.lanes." + key, lanes, key,
                                   "含 x0 与 x1 的对象")
            span = read_span(fnd, file, "BR1", "BR1", "bridge.lanes." + key,
                             holder, "x0", "x1") if holder is not None else None
            if span is None:
                ok = False
            else:
                b["lane_" + key] = span

    for key in ("northApproach", "southApproach"):
        holder = get_container(fnd, file, "BR1", "BR1", "bridge." + key,
                               br, key, "含 y0 与 y1 的对象")
        span = read_span(fnd, file, "BR1", "BR1", "bridge." + key, holder,
                         "y0", "y1") if holder is not None else None
        if span is None:
            ok = False
        else:
            b[key] = span
            z = get_number(fnd, file, "BR1", "BR1", "bridge." + key + ".z",
                           holder, "z")
            if z is None:
                ok = False
            else:
                b[key + "_z"] = z

    main = get_container(fnd, file, "BR1", "BR1", "bridge.main", br,
                         "main", "含 y0 与 y1 的对象")
    if main is None:
        ok = False
    else:
        span = read_span(fnd, file, "BR1", "BR1", "bridge.main", main,
                         "y0", "y1")
        if span is None:
            ok = False
        else:
            b["main_y"] = span
        for k in ("zPeak", "segLen", "rise", "slope", "clearance"):
            v = get_number(fnd, file, "BR1", "BR1", "bridge.main." + k,
                         main, k)
            if v is None:
                ok = False
            else:
                b["main_" + k] = v
                if k != "zPeak" and v <= 0:
                    fnd.error("参数非法", file, "BR1", "bridge.main." + k,
                              "正数", fmt_num(v), line="BR1")
                    ok = False
        segs = get_number(fnd, file, "BR1", "BR1", "bridge.main.segs",
                         main, "segs")
        if segs is None:
            ok = False
        else:
            if segs <= 0 or segs != int(segs):
                fnd.error("段数非法", file, "BR1", "bridge.main.segs",
                          "正整数", fmt_num(segs), line="BR1")
                ok = False
            else:
                b["main_segs"] = int(segs)

    speed = get_number(fnd, file, "BR1", "BR1", "bridge.speed", br,
                       "speed")
    if speed is None:
        ok = False
    elif speed <= 0:
        fnd.error("参数非法", file, "BR1", "bridge.speed", "正数",
                  fmt_num(speed), line="BR1")
        ok = False
    else:
        b["speed"] = speed
        if speed != BRIDGE_SPEED:
            fnd.error("全桥限速不符", file, "BR1", "bridge.speed", "500 cm/s",
                      repr(speed), DOC_SRC["bridgeSpeed"], line="BR1")

    piers = br.get("piers")
    if "piers" not in br:
        fnd.error("输入字段缺失", file, "BR1", "bridge.piers", "数值数组",
                  "（字段不存在）", line="BR1")
        ok = False
    elif not isinstance(piers, list):
        fnd.error("字段类型错误", file, "BR1", "bridge.piers", "数值数组",
                  fmt(piers), line="BR1")
        ok = False
    else:
        vals = []
        for i, p in enumerate(piers):
            v = to_float(p)
            if v is None:
                fnd.error("坐标非法", file, "BR1", "bridge.piers[%d]" % i,
                          "有限数值", fmt(p), line="BR1")
                ok = False
            else:
                vals.append(v)
        b["piers"] = vals
        if not piers or len(set(vals)) != len(vals):
            fnd.error("桥墩列表非法", file, "BR1", "bridge.piers",
                      "非空且位置不重复", fmt(piers), line="BR1")
        elif len(piers) != 3:
            fnd.warn("与初版不一致", file, "BR1", "bridge.piers",
                     "初版 10.2 列 3 座桥墩", fmt(piers), line="BR1")

    b["ok"] = ok
    return b


def check_bridge_structure(ctx, file, b):
    """外框、车道、人行道与三段分区的拼接、宽度、次序、缝隙与正面积重叠。"""
    fnd = ctx.fnd
    ctx.out("[1] BR1 结构：外框、车道、人行道与三段分区")
    if b is None or not b["ok"]:
        fnd.note("派生结果受阻", file, "BR1", "bridge",
                 "桥的几何字段全部可判定",
                 "存在缺失或非法字段，拼接与宽度未核验", line="BR1")
        return

    ctx.out("  外框 x %s…%s（宽 %s cm），y %s…%s（长 %s cm）"
            % (fmt_num(b["x0"]), fmt_num(b["x1"]),
               fmt_num(b["x1"] - b["x0"]), fmt_num(b["y0"]), fmt_num(b["y1"]),
               fmt_num(b["y1"] - b["y0"])))

    def seam(field, left, right, axis):
        """相邻两块在共享边界处是否严丝合缝。"""
        d = right - left
        if abs(d) <= EPS:
            fnd.note("共享边界", file, "BR1", field,
                     "%s 相接" % axis, "边界重合 %s" % fmt_num(left),
                     line="BR1")
            return
        if d > 0:
            fnd.error("缝隙", file, "BR1", field,
                      "两块在 %s 方向相接" % axis,
                      "缝隙 %s cm" % fmt_num(d), line="BR1")
        else:
            fnd.error("正面积重叠", file, "BR1", field,
                      "两块在 %s 方向相接" % axis,
                      "重叠 %s cm" % fmt_num(-d), line="BR1")

    seam("bridge.x0/walkW.x0", b["x0"], b["walkW"][0], "x")
    seam("bridge.walkW.x1/road.x0", b["walkW"][1], b["road"][0], "x")
    seam("bridge.road.x1/walkE.x0", b["road"][1], b["walkE"][0], "x")
    seam("bridge.walkE.x1/bridge.x1", b["walkE"][1], b["x1"], "x")
    seam("bridge.road.x0/lanes.south.x0", b["road"][0], b["lane_south"][0], "x")
    seam("bridge.lanes.south.x1/lanes.north.x0", b["lane_south"][1],
         b["lane_north"][0], "x")
    seam("bridge.lanes.north.x1/road.x1", b["lane_north"][1], b["road"][1], "x")

    seam("bridge.y0/southApproach.y0", b["y0"], b["southApproach"][0], "y")
    seam("bridge.southApproach.y1/main.y0", b["southApproach"][1],
         b["main_y"][0], "y")
    seam("bridge.main.y1/northApproach.y0", b["main_y"][1],
         b["northApproach"][0], "y")
    seam("bridge.northApproach.y1/bridge.y1", b["northApproach"][1], b["y1"],
         "y")

    road_w = b["road"][1] - b["road"][0]
    walk_w = b["walkW"][1] - b["walkW"][0]
    walk_e = b["walkE"][1] - b["walkE"][0]
    total_w = b["x1"] - b["x0"]
    if abs(road_w + walk_w + walk_e - total_w) > EPS:
        fnd.error("宽度不符", file, "BR1", "bridge.road/walkW/walkE",
                  "车行道加两侧人行道等于外框宽 %s cm" % fmt_num(total_w),
                  "%s cm" % fmt_num(road_w + walk_w + walk_e), line="BR1")
    else:
        fnd.note("宽度自洽", file, "BR1", "bridge.road/walkW/walkE",
                 "%s cm" % fmt_num(total_w),
                 "车行道 %s + 西人行道 %s + 东人行道 %s"
                 % (fmt_num(road_w), fmt_num(walk_w), fmt_num(walk_e)),
                 line="BR1")

    south_w = b["lane_south"][1] - b["lane_south"][0]
    north_w = b["lane_north"][1] - b["lane_north"][0]
    if abs(south_w + north_w - road_w) > EPS:
        fnd.error("宽度不符", file, "BR1", "bridge.lanes",
                  "两条车道宽度之和等于车行道宽 %s cm" % fmt_num(road_w),
                  "%s cm" % fmt_num(south_w + north_w), line="BR1")

    lane_txt = ("南行 x %s…%s，北行 x %s…%s"
                 % (fmt_num(b["lane_south"][0]), fmt_num(b["lane_south"][1]),
                    fmt_num(b["lane_north"][0]), fmt_num(b["lane_north"][1])))
    if b["lane_south"][0] > b["lane_north"][0] + EPS:
        fnd.error("车道次序不符", file, "BR1", "bridge.lanes",
                  "南行车道在北行车道的低 x 侧", lane_txt,
                  DOC_SRC["rightDrive"], line="BR1")
    else:
        fnd.note("车道次序自洽", file, "BR1", "bridge.lanes",
                 "南行车道在北行车道的低 x 侧", lane_txt,
                 DOC_SRC["rightDrive"], line="BR1")

    for name, span, want in (("总宽", total_w, 800), ("车行道", road_w, 600),
                             ("南行车道", south_w, 300),
                             ("北行车道", north_w, 300),
                             ("西人行道", walk_w, 100), ("东人行道", walk_e, 100)):
        if abs(span - want) <= EPS:
            fnd.note("与初版一致", file, "BR1", "bridge 宽度·" + name,
                     "%s cm" % fmt_num(want), "%s cm" % fmt_num(span),
                     DOC_SRC["width"], line="BR1")
        else:
            fnd.warn("与初版不一致", file, "BR1", "bridge 宽度·" + name,
                     "%s cm" % fmt_num(want), "%s cm" % fmt_num(span),
                     DOC_SRC["width"], line="BR1")

    len_s = b["southApproach"][1] - b["southApproach"][0]
    len_m = b["main_y"][1] - b["main_y"][0]
    len_n = b["northApproach"][1] - b["northApproach"][0]
    total_l = b["y1"] - b["y0"]
    ctx.out("  分区长度：南引道 %s cm、主桥 %s cm、北引道 %s cm，合计 %s cm"
            % (fmt_num(len_s), fmt_num(len_m), fmt_num(len_n),
               fmt_num(len_s + len_m + len_n)))
    if abs(len_s + len_m + len_n - total_l) > EPS:
        fnd.error("长度不符", file, "BR1", "bridge 三段分区",
                  "三段之和等于外框长 %s cm" % fmt_num(total_l),
                  "%s cm" % fmt_num(len_s + len_m + len_n), line="BR1")

    for i, p in enumerate(b["piers"]):
        if not (b["main_y"][0] - EPS <= p <= b["main_y"][1] + EPS):
            fnd.error("桥墩越界", file, "BR1", "bridge.piers[%d]" % i,
                      "落在主桥 y %s…%s 内"
                      % (fmt_num(b["main_y"][0]), fmt_num(b["main_y"][1])),
                      fmt_num(p), line="BR1")


def check_main_span(ctx, file, b, ds):
    """主桥段数、段长、抬升、坡度与净空；条件缺失时明确未核。"""
    fnd = ctx.fnd
    ctx.out("[2] BR1 主桥：段数、段长、抬升、坡度与净空")
    if b is None or not b["ok"] or "main_segs" not in b:
        fnd.note("派生结果受阻", file, "BR1", "bridge.main",
                 "主桥字段全部可判定", "存在缺失或非法字段，竖向未核验",
                 line="BR1")
        return

    segs = b["main_segs"]
    seg_len = b["main_segLen"]
    rise = b["main_rise"]
    z_peak = b["main_zPeak"]
    slope = b["main_slope"]
    clearance = b["main_clearance"]
    main_len = b["main_y"][1] - b["main_y"][0]

    before = fnd.count("ERROR")
    for key in ("northApproach", "southApproach"):
        z = b[key + "_z"]
        if abs(z) > EPS:
            fnd.error("引道高程不符", file, "BR1", "bridge." + key + ".z",
                      "0 cm（初版 10.2 地面段）", fmt_num(z), line="BR1")
    calc = rise / seg_len * 100.0
    slant = segs * math.hypot(seg_len, rise)
    if not all(math.isfinite(v) for v in (calc, slant, main_len)):
        fnd.error("竖向计算溢出", file, "BR1", "bridge.main",
                  "有限的坡度与斜长", fmt([segs, seg_len, rise]), line="BR1")
        return
    if abs(segs * seg_len - main_len) > EPS:
        fnd.error("段长不符", file, "BR1", "bridge.main.segs/segLen",
                  "%d 段 × %s cm = %s cm（主桥长）"
                  % (segs, fmt_num(seg_len), fmt_num(main_len)),
                  "%s cm" % fmt_num(segs * seg_len), line="BR1")
    else:
        fnd.note("段长自洽", file, "BR1", "bridge.main.segs/segLen",
                 "%s cm" % fmt_num(main_len),
                 "%d 段 × %s cm" % (segs, fmt_num(seg_len)), line="BR1")

    if segs % 2 == 0:
        up_n = segs // 2
        if abs(rise * up_n - z_peak) > EPS:
            fnd.error("抬升不符", file, "BR1", "bridge.main.rise/zPeak",
                      "%d 段上升 × %s cm = %s cm"
                      % (up_n, fmt_num(rise), fmt_num(z_peak)),
                      "%s cm" % fmt_num(rise * up_n), line="BR1")
        else:
            fnd.note("抬升自洽", file, "BR1", "bridge.main.rise/zPeak",
                     "%s cm" % fmt_num(z_peak),
                     "%d 段上升 × %s cm" % (up_n, fmt_num(rise)), line="BR1")
    else:
        fnd.warn("抬升口径待裁定", file, "BR1", "bridge.main.segs",
                 "偶数段数（升段与降段对称）", "%d 段" % segs,
                 "奇数段数无法按对称升降解出中段最高点", line="BR1")

    if seg_len > 0:
        if abs(round(calc, 1) - slope) <= EPS:
            fnd.note("坡度自洽", file, "BR1", "bridge.main.slope",
                     "%s%%（按 %s / %s × 100 取一位小数）"
                     % (fmt_num(slope), fmt_num(rise), fmt_num(seg_len)),
                     "%s%%" % fmt_num(round(calc, 4)), line="BR1")
        else:
            fnd.error("坡度不符", file, "BR1", "bridge.main.slope",
                      "%s%%（按 %s / %s × 100 取一位小数）"
                      % (fmt_num(round(calc, 1)), fmt_num(rise),
                         fmt_num(seg_len)),
                      "%s%%" % fmt_num(slope), line="BR1")

    if fnd.count("ERROR") == before and segs % 2 == 0:
        ctx.out("  主桥平面 %s cm；按 %d 段 × 每段抬升 %s cm 的斜长 = %s cm"
                "（不写回现行里程）"
                % (fmt_num(main_len), segs, fmt_num(rise), fmt_num(round(slant, 2))))
        ctx.out("  斜长与平面长度相差 %s cm，仅作高程支持的参考，不进入 13150 / 27100"
                % fmt_num(round(slant - main_len, 2)))

    else:
        fnd.note("派生结果受阻", file, "BR1", "bridge.main",
                 "对称升降且分段与高程自洽", "主桥斜长未核", line="BR1")

    water = None
    meta = ds.get("meta") if isinstance(ds, dict) else None
    if isinstance(meta, dict) and isinstance(meta.get("water"), dict):
        if "z" in meta["water"]:
            water = get_number(fnd, file, "BR1", "BR1", "meta.water.z",
                               meta["water"], "z")
    elif (("meta" in ds and not isinstance(meta, dict))
          or (isinstance(meta, dict) and "water" in meta)):
        fnd.error("字段类型错误", file, "BR1", "meta.water",
                  "含水面高程的对象", fmt(meta), line="BR1")
    if water is None:
        fnd.note("条件缺失未核", file, "BR1", "bridge.main.clearance",
                 "meta.water.z 可读", "水面高程缺失或非法，净空未核",
                 "不推断模型实物净空", line="BR1")
    elif not math.isfinite(z_peak - water):
        fnd.error("净空溢出", file, "BR1", "bridge.main.clearance",
                  "有限高差", fmt([z_peak, water]), line="BR1")
    elif abs((z_peak - water) - clearance) > EPS:
        fnd.error("净空不符", file, "BR1", "bridge.main.clearance",
                  "%s cm（桥面中段 z %s − 水面 z %s）"
                  % (fmt_num(z_peak - water), fmt_num(z_peak), fmt_num(water)),
                  "%s cm" % fmt_num(clearance), line="BR1")
    else:
        fnd.note("净空自洽", file, "BR1", "bridge.main.clearance",
                 "%s cm" % fmt_num(clearance),
                 "桥面中段 z %s − 水面 z %s"
                 % (fmt_num(z_peak), fmt_num(water)),
                 "只复算数据口径，模型实物净空未核", line="BR1")


# ------------------------------------------------------------------ L3 裁切

def parse_polyline(fnd, file, key, pts, dir_label):
    """逐段解析轴向折线。返回 (segs, ok)。"""
    segs = []
    fld = "crossLine." + key
    line = "L3"
    if pts is None:
        fnd.error("字段类型错误", file, line, fld, "数组", "null",
                  line=line, direction=dir_label)
        return segs, False
    if not isinstance(pts, list):
        fnd.error("字段类型错误", file, line, fld, "数组", fmt(pts),
                  line=line, direction=dir_label)
        return segs, False
    if len(pts) < 2:
        fnd.error("输入字段缺失", file, line, fld, "至少 2 个点",
                  fmt(pts), line=line, direction=dir_label)
        return segs, False
    p2 = []
    for i, q in enumerate(pts):
        if q is None:
            fnd.error("字段类型错误", file, line, "%s[%d]" % (fld, i),
                      "[x, y] 有限数值", "null", line=line,
                      direction=dir_label)
            return segs, False
        if not (isinstance(q, list) and len(q) == 2
                and is_num(q[0]) and is_num(q[1])):
            fnd.error("坐标非法", file, line, "%s[%d]" % (fld, i),
                      "[x, y] 有限数值", fmt(q), line=line,
                      direction=dir_label,
                      note="拒绝布尔、null、非数值、非有限值与超大整数")
            return segs, False
        p2.append((to_float(q[0]), to_float(q[1])))
    ok = True
    cumulative = 0.0
    for i in range(len(p2) - 1):
        a = p2[i]
        c = p2[i + 1]
        dx = c[0] - a[0]
        dy = c[1] - a[1]
        cumulative += abs(dx) + abs(dy)
        if not math.isfinite(cumulative):
            fnd.error("里程溢出", file, line, "%s[%d]" % (fld, i),
                      "有限累计里程", fmt([a, c]), line=line, direction=dir_label)
            return [], False
        if abs(dx) <= EPS and abs(dy) <= EPS:
            fnd.error("退化段", file, line, "%s[%d]" % (fld, i),
                      "非退化段", "%s -> %s" % (fmt_pt(a), fmt_pt(c)),
                      line=line, direction=dir_label)
            ok = False
            continue
        if abs(dx) > EPS and abs(dy) > EPS:
            fnd.error("斜段", file, line, "%s[%d]" % (fld, i),
                      "轴向段（dx=0 或 dy=0）",
                      "%s -> %s" % (fmt_pt(a), fmt_pt(c)), line=line,
                      direction=dir_label,
                      note="斜段无法与轴向分区作确定裁切")
            ok = False
            continue
        segs.append({"index": i, "start": a, "end": c,
                     "axis": "x" if abs(dy) <= EPS else "y",
                     "dx": dx, "dy": dy, "length": abs(dx) + abs(dy)})
    for i in range(1, len(segs)):
        p = segs[i - 1]
        q = segs[i]
        same_line = p["axis"] == q["axis"] and (
            (p["axis"] == "x"
             and abs(p["start"][1] - q["start"][1]) <= EPS)
            or (p["axis"] == "y"
                and abs(p["start"][0] - q["start"][0]) <= EPS))
        reversed_dir = ((p["axis"] == "x" and p["dx"] * q["dx"] < 0)
                        or (p["axis"] == "y" and p["dy"] * q["dy"] < 0))
        if same_line and reversed_dir:
            fnd.error("同处折返", file, line, "%s[%d]" % (fld, q["index"]),
                      "相邻段不沿同一直线反向折返",
                      "前段 %s -> %s；后段 %s -> %s"
                      % (fmt_pt(p["start"]), fmt_pt(p["end"]),
                         fmt_pt(q["start"]), fmt_pt(q["end"])),
                      line=line, direction=dir_label,
                      note="引道段禁止掉头（初版 10.2、10.5、10.7）")
            ok = False
    return segs, ok


def lane_of(b, x):
    """按 x 判定车道。"""
    s0, s1 = b["lane_south"]
    n0, n1 = b["lane_north"]
    in_s = s0 - EPS <= x <= s1 + EPS
    in_n = n0 - EPS <= x <= n1 + EPS
    if in_s and in_n:
        return "中线"
    if in_s:
        return "南行车道"
    if in_n:
        return "北行车道"
    if b["road"][0] - EPS <= x <= b["road"][1] + EPS:
        return "路内非车道"
    return "越界"


def zone_of(b, mid):
    if mid < b["y0"] - EPS or mid > b["y1"] + EPS:
        return "桥外"
    if mid < b["main_y"][0]:
        return "南引道"
    if mid < b["main_y"][1]:
        return "主桥"
    return "北引道"


def clip_direction(ctx, file, b, segs, direction, want_travel, want_lane):
    """把折线逐段裁切到桥区各分区，按行进顺序返回片段。"""
    fnd = ctx.fnd
    bounds_y = [b["y0"], b["main_y"][0], b["main_y"][1], b["y1"]]
    pieces = []
    cum = 0.0
    touch_only = []
    for s in segs:
        a = s["start"]
        c = s["end"]
        if s["axis"] == "y":
            x = a[0]
            lo = min(a[1], c[1])
            hi = max(a[1], c[1])
            on_bridge_x = b["x0"] - EPS <= x <= b["x1"] + EPS
            travel = "南行" if s["dy"] < 0 else "北行"
            subs = split_by_bounds(lo, hi, bounds_y) if on_bridge_x \
                else [(lo, hi)]
            if travel == "南行":
                subs = list(reversed(subs))
            for sub_lo, sub_hi in subs:
                mid = sub_lo + (sub_hi - sub_lo) / 2.0
                zone = zone_of(b, mid) if on_bridge_x else "桥外"
                length = sub_hi - sub_lo
                if travel == "南行":
                    p_start = (x, sub_hi)
                    p_end = (x, sub_lo)
                else:
                    p_start = (x, sub_lo)
                    p_end = (x, sub_hi)
                lane = lane_of(b, x) if zone != "桥外" else "—"
                cum += length
                pieces.append({"seg": s["index"], "zone": zone, "start": p_start,
                               "end": p_end, "travel": travel, "lane": lane,
                               "length": length, "cum": cum})
            if on_bridge_x:
                for edge in (b["y0"], b["y1"], b["main_y"][0], b["main_y"][1]):
                    if (abs(lo - edge) <= EPS or abs(hi - edge) <= EPS):
                        inner, kind = overlap(lo, hi, b["y0"], b["y1"])
                        if kind != "正长度":
                            touch_only.append((s["index"], edge, "端点"))
        else:
            y = a[1]
            lo = min(a[0], c[0])
            hi = max(a[0], c[0])
            travel = "东行" if s["dx"] > 0 else "西行"
            in_bridge_y = b["y0"] + EPS < y < b["y1"] - EPS
            subs = split_by_bounds(lo, hi, [b["x0"], b["x1"]]) \
                if in_bridge_y else [(lo, hi)]
            if travel == "西行":
                subs = list(reversed(subs))
            for sub_lo, sub_hi in subs:
                length = sub_hi - sub_lo
                mid_x = sub_lo + (sub_hi - sub_lo) / 2.0
                inside_x = b["x0"] - EPS <= mid_x <= b["x1"] + EPS
                zone = "桥外"
                if in_bridge_y and inside_x:
                    zone = zone_of(b, y)
                if travel == "东行":
                    p_start = (sub_lo, y)
                    p_end = (sub_hi, y)
                else:
                    p_start = (sub_hi, y)
                    p_end = (sub_lo, y)
                cum += length
                pieces.append({"seg": s["index"], "zone": zone, "start": p_start,
                               "end": p_end, "travel": travel,
                               "lane": "横向" if zone != "桥外" else "—",
                               "length": length, "cum": cum})
            if not in_bridge_y and (abs(y - b["y0"]) <= EPS
                                    or abs(y - b["y1"]) <= EPS):
                inner, kind = overlap(lo, hi, b["x0"], b["x1"])
                if kind == "正长度":
                    touch_only.append((s["index"], y, "整段"))
    return pieces, touch_only


def check_direction(ctx, file, b, cl, direction, key, want_travel, want_lane):
    """核对一个方向的折线、车道、方向与过桥完整性。"""
    fnd = ctx.fnd
    if key not in cl:
        fnd.error("输入字段缺失", file, "L3", "crossLine." + key, "数组",
                  "（字段不存在）", line="L3", direction=direction)
        fnd.note("派生结果受阻", file, "L3", "crossLine." + key,
                 "折线字段存在且全部为合法轴向段",
                 "折线字段缺失，里程与过桥未核验；另一方向继续",
                 line="L3", direction=direction)
        return None
    segs, ok = parse_polyline(fnd, file, key, cl[key], direction)
    if not ok:
        ctx.out("  L3 %s：折线含非法段，不列片段，不计算里程与过桥"
                % direction)
        fnd.note("派生结果受阻", file, "L3", "crossLine." + key,
                 "折线全部为合法轴向段",
                 "折线含非法段，里程与过桥未核验；另一方向继续",
                 line="L3", direction=direction)
        return None
    if b is None or not b["ok"]:
        fnd.note("派生结果受阻", file, "L3", "crossLine." + key,
                 "桥的几何字段全部可判定",
                 "桥字段存在非法项，裁切未核验", line="L3",
                 direction=direction)
        return None

    before = fnd.count("ERROR")
    pieces, touch_only = clip_direction(ctx, file, b, segs, direction,
                                        want_travel, want_lane)
    total = sum(p["length"] for p in pieces)
    seg_total = sum(s["length"] for s in segs)
    if abs(total - seg_total) > EPS:
        fnd.error("裁切长度不符", file, "L3", "crossLine." + key,
                  "片段之和等于折线逐段长度 %s cm" % fmt_num(seg_total),
                  "%s cm" % fmt_num(total), line="L3", direction=direction)

    ctx.out("  L3 %s（%s）：%d 个点，%d 段，轴向总长 %s cm"
            % (direction, want_travel, len(segs) + 1, len(segs),
               fmt_num(seg_total)))
    for p in pieces:
        ctx.out("    段 %d  入口 %s  出口 %s  方向 %s  车道 %s  长度 %s cm"
                "  累计 %s cm  分区 %s"
                % (p["seg"], fmt_pt(p["start"]), fmt_pt(p["end"]),
                   p["travel"], p["lane"], fmt_num(p["length"]),
                   fmt_num(p["cum"]), p["zone"]))

    zone_len = {"南引道": 0.0, "主桥": 0.0, "北引道": 0.0, "桥外": 0.0}
    for p in pieces:
        zone_len[p["zone"]] = zone_len.get(p["zone"], 0.0) + p["length"]
    bridge_len = zone_len["南引道"] + zone_len["主桥"] + zone_len["北引道"]
    ctx.out("    桥区 %s cm（北引道 %s、主桥 %s、南引道 %s），桥外 %s cm"
            % (fmt_num(bridge_len), fmt_num(zone_len["北引道"]),
               fmt_num(zone_len["主桥"]), fmt_num(zone_len["南引道"]),
               fmt_num(zone_len["桥外"])))

    for p in pieces:
        if p["zone"] == "桥外":
            continue
        if p["lane"] == "横向":
            fnd.error("桥区内横向段", file, "L3",
                      "crossLine.%s[%d]" % (key, p["seg"]),
                      "桥区内只沿车道纵向行驶",
                      "%s -> %s 落在 %s"
                      % (fmt_pt(p["start"]), fmt_pt(p["end"]), p["zone"]),
                      line="L3", direction=direction)
            continue
        if p["lane"] == "越界":
            fnd.error("越界", file, "L3",
                      "crossLine.%s[%d]" % (key, p["seg"]),
                      "x 落在车行道 %s…%s 内"
                      % (fmt_num(b["road"][0]), fmt_num(b["road"][1])),
                      "x = %s（%s）" % (fmt_num(p["start"][0]), p["zone"]),
                      line="L3", direction=direction)
            continue
        if p["lane"] == "路内非车道":
            fnd.error("车道缺失", file, "L3",
                      "crossLine.%s[%d]" % (key, p["seg"]),
                      "x 落在南行或北行车道内",
                      "x = %s 落在车行道但不在任何车道"
                      % fmt_num(p["start"][0]), line="L3",
                      direction=direction)
            continue
        if p["lane"] == "中线":
            fnd.warn("车道待裁定", file, "L3",
                     "crossLine.%s[%d]" % (key, p["seg"]),
                     "x 落在某一条车道内",
                     "x = %s 恰在两条车道共享边界"
                     % fmt_num(p["start"][0]), line="L3",
                     direction=direction)
        elif p["lane"] != want_lane:
            fnd.error("错车道", file, "L3",
                      "crossLine.%s[%d]" % (key, p["seg"]),
                      "%s 走 %s" % (want_travel, want_lane),
                      "%s 走 %s" % (p["travel"], p["lane"]), line="L3",
                      direction=direction)
        if p["travel"] != want_travel:
            fnd.error("逆行", file, "L3",
                      "crossLine.%s[%d]" % (key, p["seg"]),
                      "桥区内按 %s 行进" % want_travel,
                      "%s -> %s 为 %s" % (fmt_pt(p["start"]),
                                          fmt_pt(p["end"]), p["travel"]),
                      line="L3", direction=direction)

    cover = [(min(p["start"][1], p["end"][1]),
              max(p["start"][1], p["end"][1]))
             for p in pieces
             if p["zone"] != "桥外" and p["lane"] != "横向"]
    runs = union_runs(cover)
    entries = 0
    prev_on = False
    for p in pieces:
        on = p["zone"] != "桥外"
        if on and not prev_on:
            entries += 1
        prev_on = on
    if not runs:
        fnd.error("未过桥", file, "L3", "crossLine." + key,
                  "该方向完整穿过桥区 y %s…%s"
                  % (fmt_num(b["y0"]), fmt_num(b["y1"])),
                  "未进入桥区", line="L3", direction=direction)
    elif entries > 1:
        fnd.error("重复过桥", file, "L3", "crossLine." + key,
                  "该方向只进入桥区一次",
                  "按行进顺序进入桥区 %d 次" % entries, line="L3",
                  direction=direction)
    elif abs(runs[0][0] - b["y0"]) > EPS or abs(runs[0][1] - b["y1"]) > EPS:
        fnd.error("未完整过桥", file, "L3", "crossLine." + key,
                  "覆盖桥区 y %s…%s"
                  % (fmt_num(b["y0"]), fmt_num(b["y1"])),
                  "只覆盖 y %s…%s" % (fmt_num(runs[0][0]),
                                      fmt_num(runs[0][1])),
                  line="L3", direction=direction)
    elif fnd.count("ERROR") == before and b["connected"]:
        fnd.note("过桥完整", file, "L3", "crossLine." + key,
                 "覆盖桥区 y %s…%s"
                 % (fmt_num(b["y0"]), fmt_num(b["y1"])),
                 "%s cm" % fmt_num(bridge_len), line="L3",
                 direction=direction)

    if not runs:
        for idx, edge, how in touch_only:
            fnd.error("只触边未贯穿", file, "L3",
                      "crossLine.%s[%d]" % (key, idx),
                      "该方向完整穿过桥区",
                      "折线%s恰在分区边界 y = %s，未进入桥区"
                      % (how, fmt_num(edge)), line="L3", direction=direction)

    if fnd.count("ERROR") != before or not b["connected"]:
        return None
    return {"total": seg_total, "bridge": bridge_len, "outside": zone_len["桥外"],
            "zone": zone_len, "pieces": pieces}


def station_corridor(st):
    """由港湾与下车点推出站点走廊；不可判定时返回 None。"""
    if not isinstance(st, dict):
        return None
    bay = st.get("bay")
    ret = st.get("ret")
    for r in (bay, ret):
        if not isinstance(r, dict):
            return None
        for k in ("y0", "y1"):
            if to_float(r.get(k)) is None:
                return None
    if any(r["y0"] >= r["y1"] for r in (bay, ret)):
        return None
    by0 = to_float(bay["y0"])
    by1 = to_float(bay["y1"])
    ry0 = to_float(ret["y0"])
    ry1 = to_float(ret["y1"])
    lo = min(by1, ry1)
    hi = max(by0, ry0)
    if not lo < hi:
        return None
    return (lo, hi)


def find_station(ds, sid):
    for holder in (ds.get("stops"),):
        if isinstance(holder, list):
            for st in holder:
                if isinstance(st, dict) and st.get("id") == sid:
                    return st
    far = ds.get("far")
    if isinstance(far, dict) and isinstance(far.get("stops"), list):
        for st in far["stops"]:
            if isinstance(st, dict) and st.get("id") == sid:
                return st
    return None


def check_stops_and_uturn(ctx, file, b, ds, cl, res):
    """桥区内是否存在 L3 停靠或引道掉头的静态证据。"""
    fnd = ctx.fnd
    ctx.out("[6] 桥区内停靠与引道掉头的静态证据")
    stops = cl.get("stops")
    if "stops" not in cl:
        fnd.error("输入字段缺失", file, "L3", "crossLine.stops",
                  "非空站表", "（字段不存在）", line="L3")
        return
    if not isinstance(stops, list) or not all(isinstance(x, str) for x in stops):
        fnd.error("字段类型错误", file, "L3", "crossLine.stops", "字符串数组",
                  fmt(stops), line="L3")
        return
    if not stops or any(not x.strip() for x in stops) or len(set(stops)) != len(stops):
        fnd.error("站表非法", file, "L3", "crossLine.stops",
                  "非空且站号唯一", fmt(stops), line="L3")
        return
    if any(sid.startswith("ST") for sid in stops) and stops != ["ST4", "ST10", "ST9"]:
        fnd.error("站表不符", file, "L3", "crossLine.stops",
                  "初版 10.4：ST4、ST10、ST9", fmt(stops), line="L3")
    if b is None or not b["connected"]:
        fnd.note("派生结果受阻", file, "L3", "crossLine.stops",
                 "桥的几何字段全部可判定",
                 "桥字段存在非法项，停靠与掉头未核验", line="L3")
        return
    for sid in stops:
        st = find_station(ds, sid)
        if st is None:
            fnd.error("站点引用缺失", file, "L3", "crossLine.stops",
                      "站点 %s 可在站表中查到" % sid,
                     "站表中查不到该站，桥区内是否停靠未核", line="L3")
            continue
        cor = station_corridor(st)
        cx = to_float(st.get("cx"))
        if cor is None or cx is None:
            fnd.error("站点几何非法", file, "L3", "crossLine.stops",
                      "站点 %s 的 cx 与走廊可判定" % sid,
                     "站点字段缺失或非法，桥区内是否停靠未核", line="L3")
            continue
        inner, kind = overlap(cor[0], cor[1], b["y0"], b["y1"])
        on_bridge_x = b["x0"] - EPS <= cx <= b["x1"] + EPS
        if kind == "正长度":
            shape = "y 范围正长度重叠，cx %s桥面 x 范围"
            shape = shape % ("在" if on_bridge_x else "不在")
        elif kind == "触边":
            shape = "y 范围仅触边（共享边界，不算重叠）"
        else:
            shape = "y 范围不重叠"
        ctx.out("    站点 %s：走廊 y %s…%s，cx %s，与桥区%s"
                % (sid, fmt_num(cor[0]), fmt_num(cor[1]), fmt_num(cx), shape))
        if kind == "正长度" and on_bridge_x:
            fnd.error("桥区内停靠", file, "L3", "crossLine.stops",
                      "桥上不设站台，不作站点停靠，遇人仍须停车（初版 10.2、10.4）",
                      "站点 %s 的走廊 y %s…%s 与桥区正长度重叠，cx = %s 在桥面内"
                      % (sid, fmt_num(cor[0]), fmt_num(cor[1]), fmt_num(cx)),
                      line="L3")
        else:
            fnd.note("桥上无停靠", file, "L3", "crossLine.stops",
                     "站点 %s 不在桥面上" % sid,
                     "走廊 y %s…%s（与桥区%s），cx = %s"
                     % (fmt_num(cor[0]), fmt_num(cor[1]), shape, fmt_num(cx)),
                     DOC_SRC["noStop"], line="L3")
    if res.get("上行") is None or res.get("下行") is None:
        return
    fnd.note("引道掉头", file, "L3", "crossLine.up/down",
             "引道段不出现反向折返", "由逐段方向与同处折返检查覆盖",
             DOC_SRC["noUturn"], line="L3")


def check_timing(ctx, file, b, res):
    """按 BR1 含两端引道的整段限速计算平面匀速时间，斜长只作参考。"""
    fnd = ctx.fnd
    ctx.out("[4] 平面长度、斜长与限速口径时间")
    if b is None or not b["ok"] or "speed" not in b:
        fnd.note("派生结果受阻", file, "L3", "crossLine.loopSec",
                 "桥的限速与几何字段全部可判定",
                 "桥字段存在非法项，限速时间未核验", line="L3")
        return
    if res.get("上行") is None or res.get("下行") is None:
        fnd.note("派生结果受阻", file, "L3", "crossLine.loopSec",
                 "两个方向的裁切都可判定",
                 "至少一个方向未完成裁切，限速时间未核验", line="L3")
        return

    up = res["上行"]
    dn = res["下行"]
    both_bridge = up["bridge"] + dn["bridge"]
    both_outside = up["outside"] + dn["outside"]
    both_total = up["total"] + dn["total"]
    for key, direction, data in (("up", "上行", up), ("down", "下行", dn)):
        if abs(data["total"] - L3_PLAN["oneWay"]) > EPS:
            fnd.error("分向里程不符", file, "L3", "crossLine." + key,
                      "13150 cm", "%s cm" % fmt_num(data["total"]),
                      line="L3", direction=direction)
    if not math.isfinite(both_total):
        fnd.error("里程溢出", file, "L3", "crossLine.up/down",
                  "有限双向里程", fmt([up["total"], dn["total"]]), line="L3")
        return
    res["both_total"] = both_total
    speed = b["speed"]
    ctx.out("  双向平面长度 %s cm：桥区 %s cm、桥外 %s cm"
            % (fmt_num(both_total), fmt_num(both_bridge),
               fmt_num(both_outside)))
    if speed != BRIDGE_SPEED:
        return
    t_all = both_bridge / speed + both_outside / CRUISE_SPEED
    ctx.out("  整段 BR1 按 %s cm/s、桥外按 %s cm/s：%s ÷ %s + %s ÷ %s = %s 秒"
            % (fmt_num(speed), fmt_num(CRUISE_SPEED), fmt_num(both_bridge),
               fmt_num(speed), fmt_num(both_outside), fmt_num(CRUISE_SPEED),
               fmt_num(round(t_all, 4))))
    fnd.note("限速口径时间", file, "L3", "bridge.speed", DOC_SRC["bridgeSpeed"],
             "整段 BR1 限速，双向平面匀速 %s 秒" % fmt_num(round(t_all, 4)),
             "不含回转、停靠、加减速与让行，不能据此推算调度周期", line="L3")
    res["t_all"] = t_all
    res["both_bridge"] = both_bridge
    res["both_outside"] = both_outside


def check_turnaround(ctx, file, b, cl, res):
    """两端回转与整圈 72 秒的证据边界。"""
    fnd = ctx.fnd
    ctx.out("[5] 两端回转与整圈证据")
    up_pts = cl.get("up")
    dn_pts = cl.get("down")
    gaps = None
    if res.get("both_total") is not None:
        g1 = math.dist(up_pts[-1], dn_pts[0])
        g2 = math.dist(dn_pts[-1], up_pts[0])
        if math.isfinite(g1 + g2):
            gaps = (g1, g2)
        else:
            fnd.error("间距溢出", file, "L3", "crossLine.up/down",
                      "有限直线距离", fmt([up_pts[-1], dn_pts[0], dn_pts[-1], up_pts[0]]),
                      line="L3")
    if gaps is not None:
        ctx.out("  上行末点 → 下行首点 %s cm；下行末点 → 上行首点 %s cm；"
                "合计 %s cm（两处直线间距，作下界）"
                % (fmt_num(g1), fmt_num(g2), fmt_num(g1 + g2)))
    else:
        fnd.note("条件缺失未核", file, "L3", "crossLine.up/down",
                 "两向折线端点可判定", "端点不可判定，首尾间距未核", line="L3")

    declared = to_float(cl.get("length"))
    if "length" not in cl:
        fnd.error("输入字段缺失", file, "L3", "crossLine.length", "有限数值",
                  "（字段不存在）", line="L3")
        declared = None
    elif declared is None:
        fnd.error("字段类型错误", file, "L3", "crossLine.length", "有限数值",
                  fmt(cl.get("length")), line="L3")

    if declared is not None and declared <= 0:
        fnd.error("参数非法", file, "L3", "crossLine.length", "正数",
                  fmt_num(declared), line="L3")
        declared = None
    if declared is not None and declared != L3_PLAN["length"]:
        fnd.error("整圈里程不符", file, "L3", "crossLine.length",
                  "27100 cm", "%s cm" % fmt_num(declared), line="L3")
    if declared is not None and res.get("both_total") is not None:
        turn = declared - res["both_total"]
        ctx.out("  表内 length %s cm − 双向折线 %s cm = %s cm（表内回转里程）"
                % (fmt_num(declared), fmt_num(res["both_total"]),
                   fmt_num(turn)))
        if abs(turn - L3_PLAN["turnaround"]) <= EPS:
            fnd.note("回转预留一致", file, "L3", "crossLine.length",
                     "800 cm", "%s cm" % fmt_num(turn),
                     DOC_SRC["turnaround"], line="L3")
        if turn < 0:
            fnd.error("回转里程非法", file, "L3", "crossLine.length",
                      "不小于双向折线长度 %s cm"
                      % fmt_num(res["both_total"]),
                      "%s cm" % fmt_num(turn), line="L3")
        elif abs(turn - L3_PLAN["turnaround"]) > EPS:
            fnd.error("回转预留不符", file, "L3", "crossLine.length",
                      "两端合计预留 800 cm", "%s cm" % fmt_num(turn),
                      DOC_SRC["turnaround"], line="L3")
        if turn >= 0 and gaps is not None and turn + EPS < gaps[0] + gaps[1]:
            fnd.error("回转里程不足", file, "L3", "crossLine.length",
                      "至少覆盖两处直线间距之和 %s cm"
                      % fmt_num(gaps[0] + gaps[1]),
                      "%s cm" % fmt_num(turn),
                      "两处间距是下界，不与回转相加", line="L3")
    elif declared is not None:
        fnd.note("派生结果受阻", file, "L3", "crossLine.length",
                 "双向折线长度可判定", "双向折线未完成复算，回转未核",
                 line="L3")

    loop_sec = to_float(cl.get("loopSec"))
    buses = to_float(cl.get("buses"))
    interval = to_float(cl.get("interval"))
    for k in ("loopSec", "buses", "interval"):
        if k not in cl:
            fnd.error("输入字段缺失", file, "L3", "crossLine." + k, "有限数值",
                      "（字段不存在）", line="L3")
        elif to_float(cl.get(k)) is None:
            fnd.error("字段类型错误", file, "L3", "crossLine." + k, "有限数值",
                      fmt(cl.get(k)), line="L3")
    if loop_sec is not None and loop_sec <= 0:
        fnd.error("参数非法", file, "L3", "crossLine.loopSec",
                  "正数", fmt_num(loop_sec), line="L3")
        loop_sec = None
    if interval is not None and interval <= 0:
        fnd.error("参数非法", file, "L3", "crossLine.interval",
                  "正数", fmt_num(interval), line="L3")
        interval = None
    buses_ok = False
    if buses is not None:
        if buses <= 0 or buses != int(buses):
            fnd.error("车辆数非法", file, "L3", "crossLine.buses", "正整数",
                      fmt_num(buses), line="L3")
        else:
            buses_ok = True
    # 分别核定调度参数，并保留独立的算术检查。
    for key, value in (("loopSec", loop_sec), ("buses", buses if buses_ok else None),
                       ("interval", interval)):
        if value is not None and value != L3_PLAN[key]:
            fnd.error("调度定值不符", file, "L3", "crossLine." + key,
                      str(L3_PLAN[key]), fmt_num(value),
                      "22 第 4.4 节，ST4 错峰发车，时间单位秒", line="L3")
    if loop_sec is not None and buses_ok and interval is not None:
        exp = math.floor(Fraction(loop_sec) / int(buses) + Fraction(1, 2))
        if abs(interval - exp) > EPS:
            fnd.error("班距不符", file, "L3", "crossLine.interval",
                      "%s 秒（整圈 %s ÷ %d 车，四舍五入）"
                      % (fmt_num(exp), fmt_num(loop_sec), int(buses)),
                      "%s 秒" % fmt_num(interval), line="L3")
        else:
            fnd.note("班距内部一致", file, "L3", "crossLine.interval",
                     "%s 秒" % fmt_num(exp), "%s 秒" % fmt_num(interval),
                     "计划值另行核对，实际班距受等发、让行和共用港湾影响",
                     line="L3")
    elif interval is not None and not buses_ok:
        fnd.note("派生结果受阻", file, "L3", "crossLine.interval",
                 "车辆数为正整数", "车辆数非法，班距未核验", line="L3")

    if loop_sec is not None:
        ctx.out("  表内 loopSec %s 秒、buses %s、interval %s"
                % (fmt_num(loop_sec), fmt_num(buses) if buses is not None
                   else fmt(cl.get("buses")),
                   fmt_num(interval) if interval is not None
                   else fmt(cl.get("interval"))))
        if res.get("t_all") is not None:
            ctx.out("  距表内 loopSec %s 秒：整段 BR1 限速口径差 %s 秒，"
                    "不据此倒推停站时间"
                    % (fmt_num(loop_sec), fmt_num(round(loop_sec - res["t_all"], 2))))


def check_crossings(ctx, file, ds, res):
    """穿越关系按连续区间记录，输入结构另作校验。"""
    fnd = ctx.fnd
    ctx.out("[7] 路线与桥区内斑马线的静态关系")
    holder = ds.get("crossCrossings")
    if "crossCrossings" in ds and (not isinstance(holder, list) or not holder):
        fnd.error("斑马线列表非法", file, "L3", "crossCrossings",
                  "非空数组", fmt(holder), line="L3")
        return
    if not isinstance(holder, list):
        fnd.note("条件缺失未核", file, "L3", "crossCrossings",
                 "crossCrossings 为数组", "字段缺失或非法，斑马线关系未核",
                 line="L3")
        return
    if res.get("上行") is None or res.get("下行") is None:
        fnd.note("派生结果受阻", file, "L3", "crossCrossings",
                 "两个方向的裁切都可判定",
                 "至少一个方向未完成裁切，斑马线关系未核", line="L3")
        return
    timed_hits = []
    for i, cr in enumerate(holder):
        field = "crossCrossings[%d]" % i
        if not isinstance(cr, dict):
            fnd.error("字段类型错误", file, "L3", field,
                     "含 x0、x1、y0、y1 的对象", fmt(cr), line="L3")
            continue
        span_x = read_span(fnd, file, "L3", "L3", field, cr, "x0", "x1")
        span_y = read_span(fnd, file, "L3", "L3", field, cr, "y0", "y1")
        if span_x is None or span_y is None:
            continue
        cid = cr.get("id")
        cid = cid if isinstance(cid, str) else "#%d" % i
        hits = []
        for direction in ("上行", "下行"):
            intervals = {}
            for p in res[direction]["pieces"]:
                if p["lane"] not in ("南行车道", "北行车道"):
                    continue
                x = p["start"][0]
                if not (span_x[0] - EPS <= x <= span_x[1] + EPS):
                    continue
                lo = min(p["start"][1], p["end"][1])
                hi = max(p["start"][1], p["end"][1])
                inner, kind = overlap(lo, hi, span_y[0], span_y[1])
                if kind == "正长度":
                    intervals.setdefault(x, []).append(inner)
            for x, runs in intervals.items():
                for lo, hi in union_runs(runs):
                    hits.append((direction, x, lo, hi))
        for direction, x, a, b2 in hits:
            if cid in ("X4", "X5"):
                timed_hits.append((cid, direction, b2 - a))
            fnd.note("路线穿过斑马线", file, "L3", field,
                     "记录路线与桥区内斑马线的静态关系",
                     "%s %s 在 x = %s 穿过 y %s…%s"
                     % (cid, direction, fmt_num(x), fmt_num(a), fmt_num(b2)),
                     DOC_SRC["crossing"], line="L3", direction=direction)
        if not hits:
            fnd.note("路线不穿过斑马线", file, "L3", field,
                     "记录路线与桥区内斑马线的静态关系",
                     "%s 的 y %s…%s 与两向折线无正长度重叠"
                     % (cid, fmt_num(span_y[0]), fmt_num(span_y[1])),
                     line="L3")

    # 只在四次标准穿越都可核实时给出条件估算。无需假定实际等候秒数。
    required = {(cid, dr) for cid in ("X4", "X5") for dr in ("上行", "下行")}
    if (res.get("t_all") is not None and len(timed_hits) == len(required)
            and {(cid, dr) for cid, dr, _ in timed_hits} == required
            and all(abs(length - 300) <= EPS for _, _, length in timed_hits)):
        approach = 300
        target = 300
        decel = 2 * approach / (BRIDGE_SPEED + target)
        extra = sum(decel + length / target - (approach + length) / BRIDGE_SPEED
                    for _, _, length in timed_hits)
        ctx.out("  X4、X5 共 %d 次穿越。假设从 500 匀减速到 300 cm/s、无人、"
                "各区间独立，减速及穿越比全速多 %.2f 秒。"
                "未计恢复加速及等待，不追加到计划周期。" % (len(timed_hits), extra))


def check_l3(ctx, file, ds, b):
    fnd = ctx.fnd
    cl = get_container(fnd, file, "L3", "L3", "crossLine", ds, "crossLine",
                       "对象")
    if cl is None:
        return {}
    check_id(fnd, file, cl, "crossLine", "L3")
    ctx.out("[3] L3 上行 / 下行与桥区裁切")
    res = {}
    res["上行"] = check_direction(ctx, file, b, cl, "上行", "up", "南行",
                                 "南行车道")
    res["下行"] = check_direction(ctx, file, b, cl, "下行", "down", "北行",
                                 "北行车道")
    return res, cl


def check_dataset(ctx, file, ds):
    fnd = ctx.fnd
    ctx.out("")
    ctx.out("---- 输入：%s ----" % file)
    if not isinstance(ds, dict):
        fnd.error("输入结构", file, "整份输入", "<root>", "JSON 对象", fmt(ds))
        ctx.out("  整份输入不是 JSON 对象，BR1 与 L3 全部未核")
        return None
    b = load_bridge(fnd, file, ds)
    if b is None:
        ctx.out("  桥对象缺失或非法；L3 的独立字段继续检查，派生检查未核")
    before = fnd.count("ERROR")
    check_bridge_structure(ctx, file, b)
    if b is not None:
        # 保留分段诊断，但拼接失败的分区不得进入时间或回转计算。
        b["connected"] = b["ok"] and fnd.count("ERROR") == before
    check_main_span(ctx, file, b, ds)
    pair = check_l3(ctx, file, ds, b)
    if not pair:
        return b
    res, cl = pair
    check_timing(ctx, file, b, res)
    check_turnaround(ctx, file, b, cl, res)
    check_stops_and_uturn(ctx, file, b, ds, cl, res)
    check_crossings(ctx, file, ds, res)
    return b


def build_view(ds):
    if not isinstance(ds, dict):
        return None
    v = {"bridge": ds.get("bridge"), "crossLine": ds.get("crossLine")}
    meta = ds.get("meta")
    if isinstance(meta, dict) and isinstance(meta.get("water"), dict):
        v["meta.water.z"] = meta["water"].get("z")
    else:
        v["meta.water.z"] = None
    # 只比较用于推导的站点字段。站表重排和无关站点不影响 L3。
    cl = ds.get("crossLine")
    stops = cl.get("stops") if isinstance(cl, dict) else None
    if isinstance(stops, list):
        for sid in stops:
            if not isinstance(sid, str):
                continue
            st = find_station(ds, sid)
            if st is None:
                continue
            rec = {"cx": st.get("cx")}
            for key in ("bay", "ret"):
                rect = st.get(key)
                if isinstance(rect, dict):
                    rec[key] = {y: rect.get(y) for y in ("y0", "y1")}
            v["stops." + sid] = rec
    crossings = ds.get("crossCrossings")
    if isinstance(crossings, list):
        v["crossCrossings"] = [
            {k: r[k] for k in ("id", "x0", "x1", "y0", "y1") if k in r}
            for r in crossings if isinstance(r, dict)]
    return v


def diff_views(fnd, file, va, vb):
    def rec(a, c, path):
        if isinstance(a, dict) and isinstance(c, dict):
            for k in sorted(set(a) | set(c)):
                sub = (path + "." + k) if path else k
                if k not in a:
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              sub, "原图缺失", "完整版存在该字段",
                              line="两份输入比较")
                elif k not in c:
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              sub, "原图存在该字段", "完整版缺失",
                              line="两份输入比较")
                else:
                    rec(a[k], c[k], sub)
            return
        if isinstance(a, list) and isinstance(c, list):
            n = max(len(a), len(c))
            for i in range(n):
                sub = ("%s[%d]" % (path, i)) if path else ("[%d]" % i)
                if i >= len(a):
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              sub, "原图缺失",
                              "完整版存在该元素", line="两份输入比较")
                elif i >= len(c):
                    fnd.error("输入字段不一致", file, "两份输入比较",
                              sub, "原图存在该元素",
                              "完整版缺失", line="两份输入比较")
                else:
                    rec(a[i], c[i], sub)
            return
        if isinstance(a, bool) != isinstance(c, bool) or a != c:
            fnd.error("输入字段不一致", file, "两份输入比较", path, fmt(a),
                      fmt(c), "期望=原图，实际=完整版", line="两份输入比较")

    rec(va, vb, "")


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
        sys.stderr.reconfigure(encoding="utf-8")
    except (AttributeError, ValueError, OSError):
        pass

    parser = argparse.ArgumentParser(
        prog="check_bridge_route.py",
        description="M13 跨江大桥 BR1 与跨江线 L3 分段复核（只读）",
        allow_abbrev=False)
    parser.add_argument("--root", default=None,
                        help="仓库根目录或副本根目录；缺省时从脚本位置推导")
    args = parser.parse_args(argv)

    root = resolve_root(args.root)
    ctx = Ctx()
    fnd = ctx.fnd
    ctx.out("==== M13 跨江大桥 BR1 与跨江线 L3 分段复核 ====")
    ctx.out("交接基线（M13 任务包）：%s" % BASELINE_COMMIT)
    ctx.out("本检查器不读取 git，也不调用任何外部程序。")
    ctx.out("根目录：%s" % root)

    before = {}
    datasets = {}
    load_failed = False
    for rel in (REL_ORIGINAL, REL_FULL):
        path = root / rel
        if not path.is_file():
            fnd.error("读取失败", rel, "整份输入", "<root>", "可读文件",
                      "（文件不存在）", line="整份输入")
            ctx.out("输入 %s" % rel)
            ctx.out("  读取失败：文件不存在；另一份输入继续检查")
            load_failed = True
            continue
        try:
            digest = sha256_of(path)
        except OSError as exc:
            fnd.error("读取失败", rel, "整份输入", "<root>", "可读文件",
                      str(exc), line="整份输入")
            load_failed = True
            continue
        before[rel] = digest
        ctx.out("输入 %s" % rel)
        ctx.out("  SHA-256（运行前）%s" % digest)
        try:
            datasets[rel] = load_json(path)
        except (OSError, ValueError, RecursionError) as exc:
            fnd.error("JSON 解析失败", rel, "整份输入", "<root>", "合法 JSON",
                      str(exc), line="整份输入")
            ctx.out("  JSON 解析失败：%s；另一份输入继续检查" % exc)
            load_failed = True

    for rel in (REL_ORIGINAL, REL_FULL):
        if rel in datasets:
            check_dataset(ctx, rel, datasets[rel])

    ctx.out("")
    ctx.out("---- 两份输入本轮核对字段比较 ----")
    ctx.out("  比较范围：bridge、crossLine、meta.water.z、L3 站点走廊与 crossCrossings 几何。")
    ctx.out("  不对整份 JSON 求相等；店主、室内功能、摆件等无关字段不参与比较。")
    va = build_view(datasets[REL_ORIGINAL]) \
        if REL_ORIGINAL in datasets else None
    vb = build_view(datasets[REL_FULL]) if REL_FULL in datasets else None
    if va is not None and vb is not None:
        diff_views(fnd, REL_FULL, va, vb)
    else:
        ctx.out("  至少一份输入未能读取或不是 JSON 对象，跨文件比较未执行。")

    ctx.out("")
    ctx.out("---- 输入文件运行后 SHA-256 ----")
    for rel in (REL_ORIGINAL, REL_FULL):
        path = root / rel
        if not path.is_file():
            ctx.out("  %s：文件不存在" % rel)
            continue
        try:
            after = sha256_of(path)
        except OSError as exc:
            ctx.out("  %s：读取失败 %s" % (rel, exc))
            continue
        same = "未变" if before.get(rel) == after else "已变"
        ctx.out("  %s %s（%s）" % (rel, after, same))

    print_findings(ctx, "ERROR", "错误清单（ERROR）")
    print_findings(ctx, "WARN", "待裁定（WARN，不影响退出码）")
    print_findings(ctx, "说明", "已核对一致（说明，不影响退出码）")

    ctx.out("")
    ctx.out("==== 未验证项 ====")
    for s in UNVERIFIED_ITEMS:
        ctx.out("  - %s" % s)

    n_err = fnd.count("ERROR")
    n_warn = fnd.count("WARN")
    n_note = fnd.count("说明")
    ctx.out("")
    ctx.out("==== 结论 ====")
    ctx.out("ERROR %d 项，WARN %d 项，说明 %d 项，未验证项 %d 条"
            % (n_err, n_warn, n_note, len(UNVERIFIED_ITEMS)))
    if load_failed:
        ctx.out("结论：存在读取或解析失败")
        ctx.out("退出码：2")
        return 2
    ctx.out("结论：%s" % ("通过" if n_err == 0 else "失败"))
    ctx.out("退出码：%d" % (0 if n_err == 0 else 1))
    return 0 if n_err == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
