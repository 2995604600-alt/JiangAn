#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M14 桥头通行与让行复核（只读检查器）。

只使用 Python 标准库。不导入、不调用任何合并脚本或其他外部程序来计算期望值。
桥头斑马线、玩家车位、桥头站点与跨江线折线的几何关系都由本检查器从输入自身推导；
初版设计文档与现行布局修订写明的参数只作为带出处的对照值。不写任何输入文件。

诊断分三级：ERROR（数据不一致或结构错误）、WARN（待裁定或资料分歧）、
说明（已核对一致或仅作记录）。只有 ERROR 影响退出码。

退出码：
    0  已执行的确定性检查全部通过
    1  合法 JSON 内的数据不一致或结构错误（存在 ERROR）
    2  参数、文件读取或 JSON 解析错误

用法：
    python -X utf8 Tools/QA/check_bridge_access.py [--root <仓库根目录>]
"""

import argparse
import hashlib
import json
import math
import sys
from pathlib import Path

REL_ORIGINAL = "ArtPreviews/MapDesign/地图摆放数据.json"
REL_FULL = "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json"

BASELINE_COMMIT = "2f49de7a37ec7146fad5fcd64715f9ef06eeb51e"

EPS = 1e-9

# 初版 10.6 的规则值。300 cm 是减速区的几何窗口长度，300 cm/s 是目标速度，
# 两者不是同一个量；本检查器只复算前者，不由前者推算时间。
SLOW_DIST = 300.0
SLOW_SPEED = 300.0

# 初版 10.5 的车身尺寸（Q3 的 ×2 放大），只用于车位容量与余量对照。
CAR_LEN = 397.0
CAR_WID = 256.0
CAR_HEI = 221.0

# 初版 4.6 的玩家半径，只用于桥上人行道两人错身的资料对照。
PLAYER_R = 23.0

# 文档定值只作 WARN 级对照，不写死为确定性要求；确定性要求一律由输入自身推导。
DOC = {
    "crossSpan": 300.0,
    "crossTotal": 4,
    "bayW": 600.0,
    "bayD": 300.0,
    "gapPK1ST4": 150.0,
    "gapPK2ST17": 200.0,
    "platW": 400.0,
    "platD": 120.0,
    "bayW2": 420.0,
    "bayD2": 180.0,
    "retW": 400.0,
    "retD": 200.0,
    "crossW": 300.0,
    "crossD": 600.0,
    "st17Shift": 4700.0,
    "gapST10ST17": 4700.0,
    "gapST17ST15": 3900.0,
    "treeBridgeMin": 200.0,
    "walk": 100.0,
    "nearCrossings": 11,
    "farCrossings": 9,
}

DOC_SRC = {
    "crossing": "初版 10.6 桥头斑马线与让行：车辆在斑马线前 300 cm 减速到 300 cm/s，遇人停车",
    "crossingWho": "初版 10.6：街坊不上桥，斑马线只服务玩家与游客",
    "crossingCount": "初版 4.6 人车分流与让行：街坊只能走人行道、梯坎和 11 条斑马线",
    "farCrossingCount": "现行 22 第 4.4 节，对岸九站九条实体，X3 仅引用 ST9.cross",
    "walk": "初版 10.2 与 10.6：桥上人行道各 100 cm，窄于两岸 300 cm 步道，低于 D9 的 200 cm；D9 针对建筑与车行道之间，桥上无建筑",
    "yield": "初版 4.6 车辆让行：前方 250 cm 内有玩家或街坊、斑马线上有人时停车；进站限速 300 cm/s",
    "bay": "初版 10.5 桥头玩家车位与掉头：PK1 / PK2 各 600×300，每处 1 个车位",
    "bayCur": "现行 22 号 4.9 玩家车位表：PK1 / PK2 各 1 辆",
    "car": "初版 10.5 与 4.1：轿车 cqcar 实测 199×128×110，按 Q3 的 ×2 为 397×256×221",
    "carRaw": "初版附录 C-3：保险杠 x = -97.5…101、轮毂外缘 y = ±64、顶棚 z ≈ 112.5",
    "gap150": "初版 10.5：再往东 150 cm 就是 ST4 港湾（x 2650…3070）",
    "gap200": "现行 22 号 4.4：港湾、站台距 PK2 水平净距 200",
    "st17": "现行 22 号 4.4：ST17 沿用 ST10 规格，向东平移 4700，中心 x = 2900；ST10 与 ST15 均保留，两段站距为 47 m、39 m",
    "st17Cap": "现行 22 号 4.4：ST17 可候车 6 人，容纳公交和三轮各 1 辆；ST4 的 checks.stopRows 容量须与 stops 同编号一致",
    "l3Stops": "现行 22 号 4.4：跨江线 L3 去程为 ST4 → ST10 → ST9，返程相反；初版 10.4 同",
    "stationSpec": "初版 4.4 与第 9 章站规格：站台 400×120、港湾 420×180、返程下车点 400×200、斑马线 300×600",
    "curb": "初版 10.5：从车位直接进引道要穿过桥东侧人行道，该处需断开 180 cm 作坡口；推荐从滨江路 / 对岸路绕行，不跨人行道",
    "uturn": "初版 10.5：桥头不设环岛，用道路回转，回转时限速 300 cm/s；两条引道段禁止掉头",
    "tree": "初版第 3 章补充约定与 10.9：树与桥净距 ≥ 200；北岸树 [1900, -2150] 移到 [2100, -2150]，距桥 200 cm、距 PK1 南缘 150 cm",
    "band": "初版 10.5：港湾带只有 300 cm 深，车位占满整条港湾带",
    "busSlow": "初版 10.4：进站前 300 cm 减速到 300 cm/s（公交进站减速，与斑马线减速不是同一处）",
    "noStop": "初版 10.2 与 10.4：桥上不设站台、不停车",
    "bridgeSpeed": "初版 10.2 桥位与尺寸：限速 500 cm/s",
}

UNVERIFIED_ITEMS = [
    "本检查器不读取 git；实际读取的提交号由核验报告另行记录。",
    "只回溯入口前 300 cm，入线及穿越限速 300 cm/s。加速度曲线、恢复过程和行人等待时长未实测。",
    "停车等待时长未定。初版 4.6 的前方 250 cm 内有人即停车与 10.6 的 300 cm 减速距离分开核对。",
    "公交进站减速（初版 10.4：进站前 300 cm 减速到 300 cm/s）与斑马线减速是两处规则、两个位置，本轮只作区分，不推算 L3 的停站与加减速。",
    "72 秒为时刻表口径，本轮不反推实际整圈用时，不复算回转里程。",
    "PK1 若穿过桥东人行道直入需 180 cm 坡口，仅识别有标记的候选矩形，未验证开口、转弯轨迹或实车通行。",
    "绕行路线与道路回转只核静态几何，不含转弯半径、车身扫掠与动态避让。",
    "车身高度 221 cm 的一半 110.5 cm 在初版中没有给出出处（附录 C-3 只写顶棚 z ≈ 112.5），高度未核。",
    "车位容量按初版 10.5 的 397×256 计算；数据中没有车位容量字段。",
    "桥上人行道 100 cm 与初版 4.6 的「每条路两侧 ≥ 200 cm 人行道」是 10.6 写明的例外；本轮按 10.6 记录，不判错。",
    "22 第 4.4 节规定重叠取最低限速且只计时一次，未验证运行时限速与计时。",
    "树与桥、车位、斑马线的净距按树点坐标计算，不含树冠与碰撞体。",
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


def fmt_rect(r):
    return "x %s…%s，y %s…%s" % (fmt_num(r[0]), fmt_num(r[1]),
                                 fmt_num(r[2]), fmt_num(r[3]))


class Findings(object):
    """诊断条目。level 取 ERROR / WARN / 说明。"""

    def __init__(self):
        self.items = []

    def add(self, level, kind, file, target, field, expected, actual,
            note="", direction=None):
        self.items.append({"level": level, "kind": kind, "file": file,
                           "target": target, "field": field,
                           "expected": expected, "actual": actual,
                           "note": note,
                           "direction": direction if direction is not None
                           else "—"})

    def error(self, kind, file, target, field, expected, actual, note="",
              direction=None):
        self.add("ERROR", kind, file, target, field, expected, actual, note,
                 direction)

    def warn(self, kind, file, target, field, expected, actual, note="",
             direction=None):
        self.add("WARN", kind, file, target, field, expected, actual, note,
                 direction)

    def note(self, kind, file, target, field, expected, actual, note="",
             direction=None):
        self.add("说明", kind, file, target, field, expected, actual, note,
                 direction)

    def count(self, level):
        return sum(1 for it in self.items if it["level"] == level)


class Ctx(object):
    def __init__(self):
        self.fnd = Findings()

    def out(self, s=""):
        sys.stdout.write(str(s) + "\n")


def get_container(fnd, file, target, field, parent, key, want):
    """区分「字段缺失」与「字段类型错误」，返回容器或 None。"""
    if not isinstance(parent, dict) or key not in parent:
        fnd.error("输入字段缺失", file, target, field, want, "（字段不存在）")
        return None
    val = parent[key]
    if val is None:
        fnd.error("字段类型错误", file, target, field, want, "null")
        return None
    if not isinstance(val, dict):
        fnd.error("字段类型错误", file, target, field, want, fmt(val))
        return None
    return val


def get_number(fnd, file, target, field, parent, key, want="有限数值",
               direction=None):
    """读取一个数值字段；缺失、null、布尔、非有限值与超大整数都拒绝。"""
    if not isinstance(parent, dict) or key not in parent:
        fnd.error("输入字段缺失", file, target, field, want, "（字段不存在）",
                  direction=direction)
        return None
    raw = parent[key]
    val = to_float(raw)
    if val is None:
        kind = "字段类型错误" if isinstance(raw, bool) or raw is None \
            else "坐标非法"
        fnd.error(kind, file, target, field, want, fmt(raw), direction=direction,
                  note="拒绝布尔、null、非数值、非有限值与超大整数")
        return None
    return val


def read_span(fnd, file, target, field, holder, k0, k1, direction=None):
    """读取一段区间 {k0, k1}，返回 (lo, hi) 或 None。"""
    if not isinstance(holder, dict):
        fnd.error("字段类型错误", file, target, field,
                  "含 %s 与 %s 的对象" % (k0, k1), fmt(holder),
                  direction=direction)
        return None
    a = get_number(fnd, file, target, field + "." + k0, holder, k0,
                   direction=direction)
    if a is None:
        return None
    b = get_number(fnd, file, target, field + "." + k1, holder, k1,
                   direction=direction)
    if b is None:
        return None
    if not a < b or not math.isfinite(b - a):
        fnd.error("区间非法", file, target, field, "%s 小于 %s" % (k0, k1),
                  fmt([a, b]), direction=direction)
        return None
    return (a, b)


def read_rect(fnd, file, target, field, holder, direction=None):
    """读取一个轴对齐矩形，返回 (x0, x1, y0, y1) 或 None。"""
    sx = read_span(fnd, file, target, field, holder, "x0", "x1",
                   direction=direction)
    if sx is None:
        return None
    sy = read_span(fnd, file, target, field, holder, "y0", "y1",
                   direction=direction)
    if sy is None:
        return None
    return (sx[0], sx[1], sy[0], sy[1])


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


def rect_relation(a, b):
    """两个轴对齐矩形 a、b（各为 x0, x1, y0, y1）的关系。

    返回 (形态, x 间隙, y 间隙)。形态取 正面积相交 / 共边 / 角点 / 不相交。
    间隙只在投影分离时为正；投影有正长度重叠或恰好相接时记 0。
    """
    dx = max(a[0], b[0]) - min(a[1], b[1])
    dy = max(a[2], b[2]) - min(a[3], b[3])
    if dx < -EPS and dy < -EPS:
        return "正面积相交", 0.0, 0.0
    if abs(dx) <= EPS and dy < -EPS:
        return "共边", 0.0, 0.0
    if dx < -EPS and abs(dy) <= EPS:
        return "共边", 0.0, 0.0
    if abs(dx) <= EPS and abs(dy) <= EPS:
        return "角点", 0.0, 0.0
    return "不相交", max(dx, 0.0), max(dy, 0.0)


def h_gap(rel):
    """只将 x 方向间隙用于水平净距对照。"""
    kind, gx, gy = rel
    if kind != "不相交":
        return 0.0
    if gy <= EPS and gx > EPS:
        return gx
    return None


def rel_text(rel):
    kind, gx, gy = rel
    if kind == "正面积相交":
        return "正面积相交"
    if kind == "共边":
        return "共边（共享边界线段）"
    if kind == "角点":
        return "角点（只共享一个点）"
    if gx <= EPS and gy > EPS:
        return "不相交（纵向净距 %s cm）" % fmt_num(gy)
    g = h_gap(rel)
    if g is None:
        return "不相交（对角分离，x 间隙 %s、y 间隙 %s）" % (fmt_num(gx),
                                                        fmt_num(gy))
    return "不相交（水平净距 %s cm）" % fmt_num(g)


def point_rect(px, py, r):
    """点到矩形 r 的位置。返回 dict：strict、on_edge、gx、gy、gap。"""
    gx = 0.0
    if px < r[0] - EPS:
        gx = r[0] - px
    elif px > r[1] + EPS:
        gx = px - r[1]
    gy = 0.0
    if py < r[2] - EPS:
        gy = r[2] - py
    elif py > r[3] + EPS:
        gy = py - r[3]
    strict = (r[0] + EPS < px < r[1] - EPS) and (r[2] + EPS < py < r[3] - EPS)
    on_edge = (gx <= EPS and gy <= EPS) and not strict
    if gx > EPS and gy > EPS:
        gap = math.hypot(gx, gy)
    elif gx > EPS:
        gap = gx
    else:
        gap = gy
    return {"strict": strict, "on_edge": on_edge, "gx": gx, "gy": gy,
            "gap": gap}


def collect_by_id(fnd, file, field, holder, want_ids):
    """按编号定位列表元素。返回 (编号 -> 元素, 出现次数)。

    不依赖数组顺序；重复编号、缺号、非对象元素与非法编号都记 ERROR。
    """
    found = {}
    seen = {}
    if not isinstance(holder, list):
        if holder is None:
            fnd.error("输入字段缺失", file, "编号列表", field, "数组",
                      "（字段不存在）")
        else:
            fnd.error("字段类型错误", file, "编号列表", field, "数组",
                      fmt(holder))
        return found, seen
    for i, item in enumerate(holder):
        sub = "%s[%d]" % (field, i)
        if not isinstance(item, dict):
            fnd.error("字段类型错误", file, "编号列表", sub, "含 id 的对象",
                      fmt(item))
            continue
        raw = item.get("id")
        if "id" not in item:
            fnd.error("输入字段缺失", file, "编号列表", sub + ".id", "字符串",
                      "（字段不存在）")
            continue
        if not isinstance(raw, str) or not raw:
            fnd.error("编号非法", file, "编号列表", sub + ".id", "非空字符串",
                      fmt(raw))
            continue
        seen[raw] = seen.get(raw, 0) + 1
        if raw in found:
            fnd.error("编号重复", file, raw, sub + ".id", "编号唯一",
                      "出现 %d 次" % seen[raw])
            continue
        found[raw] = item
    for raw, n in sorted(seen.items()):
        if n > 1:
            fnd.error("编号重复", file, raw, field + ".id", "编号唯一",
                      "出现 %d 次" % n)
    for want in want_ids:
        if want not in found:
            fnd.error("编号缺失", file, want, field, "含编号 %s 的记录" % want,
                      "（未找到）")
    return found, seen

# ------------------------------------------------------------------ 桥几何

def load_bridge(fnd, file, ds):
    """读取并校验 BR1 中本轮用到的几何字段；返回规范化字典或 None。"""
    br = get_container(fnd, file, "BR1", "bridge", ds, "bridge", "对象")
    if br is None:
        return None
    ok = True
    b = {"ok": True}
    if br.get("id") != "BR1":
        fnd.error("编号不符" if "id" in br else "输入字段缺失", file, "BR1",
                  "bridge.id", "BR1", fmt(br.get("id")))
    for k in ("x0", "x1", "y0", "y1"):
        v = get_number(fnd, file, "BR1", "bridge." + k, br, k)
        if v is None:
            ok = False
        else:
            b[k] = v
    if ok and not (b["x0"] < b["x1"]):
        fnd.error("区间非法", file, "BR1", "bridge.x0/x1", "x0 小于 x1",
                  fmt([b["x0"], b["x1"]]))
        ok = False
    if ok and not (b["y0"] < b["y1"]):
        fnd.error("区间非法", file, "BR1", "bridge.y0/y1", "y0 小于 y1",
                  fmt([b["y0"], b["y1"]]))
        ok = False

    for key in ("road", "walkW", "walkE"):
        holder = get_container(fnd, file, "BR1", "bridge." + key, br, key,
                               "含 x0 与 x1 的对象")
        span = read_span(fnd, file, "BR1", "bridge." + key, holder,
                         "x0", "x1") if holder is not None else None
        if span is None:
            ok = False
        else:
            b[key] = span

    lanes = get_container(fnd, file, "BR1", "bridge.lanes", br, "lanes",
                          "含 south 与 north 的对象")
    if lanes is None:
        ok = False
    else:
        for key in ("south", "north"):
            holder = get_container(fnd, file, "BR1", "bridge.lanes." + key,
                                   lanes, key, "含 x0 与 x1 的对象")
            span = read_span(fnd, file, "BR1", "bridge.lanes." + key, holder,
                             "x0", "x1") if holder is not None else None
            if span is None:
                ok = False
            else:
                b["lane_" + key] = span

    for key in ("northApproach", "southApproach"):
        holder = get_container(fnd, file, "BR1", "bridge." + key, br, key,
                               "含 y0 与 y1 的对象")
        span = read_span(fnd, file, "BR1", "bridge." + key, holder,
                         "y0", "y1") if holder is not None else None
        if span is None:
            ok = False
        else:
            b[key] = span

    main = get_container(fnd, file, "BR1", "bridge.main", br, "main",
                         "含 y0 与 y1 的对象")
    if main is None:
        ok = False
    else:
        span = read_span(fnd, file, "BR1", "bridge.main", main, "y0", "y1")
        if span is None:
            ok = False
        else:
            b["main_y"] = span

    if ok:
        # 相邻拼接：缝隙与正面积重叠是确定性错误，共享边界只记说明。
        for field, left, right in (
                ("bridge.x0/walkW.x0", b["x0"], b["walkW"][0]),
                ("bridge.walkW.x1/road.x0", b["walkW"][1], b["road"][0]),
                ("bridge.road.x1/walkE.x0", b["road"][1], b["walkE"][0]),
                ("bridge.walkE.x1/bridge.x1", b["walkE"][1], b["x1"]),
                ("bridge.road.x0/lanes.south.x0", b["road"][0],
                 b["lane_south"][0]),
                ("bridge.lanes.south.x1/lanes.north.x0", b["lane_south"][1],
                 b["lane_north"][0]),
                ("bridge.lanes.north.x1/road.x1", b["lane_north"][1],
                 b["road"][1])):
            d = right - left
            if d > EPS:
                fnd.error("缝隙", file, "BR1", field, "两块在 x 方向相接",
                          "缝隙 %s cm" % fmt_num(d))
                ok = False
            elif d < -EPS:
                fnd.error("正面积重叠", file, "BR1", field, "两块在 x 方向相接",
                          "重叠 %s cm" % fmt_num(-d))
                ok = False
        for field, left, right in (
                ("bridge.y0/southApproach.y0", b["y0"], b["southApproach"][0]),
                ("bridge.southApproach.y1/main.y0", b["southApproach"][1],
                 b["main_y"][0]),
                ("bridge.main.y1/northApproach.y0", b["main_y"][1],
                 b["northApproach"][0]),
                ("bridge.northApproach.y1/bridge.y1", b["northApproach"][1],
                 b["y1"])):
            d = right - left
            if d > EPS:
                fnd.error("缝隙", file, "BR1", field, "两块在 y 方向相接",
                          "缝隙 %s cm" % fmt_num(d))
                ok = False
            elif d < -EPS:
                fnd.error("正面积重叠", file, "BR1", field, "两块在 y 方向相接",
                          "重叠 %s cm" % fmt_num(-d))
                ok = False
        if b["lane_south"][0] > b["lane_north"][0] + EPS:
            fnd.error("车道次序不符", file, "BR1", "bridge.lanes",
                      "南行车道在北行车道的低 x 侧",
                      "南行 x %s…%s，北行 x %s…%s"
                      % (fmt_num(b["lane_south"][0]),
                         fmt_num(b["lane_south"][1]),
                         fmt_num(b["lane_north"][0]),
                         fmt_num(b["lane_north"][1])),
                      "初版 10.2 与 10.4：靠右行驶")
            ok = False
    b["ok"] = ok
    return b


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


def zone_of(b, y):
    if y < b["y0"] - EPS or y > b["y1"] + EPS:
        return "桥外"
    if y < b["main_y"][0]:
        return "南引道"
    if y < b["main_y"][1]:
        return "主桥"
    return "北引道"


# ------------------------------------------------------------------ 折线裁切

def parse_polyline(fnd, file, key, pts, dir_label):
    """逐段解析轴向折线。返回 (segs, ok)。"""
    segs = []
    fld = "crossLine." + key
    if pts is None:
        fnd.error("字段类型错误", file, "L3", fld, "数组", "null",
                  direction=dir_label)
        return segs, False
    if not isinstance(pts, list):
        fnd.error("字段类型错误", file, "L3", fld, "数组", fmt(pts),
                  direction=dir_label)
        return segs, False
    if len(pts) < 2:
        fnd.error("输入字段缺失", file, "L3", fld, "至少 2 个点", fmt(pts),
                  direction=dir_label)
        return segs, False
    p2 = []
    for i, q in enumerate(pts):
        if q is None:
            fnd.error("字段类型错误", file, "L3", "%s[%d]" % (fld, i),
                      "[x, y] 有限数值", "null", direction=dir_label)
            return segs, False
        if not (isinstance(q, list) and len(q) == 2
                and is_num(q[0]) and is_num(q[1])):
            fnd.error("坐标非法", file, "L3", "%s[%d]" % (fld, i),
                      "[x, y] 有限数值", fmt(q), direction=dir_label,
                      note="拒绝布尔、null、非数值、非有限值与超大整数")
            return segs, False
        p2.append((to_float(q[0]), to_float(q[1])))
    ok = True
    for i in range(len(p2) - 1):
        a = p2[i]
        c = p2[i + 1]
        dx = c[0] - a[0]
        dy = c[1] - a[1]
        if not math.isfinite(abs(dx) + abs(dy)):
            fnd.error("里程溢出", file, "L3", "%s[%d]" % (fld, i),
                      "有限段长", fmt([a, c]), direction=dir_label)
            return [], False
        if abs(dx) <= EPS and abs(dy) <= EPS:
            fnd.error("退化段", file, "L3", "%s[%d]" % (fld, i), "非退化段",
                      "%s -> %s" % (fmt_pt(a), fmt_pt(c)),
                      direction=dir_label)
            ok = False
            continue
        if abs(dx) > EPS and abs(dy) > EPS:
            fnd.error("斜段", file, "L3", "%s[%d]" % (fld, i),
                      "轴向段（dx=0 或 dy=0）",
                      "%s -> %s" % (fmt_pt(a), fmt_pt(c)),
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
            fnd.error("同处折返", file, "L3", "%s[%d]" % (fld, q["index"]),
                      "相邻段不沿同一直线反向折返",
                      "前段 %s -> %s；后段 %s -> %s"
                      % (fmt_pt(p["start"]), fmt_pt(p["end"]),
                         fmt_pt(q["start"]), fmt_pt(q["end"])),
                      direction=dir_label,
                      note="引道段禁止掉头（初版 10.2、10.5、10.7）")
            ok = False
    return segs, ok


def clip_direction(b, segs):
    """把折线逐段裁切到桥区各分区，按行进顺序返回带里程的片段。"""
    bounds_y = [b["y0"], b["main_y"][0], b["main_y"][1], b["y1"]]
    pieces = []
    cum = 0.0
    for s in segs:
        a = s["start"]
        c = s["end"]
        if s["axis"] == "y":
            x = a[0]
            lo = min(a[1], c[1])
            hi = max(a[1], c[1])
            on_x = b["x0"] - EPS <= x <= b["x1"] + EPS
            travel = "南行" if s["dy"] < 0 else "北行"
            subs = split_by_bounds(lo, hi, bounds_y) if on_x else [(lo, hi)]
            if travel == "南行":
                subs = list(reversed(subs))
            for sub_lo, sub_hi in subs:
                mid = (sub_lo + sub_hi) / 2.0
                zone = zone_of(b, mid) if on_x else "桥外"
                length = sub_hi - sub_lo
                if travel == "南行":
                    p0 = (x, sub_hi)
                    p1 = (x, sub_lo)
                else:
                    p0 = (x, sub_lo)
                    p1 = (x, sub_hi)
                lane = lane_of(b, x) if zone != "桥外" else "—"
                pieces.append({"seg": s["index"], "axis": "y", "zone": zone,
                               "start": p0, "end": p1, "travel": travel,
                               "lane": lane, "length": length,
                               "s0": cum, "s1": cum + length})
                cum += length
        else:
            y = a[1]
            lo = min(a[0], c[0])
            hi = max(a[0], c[0])
            travel = "东行" if s["dx"] > 0 else "西行"
            in_y = b["y0"] + EPS < y < b["y1"] - EPS
            subs = split_by_bounds(lo, hi, [b["x0"], b["x1"]]) \
                if in_y else [(lo, hi)]
            if travel == "西行":
                subs = list(reversed(subs))
            for sub_lo, sub_hi in subs:
                length = sub_hi - sub_lo
                mid_x = (sub_lo + sub_hi) / 2.0
                inside_x = b["x0"] - EPS <= mid_x <= b["x1"] + EPS
                zone = "桥外"
                if in_y and inside_x:
                    zone = zone_of(b, y)
                if travel == "东行":
                    p0 = (sub_lo, y)
                    p1 = (sub_hi, y)
                else:
                    p0 = (sub_hi, y)
                    p1 = (sub_lo, y)
                pieces.append({"seg": s["index"], "axis": "x", "zone": zone,
                               "start": p0, "end": p1, "travel": travel,
                               "lane": "横向" if zone != "桥外" else "—",
                               "length": length, "s0": cum, "s1": cum + length})
                cum += length
    return pieces


def piece_at(pieces, s):
    for p in pieces:
        if p["s0"] - EPS <= s <= p["s1"] + EPS:
            return p
    return None


def point_at(pieces, s):
    if not pieces:
        return None
    p = piece_at(pieces, s)
    if p is None:
        if s <= pieces[0]["s0"] + EPS:
            return pieces[0]["start"]
        return pieces[-1]["end"]
    if p["length"] <= EPS:
        return p["start"]
    t = (s - p["s0"]) / p["length"]
    t = min(1.0, max(0.0, t))
    return (p["start"][0] + (p["end"][0] - p["start"][0]) * t,
            p["start"][1] + (p["end"][1] - p["start"][1]) * t)


def zone_runs(pieces, s_lo, s_hi):
    """里程区间 [s_lo, s_hi] 按途经分区如实拆分，不强行截在引道。"""
    runs = []
    for p in pieces:
        a = max(s_lo, p["s0"])
        c = min(s_hi, p["s1"])
        if c - a > EPS:
            runs.append({"zone": p["zone"], "s0": a, "s1": c, "seg": p["seg"]})
    merged = []
    for r in runs:
        if (merged and merged[-1]["zone"] == r["zone"]
                and abs(merged[-1]["s1"] - r["s0"]) <= EPS):
            merged[-1]["s1"] = r["s1"]
        else:
            merged.append(dict(r))
    return merged


def crossing_runs(pieces, rect):
    """折线与斑马线矩形的相交里程段；共线拆点合并为一次穿越。"""
    cx0, cx1, cy0, cy1 = rect
    iv = []
    for p in pieces:
        if p["axis"] == "y":
            x = p["start"][0]
            if not (cx0 - EPS <= x <= cx1 + EPS):
                continue
            lo = min(p["start"][1], p["end"][1])
            hi = max(p["start"][1], p["end"][1])
            if hi - lo <= EPS:
                continue
            inner, kind = overlap(lo, hi, cy0, cy1)
            if kind != "正长度":
                continue
            t0 = (inner[0] - lo) / (hi - lo)
            t1 = (inner[1] - lo) / (hi - lo)
            if p["end"][1] < p["start"][1]:
                t0, t1 = 1.0 - t1, 1.0 - t0
            iv.append((p["s0"] + t0 * p["length"],
                       p["s0"] + t1 * p["length"], "y"))
        else:
            y = p["start"][1]
            if not (cy0 + EPS < y < cy1 - EPS):
                continue
            lo = min(p["start"][0], p["end"][0])
            hi = max(p["start"][0], p["end"][0])
            if hi - lo <= EPS:
                continue
            inner, kind = overlap(lo, hi, cx0, cx1)
            if kind != "正长度":
                continue
            t0 = (inner[0] - lo) / (hi - lo)
            t1 = (inner[1] - lo) / (hi - lo)
            if p["end"][0] < p["start"][0]:
                t0, t1 = 1.0 - t1, 1.0 - t0
            iv.append((p["s0"] + t0 * p["length"],
                       p["s0"] + t1 * p["length"], "x"))
    iv.sort()
    runs = []
    for a, c, axis in iv:
        if runs and a <= runs[-1]["s1"] + EPS:
            runs[-1]["s1"] = max(runs[-1]["s1"], c)
            runs[-1]["axes"].add(axis)
        else:
            runs.append({"s0": a, "s1": c, "axes": set([axis])})
    return runs


# ------------------------------------------------------------------ 斑马线条数

def count_station_crossings(holder):
    n = 0
    if isinstance(holder, list):
        for it in holder:
            if isinstance(it, dict) and isinstance(it.get("cross"), dict):
                n += 1
    return n


def count_plain_crossings(holder):
    n = 0
    if isinstance(holder, list):
        for it in holder:
            if isinstance(it, dict):
                n += 1
    return n


# ------------------------------------------------------------------ 问题一

def check_crossings_geometry(ctx, file, ds, b):
    """按编号定位 X4、X5，核对所属引道、四条横带覆盖、越界与主桥边界。"""
    fnd = ctx.fnd
    ctx.out("[1] 桥头斑马线 X4 / X5：所属引道、横带覆盖与主桥边界")
    if "crossCrossings" not in ds:
        fnd.error("输入字段缺失", file, "斑马线", "crossCrossings", "非空数组",
                  "（字段不存在）")
        return {}
    holder = ds.get("crossCrossings")
    if not isinstance(holder, list) or not holder:
        fnd.error("斑马线列表非法", file, "斑马线", "crossCrossings", "非空数组",
                  fmt(holder))
        return {}
    found, _ = collect_by_id(fnd, file, "crossCrossings", holder, ["X4", "X5"])
    if b is None or not b["ok"]:
        fnd.note("派生结果受阻", file, "斑马线", "crossCrossings",
                 "桥的几何字段全部可判定",
                 "桥字段存在缺失或非法项，斑马线覆盖未核验")
        return {}
    res = {}
    bands = (("西人行道", b["walkW"]), ("南行车道", b["lane_south"]),
             ("北行车道", b["lane_north"]), ("东人行道", b["walkE"]))
    outer = (b["x0"], b["x1"], b["y0"], b["y1"])
    zones = (("南引道", b["southApproach"]), ("主桥", b["main_y"]),
             ("北引道", b["northApproach"]))
    want_zone = {"X4": "北引道", "X5": "南引道"}
    for cid in ("X4", "X5"):
        if cid not in found:
            continue
        rect = read_rect(fnd, file, cid, "crossCrossings." + cid, found[cid])
        if rect is None:
            continue
        res[cid] = rect
        x0, x1, y0, y1 = rect
        ctx.out("  %s：%s，横跨宽 %s cm，纵深 %s cm"
                % (cid, fmt_rect(rect), fmt_num(x1 - x0), fmt_num(y1 - y0)))
        if x0 < b["x0"] - EPS or x1 > b["x1"] + EPS:
            fnd.error("斑马线越界", file, cid,
                      "crossCrossings.%s.x0/x1" % cid,
                      "x 落在桥外框 %s…%s 内"
                      % (fmt_num(b["x0"]), fmt_num(b["x1"])),
                      "x %s…%s" % (fmt_num(x0), fmt_num(x1)))
        if y0 < b["y0"] - EPS or y1 > b["y1"] + EPS:
            fnd.error("斑马线越界", file, cid,
                      "crossCrossings.%s.y0/y1" % cid,
                      "y 落在桥外框 %s…%s 内"
                      % (fmt_num(b["y0"]), fmt_num(b["y1"])),
                      "y %s…%s" % (fmt_num(y0), fmt_num(y1)))
        inside_outer = (x0 >= b["x0"] - EPS and x1 <= b["x1"] + EPS
                       and y0 >= b["y0"] - EPS and y1 <= b["y1"] + EPS)
        fnd.note("与桥外框的关系", file, cid, "crossCrossings.%s" % cid,
                 "完全落在桥外框内",
                 "完全落在桥外框内（与外框正面积重叠，重叠面积等于斑马线自身）"
                 if inside_outer else rel_text(rect_relation(rect, outer)))

        for name, span in bands:
            inner, kind = overlap(x0, x1, span[0], span[1])
            full = (x0 <= span[0] + EPS) and (x1 >= span[1] - EPS)
            want = "%s x %s…%s 被完整覆盖" % (name, fmt_num(span[0]),
                                              fmt_num(span[1]))
            if full:
                fnd.note("完整横跨", file, cid,
                         "crossCrossings.%s × %s" % (cid, name), want,
                         "斑马线 x %s…%s" % (fmt_num(x0), fmt_num(x1)))
            elif kind == "正长度":
                fnd.error("斑马线漏跨", file, cid,
                          "crossCrossings.%s × %s" % (cid, name), want,
                          "只覆盖 x %s…%s（部分覆盖）"
                          % (fmt_num(inner[0]), fmt_num(inner[1])))
            elif kind == "触边":
                fnd.error("斑马线只触边", file, cid,
                          "crossCrossings.%s × %s" % (cid, name), want,
                          "只在 x = %s 触边，未横跨" % fmt_num(inner[0]))
            else:
                fnd.error("斑马线漏跨", file, cid,
                          "crossCrossings.%s × %s" % (cid, name), want,
                          "与该带无重叠")

        wz = want_zone.get(cid)
        for zname, zspan in zones:
            inner, kind = overlap(y0, y1, zspan[0], zspan[1])
            if zname == wz:
                want = "y 完整落在%s %s…%s 内" % (zname, fmt_num(zspan[0]),
                                                  fmt_num(zspan[1]))
                if (kind == "正长度" and y0 >= zspan[0] - EPS
                        and y1 <= zspan[1] + EPS):
                    fnd.note("完整落在所属引道", file, cid,
                             "crossCrossings.%s.y0/y1" % cid, want,
                             "y %s…%s" % (fmt_num(y0), fmt_num(y1)))
                else:
                    fnd.error("斑马线不在所属引道", file, cid,
                              "crossCrossings.%s.y0/y1" % cid, want,
                              "y %s…%s（重叠形态 %s）"
                              % (fmt_num(y0), fmt_num(y1), kind))
            elif kind == "正长度":
                fnd.error("斑马线跨分区", file, cid,
                          "crossCrossings.%s.y0/y1" % cid,
                          "不与%s有正长度重叠" % zname,
                          "y 重叠 %s…%s" % (fmt_num(inner[0]),
                                            fmt_num(inner[1])))

        mrel = rect_relation(
            rect, (b["x0"], b["x1"], b["main_y"][0], b["main_y"][1]))
        if mrel[0] == "正面积相交":
            fnd.error("斑马线侵入主桥", file, cid, "crossCrossings.%s" % cid,
                      "不与主桥 y %s…%s 有正面积重叠"
                      % (fmt_num(b["main_y"][0]), fmt_num(b["main_y"][1])),
                      "y %s…%s" % (fmt_num(y0), fmt_num(y1)))
        elif mrel[0] == "共边":
            sx0 = max(x0, b["x0"])
            sx1 = min(x1, b["x1"])
            fnd.note("与主桥共享边界", file, cid, "crossCrossings.%s" % cid,
                     "只共享边界线段，不重叠",
                     "共享 y = %s，线段 x %s…%s，长 %s cm"
                     % (fmt_num(max(y0, b["main_y"][0])), fmt_num(sx0),
                        fmt_num(sx1), fmt_num(sx1 - sx0)))
        else:
            fnd.note("与主桥分离", file, cid, "crossCrossings.%s" % cid,
                     "不与主桥有正面积重叠", rel_text(mrel))

        meta = ds.get("meta")
        river = meta.get("river") if isinstance(meta, dict) else None
        if isinstance(river, dict):
            ry = read_span(fnd, file, cid, "meta.river", river, "y0", "y1")
            if ry is not None:
                inner, kind = overlap(y0, y1, ry[0], ry[1])
                fnd.note("与江面的关系", file, cid,
                         "crossCrossings.%s × meta.river" % cid,
                         "记录斑马线与江面 y 范围的关系",
                         "江面 y %s…%s，重叠形态 %s"
                         % (fmt_num(ry[0]), fmt_num(ry[1]), kind))

        if abs((y1 - y0) - DOC["crossSpan"]) <= EPS:
            fnd.note("与初版一致", file, cid, "crossCrossings.%s 纵深" % cid,
                     "%s cm" % fmt_num(DOC["crossSpan"]),
                     "%s cm" % fmt_num(y1 - y0), DOC_SRC["crossing"])
        else:
            fnd.warn("与初版不一致", file, cid, "crossCrossings.%s 纵深" % cid,
                     "%s cm" % fmt_num(DOC["crossSpan"]),
                     "%s cm" % fmt_num(y1 - y0), DOC_SRC["crossing"])

    fnd.note("斑马线服务对象", file, "X4/X5", "crossCrossings",
             "只服务玩家与游客；街坊不上桥",
             "初版 4.6 的 11 条斑马线是北岸街坊可用集合，不含 X4 / X5",
             DOC_SRC["crossingWho"])
    for name, span in (("西人行道", b["walkW"]), ("东人行道", b["walkE"])):
        w = span[1] - span[0]
        if abs(w - DOC["walk"]) <= EPS:
            fnd.note("与初版一致", file, "BR1", "bridge.%s 宽度" % name,
                     "%s cm" % fmt_num(DOC["walk"]), "%s cm" % fmt_num(w),
                     DOC_SRC["walk"])
        else:
            fnd.warn("与初版不一致", file, "BR1", "bridge.%s 宽度" % name,
                     "%s cm" % fmt_num(DOC["walk"]), "%s cm" % fmt_num(w),
                     DOC_SRC["walk"])
        need = 2 * 2 * PLAYER_R
        if w + EPS >= need:
            fnd.note("两人错身可容", file, "BR1", "bridge.%s 宽度" % name,
                     "不小于两人直径之和 %s cm" % fmt_num(need),
                     "%s cm（余 %s cm）" % (fmt_num(w), fmt_num(w - need)),
                     "玩家半径 %s cm 来自初版 10.6，数据中无对应字段"
                     % fmt_num(PLAYER_R))
        else:
            fnd.warn("两人错身不足", file, "BR1", "bridge.%s 宽度" % name,
                     "不小于两人直径之和 %s cm" % fmt_num(need),
                     "%s cm" % fmt_num(w),
                     "玩家半径 %s cm 来自初版 10.6，数据中无对应字段"
                     % fmt_num(PLAYER_R))

    near_n = (count_station_crossings(ds.get("stops"))
              + count_plain_crossings(ds.get("extraCrossings")))
    far = ds.get("far")
    far_n = 0
    if isinstance(far, dict):
        far_n = (count_station_crossings(far.get("stops"))
                 + count_plain_crossings(far.get("crossings")))
        # M14 的局部桥头夹具可仅含 ST10/15/17。出现共享站或完整岸线时必须校验引用。
        stations = far.get("stops")
        targets = [s for s in stations if isinstance(s, dict) and s.get("id") == "ST9"] if isinstance(stations, list) else []
        refs = far.get("crossingAliases")
        if targets or refs is not None or far_n >= DOC["farCrossings"] or far.get("crossings"):
            if (refs != {"X3": "ST9.cross"} or far.get("crossings") != [] or
                    len(targets) != 1 or not isinstance(targets[0].get("cross"), dict)
                    or far_n != DOC["farCrossings"]):
                fnd.error("共享横道错误", file, "X3", "far.crossingAliases",
                          "X3 → ST9.cross，九站九条实体，far.crossings 为空数组",
                          "引用 %s，ST9 %d 个，实体 %d 条" % (refs, len(targets), far_n),
                          DOC_SRC["farCrossingCount"])
    for label, field, got, want, src in (
            ("北岸斑马线", "stops.cross + extraCrossings", near_n,
             DOC["nearCrossings"], DOC_SRC["crossingCount"]),
            ("对岸斑马线", "far.stops.cross + far.crossings", far_n,
             DOC["farCrossings"], DOC_SRC["farCrossingCount"])):
        if got == want:
            fnd.note("与现行布局一致", file, label, field, "%d 条" % want,
                     "%d 条" % got, src)
        else:
            fnd.warn("与现行布局不一致", file, label, field, "%d 条" % want,
                     "%d 条" % got, src)
    return res


# ------------------------------------------------------------------ 问题二

def check_crossing_events(ctx, file, ds, b, crossing_rects):
    """按行进顺序裁切每段，列出每次穿越与入口前 300 cm 的减速区。"""
    fnd = ctx.fnd
    ctx.out("[2] 跨江线穿越斑马线与入口前 300 cm 减速区")
    cl = get_container(fnd, file, "L3", "crossLine", ds, "crossLine", "对象")
    if cl is None:
        return {}
    if cl.get("id") != "L3":
        fnd.error("编号不符" if "id" in cl else "输入字段缺失", file, "L3",
                  "crossLine.id", "L3", fmt(cl.get("id")))
    dirs = (("上行", "up", "南行", "南行车道"),
            ("下行", "down", "北行", "北行车道"))
    result = {}
    for direction, key, want_travel, want_lane in dirs:
        fld = "crossLine." + key
        if key not in cl:
            fnd.error("输入字段缺失", file, "L3", fld, "数组",
                      "（字段不存在）", direction=direction)
            fnd.note("派生结果受阻", file, "L3", fld,
                     "折线字段存在且全部为合法轴向段",
                     "折线字段缺失，穿越与减速区未核验；另一方向继续",
                     direction=direction)
            result[direction] = None
            continue
        segs, ok = parse_polyline(fnd, file, key, cl[key], direction)
        if not ok:
            fnd.note("派生结果受阻", file, "L3", fld, "折线全部为合法轴向段",
                     "折线含非法段，穿越与减速区未核验；另一方向继续",
                     direction=direction)
            result[direction] = None
            continue
        if b is None or not b["ok"]:
            fnd.note("派生结果受阻", file, "L3", fld, "桥的几何字段全部可判定",
                     "桥字段存在缺失或非法项，裁切未核验", direction=direction)
            result[direction] = None
            continue
        pieces = clip_direction(b, segs)
        total = sum(p["length"] for p in pieces)
        seg_total = sum(s["length"] for s in segs)
        if abs(total - seg_total) > EPS:
            fnd.error("裁切长度不符", file, "L3", fld,
                      "片段之和等于折线逐段长度 %s cm" % fmt_num(seg_total),
                      "%s cm" % fmt_num(total), direction=direction)
        ctx.out("  %s（%s）：%d 个点，%d 段，轴向总长 %s cm"
                % (direction, want_travel, len(segs) + 1, len(segs),
                   fmt_num(seg_total)))
        events = []
        crossings = [(cid, crossing_runs(pieces, rect))
                     for cid, rect in crossing_rects.items()
                     if cid in ("X4", "X5") and rect is not None]
        for cid, runs in sorted(crossings,
                                key=lambda pair: pair[1][0]["s0"] if pair[1] else math.inf):
            rect = crossing_rects[cid]
            if not runs:
                fnd.error("漏穿", file, cid, fld,
                          "%s 穿过 %s 一次" % (direction, cid),
                          "折线与 %s 无正长度重叠" % cid, direction=direction)
                continue
            if len(runs) > 1:
                fnd.error("重复穿越", file, cid, fld,
                          "%s 穿过 %s 一次" % (direction, cid),
                          "穿过 %d 次：里程 %s"
                          % (len(runs),
                             "、".join("%s…%s" % (fmt_num(r["s0"]),
                                                 fmt_num(r["s1"]))
                                       for r in runs)),
                          direction=direction)
            for run in runs:
                a = run["s0"]
                c = run["s1"]
                p_in = point_at(pieces, a)
                p_out = point_at(pieces, c)
                length = c - a
                ep = piece_at(pieces, a + length / 2 if len(run["axes"]) == 1 else a)
                if ep is not None and ep["axis"] == "y":
                    lane = lane_of(b, p_in[0])
                else:
                    lane = "横向"
                axes = sorted(run["axes"])
                reverse = axes == ["y"] and (p_out[1] - p_in[1]) * (1 if key == "down" else -1) <= 0
                if reverse:
                    fnd.error("逆向穿越", file, cid, fld, want_travel,
                              fmt_pt(p_in) + " → " + fmt_pt(p_out), direction=direction)
                if len(axes) > 1:
                    fnd.error("穿越含转折", file, cid, fld,
                              "一次穿越沿同一条直线通过",
                              "里程 %s…%s 同时含纵向与横向片段"
                              % (fmt_num(a), fmt_num(c)), direction=direction)
                    want_len = None
                elif axes == ["y"]:
                    want_len = rect[3] - rect[2]
                else:
                    want_len = rect[1] - rect[0]
                if want_len is not None and abs(length - want_len) > EPS:
                    fnd.error("穿越长度不符", file, cid, fld,
                              "穿越长度等于 %s 沿行进方向的跨度 %s cm"
                              % (cid, fmt_num(want_len)),
                              "%s cm" % fmt_num(length), direction=direction)
                if lane != want_lane:
                    fnd.error("错车道", file, cid, fld,
                              "入口 x = %s 落在%s" % (fmt_num(p_in[0]),
                                                     want_lane),
                              lane, direction=direction,
                              note="靠右行驶：上行走南行车道，下行走北行车道")
                events.append({"cid": cid, "direction": direction,
                               "s_in": a, "s_out": c, "p_in": p_in,
                               "p_out": p_out, "length": length,
                               "lane": lane, "want_lane": want_lane})
                ctx.out("    %s %s：车道 %s，入口 %s（里程 %s cm），出口 %s"
                        "（里程 %s cm），穿越长度 %s cm"
                        % (direction, cid, lane, fmt_pt(p_in), fmt_num(a),
                           fmt_pt(p_out), fmt_num(c), fmt_num(length)))
                if (len(runs) != 1 or lane != want_lane or axes != ["y"]
                        or reverse or abs(length - want_len) > EPS):
                    continue
                s_lo = a - SLOW_DIST
                truncated = s_lo < -EPS
                if truncated:
                    s_lo = 0.0
                p_lo = point_at(pieces, s_lo)
                zruns = zone_runs(pieces, s_lo, a)
                ztxt = "、".join("%s %s cm" % (r["zone"],
                                               fmt_num(r["s1"] - r["s0"]))
                                for r in zruns) or "（无）"
                ctx.out("      入口前 %s cm 减速区：起点 %s（里程 %s cm），"
                        "途经分区 %s"
                        % (fmt_num(a - s_lo), fmt_pt(p_lo), fmt_num(s_lo),
                           ztxt))
                fnd.note("减速区几何", file, cid, fld,
                         "入口前 %s cm 的起点与途经分区" % fmt_num(SLOW_DIST),
                         "起点 %s（里程 %s cm），长度 %s cm，途经分区 %s"
                         % (fmt_pt(p_lo), fmt_num(s_lo), fmt_num(a - s_lo),
                            ztxt),
                         direction=direction,
                         note="进入前 300 cm 是几何窗口；目标速度 300 cm/s 是规则值；"
                              "遇人停车与公交进站减速是另外两处规则，本轮不推算时间")
                if truncated:
                    fnd.warn("减速区被路线起点截断", file, cid, fld,
                             "入口前 %s cm" % fmt_num(SLOW_DIST),
                             "路线起点只提供 %s cm" % fmt_num(a),
                             direction=direction)
                on_main = [r for r in zruns if r["zone"] == "主桥"]
                if on_main:
                    fnd.note("减速区落在主桥", file, cid, fld,
                             "按实际分区回溯，重叠取最低限速",
                             "减速区在主桥内 %s cm"
                             % fmt_num(sum(r["s1"] - r["s0"] for r in on_main)),
                             direction=direction,
                             note="22 第 4.4 节规定同一路段只计时一次")
                if len(zruns) > 1:
                    fnd.note("减速区跨分区边界", file, cid, fld,
                             "区间按途经分区如实拆分，不强行截在引道", ztxt,
                             direction=direction)
        result[direction] = {"pieces": pieces, "events": events,
                             "total": total}

    all_events = []
    for direction in ("上行", "下行"):
        r = result.get(direction)
        if r:
            all_events.extend(r["events"])
    ctx.out("  穿越合计 %d 次" % len(all_events))
    if all_events:
        lens = sorted(set(round(e["length"], 6) for e in all_events))
        fnd.note("穿越合计", file, "L3", "crossLine.up/down",
                 "每方向每条斑马线各一次",
                 "%d 次，长度 %s cm"
                 % (len(all_events), "、".join(fmt_num(v) for v in lens)))
        if len(all_events) == DOC["crossTotal"]:
            fnd.note("与初版一致", file, "L3", "crossLine.up/down 穿越次数",
                     "%d 次" % DOC["crossTotal"], "%d 次" % len(all_events),
                     DOC_SRC["crossing"])
        else:
            fnd.warn("与初版不一致", file, "L3", "crossLine.up/down 穿越次数",
                     "%d 次" % DOC["crossTotal"], "%d 次" % len(all_events),
                     DOC_SRC["crossing"])
        for e in all_events:
            if abs(e["length"] - DOC["crossSpan"]) <= EPS:
                fnd.note("与初版一致", file, e["cid"],
                         "crossLine 穿越长度·%s" % e["direction"],
                         "%s cm" % fmt_num(DOC["crossSpan"]),
                         "%s cm" % fmt_num(e["length"]), DOC_SRC["crossing"],
                         direction=e["direction"])
            else:
                fnd.warn("与初版不一致", file, e["cid"],
                         "crossLine 穿越长度·%s" % e["direction"],
                         "%s cm" % fmt_num(DOC["crossSpan"]),
                         "%s cm" % fmt_num(e["length"]), DOC_SRC["crossing"],
                         direction=e["direction"])
    else:
        fnd.note("派生结果受阻", file, "L3", "crossLine.up/down",
                 "至少一个方向完成裁切",
                 "两个方向都未完成裁切，穿越合计未核")
    fnd.note("规则区分", file, "L3", "crossLine.up/down",
             "进入前 300 cm、目标速度 300 cm/s、遇人停车、公交进站减速分别记录",
             "本轮只复算进入前 %s cm 的几何窗口；目标速度 %s cm/s 为规则值；"
             "遇人停车无等待时间；公交进站减速在港湾入口，位置不同"
             % (fmt_num(SLOW_DIST), fmt_num(SLOW_SPEED)),
             "%s；%s" % (DOC_SRC["crossing"], DOC_SRC["busSlow"]))
    return result

# ------------------------------------------------------------------ 站点与车位

def span_of(holder, k0, k1):
    """不产生诊断的区间读取，用于辅助字段。"""
    if not isinstance(holder, dict):
        return None
    a = to_float(holder.get(k0))
    b = to_float(holder.get(k1))
    if a is None or b is None or not a < b:
        return None
    return (a, b)


def find_station(ds, sid):
    """按编号在 stops 与 far.stops 中查找站点，返回 (记录, 容器名)。"""
    far = ds.get("far")
    pairs = ((ds.get("stops"), "stops"),
             (far.get("stops") if isinstance(far, dict) else None,
              "far.stops"))
    for holder, label in pairs:
        if isinstance(holder, list):
            for it in holder:
                if isinstance(it, dict) and it.get("id") == sid:
                    return it, label
    return None, None


def count_station(ds, sid):
    n = 0
    far = ds.get("far")
    for holder in (ds.get("stops"),
                   far.get("stops") if isinstance(far, dict) else None):
        if isinstance(holder, list):
            for it in holder:
                if isinstance(it, dict) and it.get("id") == sid:
                    n += 1
    return n


def read_station(fnd, file, sid, item, label):
    """读取站点记录：cx 与 bay / plat / ret / cross 四个矩形。"""
    if item is None:
        return None
    cx = get_number(fnd, file, sid, label + ".cx", item, "cx")
    if cx is None:
        return None
    rec = {"id": sid, "label": label, "cx": cx}
    for key in ("bay", "plat", "ret", "cross"):
        if key not in item:
            fnd.error("输入字段缺失", file, sid, "%s.%s" % (label, key),
                      "含 x0、x1、y0、y1 的对象", "（字段不存在）")
            return None
        rect = read_rect(fnd, file, sid, "%s.%s" % (label, key), item[key])
        if rect is None:
            return None
        rec[key] = rect
    return rec


def check_station_specs(fnd, file, sid, rec):
    """站点四个矩形与站规格对照。"""
    spec = (("plat", DOC["platW"], DOC["platD"], "站台"),
            ("bay", DOC["bayW2"], DOC["bayD2"], "港湾"),
            ("ret", DOC["retW"], DOC["retD"], "返程下车点"),
            ("cross", DOC["crossW"], DOC["crossD"], "斑马线"))
    for key, want_w, want_d, name in spec:
        r = rec[key]
        w = r[1] - r[0]
        d = r[3] - r[2]
        want = "%s %s×%s cm" % (name, fmt_num(want_w), fmt_num(want_d))
        got = "%s×%s cm" % (fmt_num(w), fmt_num(d))
        if abs(w - want_w) <= EPS and abs(d - want_d) <= EPS:
            fnd.note("与站规格一致", file, sid, "%s.%s" % (rec["label"], key),
                     want, got, DOC_SRC["stationSpec"])
        else:
            fnd.warn("与站规格不一致", file, sid, "%s.%s" % (rec["label"], key),
                     want, got, DOC_SRC["stationSpec"])


def check_stop_rows(fnd, file, sid, rec, item, rows, rows_label):
    """stopRows 与站点记录的容量、几何一致性。"""
    if not isinstance(rows, list):
        fnd.note("条件缺失未核", file, sid, rows_label, "stopRows 为数组",
                 "字段缺失或非法，站表一致性未核")
        return
    row = None
    hits = 0
    for it in rows:
        if isinstance(it, dict) and it.get("id") == sid:
            hits += 1
            if row is None:
                row = it
    if row is None:
        fnd.note("条件缺失未核", file, sid, rows_label,
                 "stopRows 含编号 %s" % sid, "（未找到），站表一致性未核")
        return
    if hits > 1:
        fnd.error("编号重复", file, sid, rows_label + ".id", "编号唯一",
                  "出现 %d 次" % hits)
    cap = item.get("cap")
    row_cap = row.get("cap")
    if "cap" not in item:
        fnd.error("输入字段缺失", file, sid, rec["label"] + ".cap", "字符串",
                  "（字段不存在）")
    elif "cap" not in row:
        fnd.error("输入字段缺失", file, sid, rows_label + ".cap", "字符串",
                  "（字段不存在）")
    elif not isinstance(cap, str) or not isinstance(row_cap, str):
        fnd.error("字段类型错误", file, sid, rows_label + ".cap", "字符串",
                  fmt([cap, row_cap]))
    elif cap != row_cap:
        fnd.error("容量不一致", file, sid, rows_label + ".cap",
                  "与 %s.cap 相同" % rec["label"],
                  "%s ／ %s" % (cap, row_cap), DOC_SRC["st17Cap"])
    else:
        fnd.note("容量一致", file, sid, rows_label + ".cap",
                 "与 %s.cap 相同" % rec["label"], cap, DOC_SRC["st17Cap"])
    for key in ("bay", "plat", "ret", "cross"):
        field = "%s.%s" % (rows_label, key)
        rect = rec[key]
        shape = "四项数值数组或两项中心点"
        if key not in row:
            fnd.error("输入字段缺失", file, sid, field, shape, "（字段不存在）")
            continue
        arr = row.get(key)
        if not (isinstance(arr, list) and len(arr) in (2, 4)
                and all(is_num(v) for v in arr)):
            fnd.error("字段类型错误", file, sid, field, shape, fmt(arr))
            continue
        got = [to_float(v) for v in arr]
        if len(got) == 4:
            want = [rect[0], rect[1], rect[2], rect[3]]
            ok = all(abs(got[i] - want[i]) <= EPS for i in range(4))
            want_txt = "与 %s.%s 的矩形相同" % (rec["label"], key)
        else:
            want = [rect[0] + (rect[1] - rect[0]) / 2.0,
                    rect[2] + (rect[3] - rect[2]) / 2.0]
            ok = all(abs(got[i] - want[i]) <= EPS for i in range(2))
            want_txt = "等于 %s.%s 的中心点 %s" % (rec["label"], key,
                                                  fmt_pt(want))
        if not ok:
            fnd.error("站表几何不一致", file, sid, field, want_txt, fmt(got))
        else:
            fnd.note("站表几何一致", file, sid, field, want_txt, fmt(got))


def bay_band(ds, side):
    """按岸取 tier 0 的港湾带 y 范围列表。"""
    if side == "北岸":
        holder = ds.get("bands")
    else:
        far = ds.get("far")
        holder = far.get("bands") if isinstance(far, dict) else None
    if not isinstance(holder, list):
        return None
    spans = []
    for it in holder:
        if not isinstance(it, dict) or it.get("key") != "bay":
            continue
        tier = it.get("tier")
        if tier is not None and to_float(tier) != 0:
            continue
        sp = span_of(it, "y0", "y1")
        if sp is not None:
            spans.append(sp)
    return spans


# ------------------------------------------------------------------ 问题三

def check_bays(ctx, file, ds, b, crossing_rects):
    """按编号核对 PK1、PK2 的尺寸、容量与桥区、人行道、斑马线的关系。"""
    fnd = ctx.fnd
    ctx.out("[3] 玩家车位 PK1 / PK2：尺寸、容量与桥区、人行道、斑马线的关系")
    if "crossBays" not in ds:
        fnd.error("输入字段缺失", file, "车位", "crossBays", "非空数组",
                  "（字段不存在）")
        return {}
    holder = ds.get("crossBays")
    if not isinstance(holder, list) or not holder:
        fnd.error("车位列表非法", file, "车位", "crossBays", "非空数组",
                  fmt(holder))
        return {}
    found, _ = collect_by_id(fnd, file, "crossBays", holder, ["PK1", "PK2"])
    res = {}
    side_of = {"PK1": "北岸", "PK2": "对岸"}
    for pid in ("PK1", "PK2"):
        if pid not in found:
            continue
        rect = read_rect(fnd, file, pid, "crossBays." + pid, found[pid])
        if rect is None:
            continue
        res[pid] = rect
        x0, x1, y0, y1 = rect
        w = x1 - x0
        d = y1 - y0
        ctx.out("  %s：%s，宽 %s cm，深 %s cm"
                % (pid, fmt_rect(rect), fmt_num(w), fmt_num(d)))
        want = "%s×%s cm" % (fmt_num(DOC["bayW"]), fmt_num(DOC["bayD"]))
        got = "%s×%s cm" % (fmt_num(w), fmt_num(d))
        if abs(w - DOC["bayW"]) <= EPS and abs(d - DOC["bayD"]) <= EPS:
            fnd.note("与文档一致", file, pid, "crossBays.%s 尺寸" % pid, want,
                     got, "%s；%s" % (DOC_SRC["bay"], DOC_SRC["bayCur"]))
        else:
            fnd.warn("与文档不一致", file, pid, "crossBays.%s 尺寸" % pid, want,
                     got, "%s；%s" % (DOC_SRC["bay"], DOC_SRC["bayCur"]))
        n_len = int(math.floor(w / CAR_LEN + EPS))
        n_wid = int(math.floor(d / CAR_WID + EPS))
        cap = n_len * n_wid
        car = "%s×%s cm 的车" % (fmt_num(CAR_LEN), fmt_num(CAR_WID))
        if cap <= 0:
            fnd.error("车位容不下车", file, pid, "crossBays.%s 尺寸" % pid,
                      "至少容纳 1 辆 %s" % car,
                      "纵向 %d 辆、横向 %d 辆" % (n_len, n_wid),
                      DOC_SRC["car"])
        elif cap == 1:
            fnd.note("各容一辆", file, pid, "crossBays.%s 尺寸" % pid,
                     "容纳 1 辆 %s" % car,
                     "纵向 %d 辆、横向 %d 辆；前后余 %s cm、左右余 %s cm"
                     % (n_len, n_wid, fmt_num(w - CAR_LEN),
                        fmt_num(d - CAR_WID)), DOC_SRC["car"])
        else:
            fnd.warn("容量与文档不一致", file, pid, "crossBays.%s 尺寸" % pid,
                     "每处只留 1 个车位",
                     "可容 %d 辆（纵向 %d、横向 %d）" % (cap, n_len, n_wid),
                     DOC_SRC["bay"])
        if b is not None and b["ok"]:
            targets = (
                ("桥外框", (b["x0"], b["x1"], b["y0"], b["y1"]),
                 "车位侵入桥区"),
                ("西人行道", (b["walkW"][0], b["walkW"][1], b["y0"], b["y1"]),
                 "车位侵入人行道"),
                ("东人行道", (b["walkE"][0], b["walkE"][1], b["y0"], b["y1"]),
                 "车位侵入人行道"),
                ("车行道", (b["road"][0], b["road"][1], b["y0"], b["y1"]),
                 "车位侵入车行道"),
                ("南行车道",
                 (b["lane_south"][0], b["lane_south"][1], b["y0"], b["y1"]),
                 "车位侵入车道"),
                ("北行车道",
                 (b["lane_north"][0], b["lane_north"][1], b["y0"], b["y1"]),
                 "车位侵入车道"))
            for name, targ, errkind in targets:
                rel = rect_relation(rect, targ)
                field = "crossBays.%s × %s" % (pid, name)
                if rel[0] == "正面积相交":
                    fnd.error(errkind, file, pid, field,
                              "不与%s有正面积相交" % name, rel_text(rel))
                else:
                    fnd.note("与%s的关系" % name, file, pid, field,
                             "不与%s有正面积相交" % name, rel_text(rel))
        for cid in ("X4", "X5"):
            crect = crossing_rects.get(cid)
            if crect is None:
                continue
            rel = rect_relation(rect, crect)
            field = "crossBays.%s × %s" % (pid, cid)
            if rel[0] == "正面积相交":
                fnd.error("车位侵入斑马线", file, pid, field,
                          "不与 %s 有正面积相交" % cid, rel_text(rel))
            else:
                fnd.note("与 %s 的关系" % cid, file, pid, field,
                         "不与 %s 有正面积相交" % cid, rel_text(rel))
        spans = bay_band(ds, side_of[pid])
        band_field = "bands" if side_of[pid] == "北岸" else "far.bands"
        if spans is None:
            fnd.note("条件缺失未核", file, pid, band_field,
                     "港湾带 y 范围可读", "字段缺失或非法，港湾带未核")
        else:
            inside = [sp for sp in spans
                      if y0 >= sp[0] - EPS and y1 <= sp[1] + EPS]
            if inside:
                fnd.note("完整落在港湾带", file, pid,
                         "crossBays.%s.y0/y1" % pid, "y 完整落在港湾带内",
                         "港湾带 y %s…%s，车位 y %s…%s"
                         % (fmt_num(inside[0][0]), fmt_num(inside[0][1]),
                            fmt_num(y0), fmt_num(y1)), DOC_SRC["band"])
            else:
                fnd.error("车位越出港湾带", file, pid,
                          "crossBays.%s.y0/y1" % pid,
                          "y 完整落在某条 tier 0 港湾带内",
                          "车位 y %s…%s；候选港湾带 %s"
                          % (fmt_num(y0), fmt_num(y1),
                             "、".join("%s…%s" % (fmt_num(s[0]), fmt_num(s[1]))
                                      for s in spans) or "（无）"),
                          DOC_SRC["band"])
    return res


def check_stations(ctx, file, ds, b):
    """分别检查 stops 的 ST4 与 far.stops 的 ST17。"""
    fnd = ctx.fnd
    ctx.out("[4] 站点 ST4（stops）与 ST17（far.stops）")
    recs = {}
    for sid, want_label in (("ST4", "stops"), ("ST17", "far.stops")):
        n = count_station(ds, sid)
        if n == 0:
            fnd.error("编号缺失", file, sid, want_label,
                      "含编号 %s 的站点记录" % sid, "（未找到）")
            continue
        if n > 1:
            fnd.error("编号重复", file, sid, want_label, "编号唯一",
                      "出现 %d 次" % n)
        item, label = find_station(ds, sid)
        if label != want_label:
            fnd.error("站点容器错误", file, sid, label, want_label, label)
        rec = read_station(fnd, file, sid, item, label)
        if rec is None:
            continue
        recs[sid] = rec
        ctx.out("  %s（%s）：cx %s，港湾 %s，站台 %s，返程下车点 %s，斑马线 %s"
                % (sid, label, fmt_num(rec["cx"]), fmt_rect(rec["bay"]),
                   fmt_rect(rec["plat"]), fmt_rect(rec["ret"]),
                   fmt_rect(rec["cross"])))
        check_station_specs(fnd, file, sid, rec)
        if b is not None and b["ok"]:
            outer = (b["x0"], b["x1"], b["y0"], b["y1"])
            for key, name in (("bay", "港湾"), ("plat", "站台"),
                              ("ret", "返程下车点"), ("cross", "斑马线")):
                rel = rect_relation(rec[key], outer)
                field = "%s.%s × bridge" % (label, key)
                want = "桥上不设站台、%s不落在桥区内" % name
                if rel[0] == "正面积相交":
                    fnd.error("桥区内停靠", file, sid, field, want,
                              rel_text(rel), DOC_SRC["noStop"])
                else:
                    fnd.note("与桥区的关系", file, sid, field, want,
                             rel_text(rel), DOC_SRC["noStop"])
    if "ST4" in recs:
        item, _ = find_station(ds, "ST4")
        checks = ds.get("checks")
        rows = checks.get("stopRows") if isinstance(checks, dict) else None
        check_stop_rows(fnd, file, "ST4", recs["ST4"], item, rows,
                        "checks.stopRows")
    if "ST17" in recs:
        item, _ = find_station(ds, "ST17")
        fchecks = ds.get("farChecks")
        rows = fchecks.get("stopRows") if isinstance(fchecks, dict) else None
        check_stop_rows(fnd, file, "ST17", recs["ST17"], item, rows,
                        "farChecks.stopRows")
        st10, _ = find_station(ds, "ST10")
        r10 = read_station(fnd, file, "ST10", st10, "far.stops") \
            if st10 is not None else None
        if r10 is None:
            fnd.note("条件缺失未核", file, "ST17", "far.stops.ST10",
                     "ST10 记录可读", "ST10 缺失或非法，平移与站距未核")
        else:
            diffs = []
            for key in ("bay", "plat", "ret", "cross"):
                a = recs["ST17"][key]
                c = r10[key]
                diffs.append((key, a[0] - c[0], a[1] - c[1],
                              a[2] - c[2], a[3] - c[3]))
            txt = "；".join("%s x 差 %s／%s，y 差 %s／%s"
                            % (k, fmt_num(v0), fmt_num(v1), fmt_num(v2),
                               fmt_num(v3))
                            for k, v0, v1, v2, v3 in diffs)
            want = ("各矩形相对 ST10 向东平移 %s cm，y 不变"
                    % fmt_num(DOC["st17Shift"]))
            ok_shift = all(abs(v0 - DOC["st17Shift"]) <= EPS
                           and abs(v1 - DOC["st17Shift"]) <= EPS
                           and abs(v2) <= EPS and abs(v3) <= EPS
                           for _, v0, v1, v2, v3 in diffs)
            if ok_shift:
                fnd.note("与现行裁定一致", file, "ST17",
                         "far.stops.ST17 × ST10", want, txt, DOC_SRC["st17"])
            else:
                fnd.warn("与现行裁定不一致", file, "ST17",
                         "far.stops.ST17 × ST10", want, txt, DOC_SRC["st17"])
            for other, label, want_gap in (
                    (r10, "ST10", DOC["gapST10ST17"]),
                    (None, "ST15", DOC["gapST17ST15"])):
                if other is not None:
                    g = recs["ST17"]["cx"] - other["cx"]
                else:
                    st15, _ = find_station(ds, "ST15")
                    if st15 is None:
                        fnd.note("条件缺失未核", file, "ST17", "far.stops.ST15",
                                 "ST15 记录可读", "（未找到），站距未核")
                        continue
                    cx15 = to_float(st15.get("cx"))
                    if cx15 is None:
                        fnd.note("条件缺失未核", file, "ST17",
                                 "far.stops.ST15.cx", "ST15 的 cx 可读",
                                 "cx 缺失或非法，站距未核")
                        continue
                    g = cx15 - recs["ST17"]["cx"]
                field = "far.stops.%s.cx × ST17.cx" % label
                if abs(g - want_gap) <= EPS:
                    fnd.note("与现行裁定一致", file, "ST17", field,
                             "站距 %s cm" % fmt_num(want_gap),
                             "%s cm" % fmt_num(g), DOC_SRC["st17"])
                else:
                    fnd.warn("与现行裁定不一致", file, "ST17", field,
                             "站距 %s cm" % fmt_num(want_gap),
                             "%s cm" % fmt_num(g), DOC_SRC["st17"])
    cl = ds.get("crossLine")
    lstops = cl.get("stops") if isinstance(cl, dict) else None
    if not isinstance(lstops, list):
        fnd.error("输入字段缺失" if isinstance(cl, dict) and "stops" not in cl
                  else "字段类型错误", file, "L3", "crossLine.stops",
                  "非空站号数组", fmt(lstops))
    elif (not lstops or not all(isinstance(x, str) and x.strip() for x in lstops)
          or len(set(lstops)) != len(lstops)):
        fnd.error("站表非法", file, "L3", "crossLine.stops",
                  "非空站号数组，编号不重复", fmt(lstops))
    elif "ST17" in lstops:
        fnd.error("跨江线误含站点", file, "ST17", "crossLine.stops",
                  "L3 不含 ST17", "crossLine.stops 含 ST17", DOC_SRC["l3Stops"])
    elif lstops != ["ST4", "ST10", "ST9"]:
        fnd.error("站序不符", file, "L3", "crossLine.stops",
                  "ST4 → ST10 → ST9", fmt(lstops), DOC_SRC["l3Stops"])
    else:
        fnd.note("ST17 不加入 L3", file, "ST17", "crossLine.stops",
                 "L3 不含 ST17", "crossLine.stops = %s" % fmt(lstops),
                 DOC_SRC["l3Stops"])
    far = ds.get("far")
    order = far.get("stopOrder") if isinstance(far, dict) else None
    if isinstance(order, list):
        hits = sum(1 for v in order if v == "ST17")
        if hits:
            fnd.note("ST17 属对岸线", file, "ST17", "far.stopOrder",
                     "记录 ST17 在对岸线停靠次序中的位置", "出现 %d 次" % hits)
        else:
            fnd.warn("ST17 不在对岸线次序", file, "ST17", "far.stopOrder",
                     "ST17 出现在对岸线停靠次序", "（未出现）", DOC_SRC["st17"])
    return recs


def link_bays_stations(ctx, file, bay_rects, recs):
    """车位与附近港湾、站台的投影关系与水平净距。"""
    fnd = ctx.fnd
    ctx.out("[5] 车位与附近港湾、站台的投影关系与水平净距")
    plan = (("PK1", "ST4", DOC["gapPK1ST4"], DOC_SRC["gap150"]),
            ("PK2", "ST17", DOC["gapPK2ST17"], DOC_SRC["gap200"]))
    for pid, sid, gap_doc, gap_src in plan:
        prect = bay_rects.get(pid)
        if prect is None:
            continue
        rec = recs.get(sid)
        if rec is None:
            fnd.note("派生结果受阻", file, pid, "crossBays.%s × %s" % (pid, sid),
                     "站点 %s 的几何字段全部可判定" % sid,
                     "站点记录缺失或非法，净距未核")
            continue
        for key, name in (("bay", "港湾"), ("plat", "站台"),
                          ("ret", "返程下车点"), ("cross", "斑马线")):
            field = "crossBays.%s × %s.%s" % (pid, rec["label"], key)
            rel = rect_relation(prect, rec[key])
            want = "不与 %s 的%s有正面积相交" % (sid, name)
            if rel[0] == "正面积相交":
                fnd.error("车位侵入%s" % name, file, pid, field, want,
                          rel_text(rel))
                continue
            fnd.note("与 %s %s的关系" % (sid, name), file, pid, field, want,
                     rel_text(rel))
            if key in ("bay", "plat"):
                same_band = overlap(prect[2], prect[3], rec[key][2], rec[key][3])[1] == "正长度"
                g = h_gap(rel) if same_band else None
                if g is None:
                    fnd.note("水平净距不适用", file, pid, field,
                             "港湾与站台应与车位在同一纵向带内",
                             "两矩形 y 投影无正长度重叠，水平净距不作对照", gap_src)
                elif abs(g - gap_doc) <= EPS:
                    fnd.note("水平净距与文档一致", file, pid, field,
                             "%s cm" % fmt_num(gap_doc), "%s cm" % fmt_num(g),
                             gap_src)
                else:
                    fnd.warn("水平净距与文档不一致", file, pid, field,
                             "%s cm" % fmt_num(gap_doc), "%s cm" % fmt_num(g),
                             gap_src)


EXCLUDE_PREFIXES = (".meta.map", ".meta.mapFar", ".far.map", ".bridge",
                    ".crossBays", ".crossCrossings", ".bands", ".far.bands",
                    ".tiers", ".far.tiers")


def scan_rects(node, path):
    """收集整份输入中所有带 x0/x1/y0/y1 的矩形及其字段路径。"""
    out = []
    if isinstance(node, dict):
        if all(k in node for k in ("x0", "x1", "y0", "y1")):
            r = (to_float(node.get("x0")), to_float(node.get("x1")),
                 to_float(node.get("y0")), to_float(node.get("y1")))
            if None not in r and r[0] < r[1] and r[2] < r[3]:
                out.append((path, r))
        for k, v in node.items():
            out.extend(scan_rects(v, path + "." + k))
    elif isinstance(node, list):
        for i, v in enumerate(node):
            out.extend(scan_rects(v, path + "[" + str(i) + "]"))
    return out


def check_curb_cut(ctx, file, ds, b, bay_rects):
    """桥东侧人行道在车位纵向范围内是否存在坡口实体；区分绕行与直入。"""
    fnd = ctx.fnd
    ctx.out("[6] 桥东侧人行道坡口实体与绕行、直入的区分")
    if b is None or not b["ok"]:
        fnd.note("派生结果受阻", file, "坡口", "bridge.walkE",
                 "桥的几何字段全部可判定", "桥字段存在缺失或非法项，坡口未核")
        return
    walk_e = (b["walkE"][0], b["walkE"][1], b["y0"], b["y1"])
    rects = scan_rects(ds, "")
    for pid in ("PK1", "PK2"):
        prect = bay_rects.get(pid)
        if prect is None:
            continue
        field = "crossBays.%s × bridge.walkE" % pid
        rel = rect_relation(prect, walk_e)
        if rel[0] == "正面积相交":
            fnd.error("车位侵入人行道", file, pid, field,
                      "不与桥东侧人行道有正面积相交", rel_text(rel))
        else:
            fnd.note("与桥东侧人行道的关系", file, pid, field,
                     "不与桥东侧人行道有正面积相交", rel_text(rel))
        if rel[0] not in ("共边", "正面积相交"):
            gap = rel[2] if rel[2] > EPS else rel[1]
            fnd.note("车位未邻接东人行道", file, pid, field,
                     "先核对车位与桥东侧人行道是否直接相邻",
                     "%s 与桥东侧人行道不共享边界，间隙 %s cm"
                     % (pid, fmt_num(gap)), DOC_SRC["curb"])
        inner, kind = overlap(prect[2], prect[3], b["y0"], b["y1"])
        if kind != "正长度":
            fnd.note("坡口不适用", file, pid, field,
                     "车位纵向范围与桥东侧人行道的 y 范围有正长度重叠",
                     "车位 y %s…%s 在桥 y %s…%s 之外，桥东侧人行道不在该处"
                     % (fmt_num(prect[2]), fmt_num(prect[3]),
                        fmt_num(b["y0"]), fmt_num(b["y1"])), DOC_SRC["curb"])
            continue
        strip = (b["walkE"][0], b["walkE"][1], prect[2], prect[3])
        hits = []
        for path, r in rects:
            skip = False
            for pre in EXCLUDE_PREFIXES:
                if (path == pre or path.startswith(pre + ".")
                        or path.startswith(pre + "[")):
                    skip = True
                    break
            if skip:
                continue
            if (any(tag in path.lower() for tag in ("坡口", "curbcut", "curb_cut"))
                    and rect_relation(r, strip)[0] == "正面积相交"):
                hits.append((path, r))
        if hits:
            fnd.note("存在坡口候选实体", file, pid, "crossBays.%s 坡口" % pid,
                     "记录与桥东侧人行道在车位纵向范围内正面积相交的实体",
                     "；".join("%s（%s）" % (pth, fmt_rect(r))
                              for pth, r in hits), DOC_SRC["curb"])
        else:
            fnd.warn("缺少坡口实体", file, pid, "crossBays.%s 坡口" % pid,
                     "车位直入引道处有断开 180 cm 的坡口实体",
                     "未找到与桥东侧人行道 x %s…%s、y %s…%s 正面积相交的标记坡口"
                     % (fmt_num(strip[0]), fmt_num(strip[1]),
                        fmt_num(strip[2]), fmt_num(strip[3])), DOC_SRC["curb"])
    fnd.note("通行方式区分", file, "PK1/PK2", "crossBays",
             "绕行、直入需坡口、引道禁掉头、道路回转分别记录",
             "绕行经滨江路 / 对岸路不跨人行道；直入需坡口；引道段禁止掉头；"
             "回转用道路回转且限速 300 cm/s",
             "%s；%s" % (DOC_SRC["curb"], DOC_SRC["uturn"]))


def check_trees(ctx, file, ds, b, bay_rects, crossing_rects):
    """树与桥、车位、斑马线的净距。"""
    fnd = ctx.fnd
    ctx.out("[7] 树与桥、车位、斑马线的净距")
    if "trees" not in ds:
        fnd.note("条件缺失未核", file, "树", "trees", "点位数组",
                 "字段不存在，净距未核")
        return
    holder = ds.get("trees")
    if not isinstance(holder, list):
        fnd.error("字段类型错误", file, "树", "trees", "点位数组", fmt(holder))
        return
    pts = []
    for i, t in enumerate(holder):
        if not (isinstance(t, list) and len(t) == 2
                and is_num(t[0]) and is_num(t[1])):
            fnd.error("坐标非法", file, "树", "trees[%d]" % i,
                      "[x, y] 有限数值", fmt(t),
                      note="拒绝布尔、null、非数值、非有限值与超大整数")
            continue
        pts.append((i, to_float(t[0]), to_float(t[1])))
    if not pts:
        fnd.note("派生结果受阻", file, "树", "trees", "至少一个合法点位",
                 "没有合法点位，净距未核")
        return

    def nearest(target, errkind, target_name):
        best = None
        for i, px, py in pts:
            info = point_rect(px, py, target)
            if info["strict"]:
                fnd.error(errkind, file, target_name, "trees[%d]" % i,
                          "不落在%s内" % target_name, fmt_pt((px, py)))
                continue
            if best is None or info["gap"] < best[0] - EPS:
                best = (info["gap"], i, px, py)
        return best

    if b is not None and b["ok"]:
        outer = (b["x0"], b["x1"], b["y0"], b["y1"])
        best = nearest(outer, "树落在桥内", "桥外框")
        if best is not None:
            fnd.note("树到桥的最小净距", file, "树", "trees × bridge",
                     "记录树到桥外框的最小轴向净距",
                     "%s cm（trees[%d] %s）"
                     % (fmt_num(best[0]), best[1], fmt_pt((best[2], best[3]))),
                     DOC_SRC["tree"])
            if best[0] + EPS >= DOC["treeBridgeMin"]:
                fnd.note("与初版一致", file, "树", "trees 最小净距",
                         "不小于 %s cm" % fmt_num(DOC["treeBridgeMin"]),
                         "%s cm" % fmt_num(best[0]), DOC_SRC["tree"])
            else:
                fnd.warn("与初版不一致", file, "树", "trees 最小净距",
                         "不小于 %s cm" % fmt_num(DOC["treeBridgeMin"]),
                         "%s cm" % fmt_num(best[0]), DOC_SRC["tree"])
    for pid in ("PK1", "PK2"):
        prect = bay_rects.get(pid)
        if prect is None:
            continue
        best = nearest(prect, "树落在车位内", pid)
        if best is not None:
            fnd.note("树到车位的最小净距", file, pid,
                     "trees × crossBays.%s" % pid,
                     "记录树到车位的最小轴向净距",
                     "%s cm（trees[%d] %s）"
                     % (fmt_num(best[0]), best[1], fmt_pt((best[2], best[3]))),
                     DOC_SRC["tree"])
    for cid in ("X4", "X5"):
        crect = crossing_rects.get(cid)
        if crect is None:
            continue
        best = nearest(crect, "树落在斑马线内", cid)
        if best is not None:
            fnd.note("树到斑马线的最小净距", file, cid,
                     "trees × crossCrossings.%s" % cid,
                     "记录树到斑马线的最小轴向净距",
                     "%s cm（trees[%d] %s）"
                     % (fmt_num(best[0]), best[1], fmt_pt((best[2], best[3]))),
                     DOC_SRC["tree"])


# ------------------------------------------------------------------ 汇总

def check_dataset(ctx, file, ds):
    fnd = ctx.fnd
    ctx.out("")
    ctx.out("---- 输入：%s ----" % file)
    if not isinstance(ds, dict):
        fnd.error("输入结构", file, "整份输入", "<root>", "JSON 对象", fmt(ds))
        ctx.out("  整份输入不是 JSON 对象，本轮全部未核")
        return None
    b = load_bridge(fnd, file, ds)
    if b is None:
        ctx.out("  桥对象缺失或非法；车位、站点与折线的独立字段继续检查")
    crossing_rects = check_crossings_geometry(ctx, file, ds, b)
    check_crossing_events(ctx, file, ds, b, crossing_rects)
    bay_rects = check_bays(ctx, file, ds, b, crossing_rects)
    recs = check_stations(ctx, file, ds, b)
    link_bays_stations(ctx, file, bay_rects, recs)
    check_curb_cut(ctx, file, ds, b, bay_rects)
    check_trees(ctx, file, ds, b, bay_rects, crossing_rects)
    return b


def _rect_list(holder, keys, sort_key):
    out = []
    if isinstance(holder, list):
        for it in holder:
            if isinstance(it, dict):
                out.append(dict((k, it.get(k)) for k in keys))
    out.sort(key=sort_key)
    return out


def build_view(ds):
    if not isinstance(ds, dict):
        return None
    v = {}
    if isinstance(ds.get("far"), dict):
        v["far.crossingAliases"] = ds["far"].get("crossingAliases")
    def select(obj, keys):
        return {k: obj.get(k) for k in keys} if isinstance(obj, dict) else None

    bridge = ds.get("bridge")
    if isinstance(bridge, dict):
        geom = select(bridge, ("id", "x0", "x1", "y0", "y1"))
        for name in ("road", "walkW", "walkE"):
            geom[name] = select(bridge.get(name), ("x0", "x1"))
        for name in ("northApproach", "southApproach", "main"):
            geom[name] = select(bridge.get(name), ("y0", "y1"))
        lanes = bridge.get("lanes")
        if isinstance(lanes, dict):
            geom["lanes"] = {k: select(lanes.get(k), ("x0", "x1"))
                             for k in ("south", "north")}
        v["bridge"] = geom
    v["crossLine"] = select(ds.get("crossLine"), ("id", "up", "down", "stops"))
    v["far"] = select(ds.get("far"), ("stopOrder",))
    v["crossCrossings"] = _rect_list(
        ds.get("crossCrossings"), ("id", "x0", "x1", "y0", "y1"),
        lambda r: (str(r.get("id")),))
    v["crossBays"] = _rect_list(
        ds.get("crossBays"), ("id", "x0", "x1", "y0", "y1"),
        lambda r: (str(r.get("id")),))
    for sid in ("ST4", "ST17"):
        item, label = find_station(ds, sid)
        if item is None:
            continue
        rec = {"container": label}
        for k in ("cx", "cap"):
            rec[k] = item.get(k)
        for key in ("bay", "plat", "ret", "cross"):
            holder = item.get(key)
            if isinstance(holder, dict):
                rec[key] = dict((y, holder.get(y))
                                for y in ("x0", "x1", "y0", "y1"))
        v["station." + sid] = rec
    for label, holder in (
            ("checks.stopRows",
             ds.get("checks").get("stopRows")
             if isinstance(ds.get("checks"), dict) else None),
            ("farChecks.stopRows",
             ds.get("farChecks").get("stopRows")
             if isinstance(ds.get("farChecks"), dict) else None)):
        sid = "ST4" if label == "checks.stopRows" else "ST17"
        rows = [row for row in holder if isinstance(row, dict)
                and row.get("id") == sid] if isinstance(holder, list) else []
        v[label] = _rect_list(
            rows, ("id", "cap", "bay", "plat", "ret", "cross"),
            lambda r: (str(r.get("id")),))
    tr = ds.get("trees")
    if isinstance(tr, list):
        pts = []
        for t in tr:
            if isinstance(t, list) and len(t) == 2 and is_num(t[0]) and is_num(t[1]):
                pts.append([to_float(t[0]), to_float(t[1])])
        v["trees"] = sorted(pts)
    far = ds.get("far")
    for label, holder in (("bands", ds.get("bands")),
                          ("far.bands",
                           far.get("bands") if isinstance(far, dict) else None)):
        v[label] = _rect_list(
            holder, ("key", "tier", "y0", "y1"),
            lambda r: (str(r.get("key")), str(r.get("tier")),
                       str(r.get("y0")), str(r.get("y1"))))
    return v


def diff_views(fnd, file, va, vb):
    def rec(a, c, path):
        if isinstance(a, dict) and isinstance(c, dict):
            for k in sorted(set(a) | set(c)):
                sub = (path + "." + k) if path else k
                if k not in a:
                    fnd.error("输入字段不一致", file, "两份输入比较", sub,
                              "原图缺失", "完整版存在该字段")
                elif k not in c:
                    fnd.error("输入字段不一致", file, "两份输入比较", sub,
                              "原图存在该字段", "完整版缺失")
                else:
                    rec(a[k], c[k], sub)
            return
        if isinstance(a, list) and isinstance(c, list):
            n = max(len(a), len(c))
            for i in range(n):
                sub = ("%s[%d]" % (path, i)) if path else ("[%d]" % i)
                if i >= len(a):
                    fnd.error("输入字段不一致", file, "两份输入比较", sub,
                              "原图缺失", "完整版存在该元素")
                elif i >= len(c):
                    fnd.error("输入字段不一致", file, "两份输入比较", sub,
                              "原图存在该元素", "完整版缺失")
                else:
                    rec(a[i], c[i], sub)
            return
        if isinstance(a, bool) != isinstance(c, bool) or a != c:
            fnd.error("输入字段不一致", file, "两份输入比较", path, fmt(a),
                      fmt(c), "期望=原图，实际=完整版")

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
        ctx.out("[%s] %s | 文件=%s | 方向=%s | 目标=%s | 字段=%s"
                % (it["level"], it["kind"], it["file"], it["direction"],
                   it["target"], it["field"]))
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
        prog="check_bridge_access.py",
        description="M14 桥头通行与让行复核（只读）",
        allow_abbrev=False)
    parser.add_argument("--root", default=None,
                        help="仓库根目录或副本根目录；缺省时从脚本位置推导")
    args = parser.parse_args(argv)

    root = resolve_root(args.root)
    ctx = Ctx()
    fnd = ctx.fnd
    ctx.out("==== M14 桥头通行与让行复核 ====")
    ctx.out("交接基线（M14 任务包）：%s" % BASELINE_COMMIT)
    ctx.out("本检查器不读取 git，也不调用任何外部程序。")
    ctx.out("根目录：%s" % root)

    before = {}
    datasets = {}
    load_failed = False
    for rel in (REL_ORIGINAL, REL_FULL):
        path = root / rel
        if not path.is_file():
            fnd.error("读取失败", rel, "整份输入", "<root>", "可读文件",
                      "（文件不存在）")
            ctx.out("输入 %s" % rel)
            ctx.out("  读取失败：文件不存在；另一份输入继续检查")
            load_failed = True
            continue
        try:
            digest = sha256_of(path)
        except OSError as exc:
            fnd.error("读取失败", rel, "整份输入", "<root>", "可读文件",
                      str(exc))
            load_failed = True
            continue
        before[rel] = digest
        ctx.out("输入 %s" % rel)
        ctx.out("  SHA-256（运行前）%s" % digest)
        try:
            datasets[rel] = load_json(path)
        except (OSError, ValueError, RecursionError) as exc:
            fnd.error("JSON 解析失败", rel, "整份输入", "<root>", "合法 JSON",
                      str(exc))
            ctx.out("  JSON 解析失败：%s；另一份输入继续检查" % exc)
            load_failed = True

    for rel in (REL_ORIGINAL, REL_FULL):
        if rel in datasets:
            check_dataset(ctx, rel, datasets[rel])

    ctx.out("")
    ctx.out("---- 两份输入本轮核对字段比较 ----")
    ctx.out("  比较范围：bridge、crossLine、crossCrossings、crossBays、"
            "ST4 与 ST17 站点记录、stopRows、trees、港湾带。")
    ctx.out("  不对整份 JSON 求相等；店主、室内功能、摆件等无关字段不参与比较。")
    ctx.out("  按编号排序后比较，数组重排不报错；crossLine.up / down 的点序仍按原序比较。")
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
    print_findings(ctx, "WARN", "待裁定与资料分歧（WARN，不影响退出码）")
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
