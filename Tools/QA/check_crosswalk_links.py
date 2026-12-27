#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M15 两岸站点过街、斑马线重叠与候车衔接复核检查器。

只读，仅用标准库。按脚本位置定位仓库，支持 --root 指向独立的地图副本。
退出码：0 无确定错误；1 合法 JSON 的数据错误；2 参数、读取或解析失败（混合取 2）。
一份输入损坏仍检查另一份；非法字段不参与衍生运算。
"""

import argparse
import hashlib
import json
import os
import sys

REL_INPUTS = (
    "ArtPreviews/MapDesign/地图摆放数据.json",
    "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json",
)

# 步行带：初版 4.6 只允许街坊走人行道、梯坎与斑马线。
WALK_KEYS = ("walk", "side")
# 车行区域：车行道与港湾/停车带。
VEHICLE_KEYS = ("road", "bay")

DOC = {
    "northStations": ["ST0", "ST1", "ST2", "ST3", "ST4", "ST5", "ST6", "ST7", "ST8"],
    "farStations": ["ST9", "ST10", "ST11", "ST12", "ST13", "ST14", "ST15", "ST16", "ST17"],
    "northExtra": ["X1", "X2"],
    "farExtra": ["X3"],
    "bridgeCross": ["X4", "X5"],
    "crossSize": (300, 600),
    "bridgeCrossSize": (800, 300),
    "platSize": (400, 120),
    "baySize": (420, 180),
    "retSize": (400, 200),
    "walkMin": 200,
}

DOC_SRC = {
    "northStations": "初版 4.4 停靠站表列 ST0–ST8",
    "farStations": "初版第 9 章站表列 ST9–ST16；现行 22 号 4.4 增 ST17",
    "northExtra": "初版 4.4：另在 S2 顶与 S4 底各加一条梯坎口斑马线（X1、X2）",
    "farExtra": "初版第 9 章：每站一条 300 cm 斑马线，步行街口另加 X3",
    "bridgeCross": "初版 10.6：桥头斑马线 X4 / X5",
    "crossSize": "初版 4.4 与第 9 章：斑马线 300×600",
    "bridgeCrossSize": "初版 10.6：X4 / X5 为 x 1100…1900、y -2300…-2000 与 y -7100…-6800，即 800×300",
    "platSize": "初版第 9 章：站台 400×120",
    "baySize": "初版第 9 章：港湾 420×180",
    "retSize": "初版第 9 章：返程下车点 400×200",
    "walkMin": "初版 4.6：每条路两侧都有 ≥ 200 cm 人行道",
}

UNVERIFIED_ITEMS = [
    "引擎表现未验证：斑马线在渲染与导航栅格中是否按记录条数生效、让行触发按记录还是按几何，均未在引擎中运行。",
    "数据条数、渲染重叠与车辆让行触发不是同一个量；本轮不据两条记录推断双重减速或双重让行。",
    "港湾/停车带（key=bay）无车位区是否可步行，资料未说明；本轮按非步行带处理，相关衔接记缺证。",
    "对岸北侧下车点带（key=ret）是否可步行，资料未说明；本轮按非步行带处理，相关衔接记缺证。",
    "初版 4.6 写站台与车行道之间有 20 cm 路缘；数据中站台与车行道之间是港湾矩形，没有独立的 20 cm 路缘带，是否包含在港湾带内未说明。",
    "斑马线与站台、返程下车点的衔接只核静态几何，不含行人寻路、站亭遮挡与动态避让。",
    "步行街口位置按 far.street 的最低一段台阶推导；W01 的台阶与花池交替关系未在引擎中核对。",
    "候选整改只做坐标复算，不改图；新位置的转弯、视距、站亭与预览未验证。",
    "预览图与 SVG 未重新生成；本轮不改动任何正式输入。",
    "M11 已核的建筑到站步行距离与 M14 已核的 L3 时刻不在本轮范围，未重复开发。",
    "检查器不读取 git；实际读取的提交号由本报告另行记录。",
    "站表 near 字段的步行距离沿用既有产物，未作为本轮期望值来源。",
]


# ---------------------------------------------------------------------------
# 基础工具
# ---------------------------------------------------------------------------

# 留出两个坐标相减和面积乘法的浮点余量，超大整数也先比较再转换。
MAX_COORD = sys.float_info.max ** 0.5 / 4


def is_num(v):
    return type(v) in (int, float) and abs(v) <= MAX_COORD


def num(v):
    if isinstance(v, int):
        return str(v)
    if isinstance(v, float) and v == int(v):
        return str(int(v))
    return repr(v)


def parse_rect(o):
    """把 {x0,x1,y0,y1} 解析成 (x0, x1, y0, y1)；不合法返回 None。"""
    if not isinstance(o, dict):
        return None
    for k in ("x0", "x1", "y0", "y1"):
        if k not in o or not is_num(o[k]):
            return None
    x0, x1, y0, y1 = o["x0"], o["x1"], o["y0"], o["y1"]
    if x0 >= x1 or y0 >= y1:
        return None
    return (x0, x1, y0, y1)


def parse_rect4(seq):
    """把 [x0, x1, y0, y1] 解析成矩形；不合法返回 None。"""
    if not isinstance(seq, list) or len(seq) != 4:
        return None
    if not all(is_num(v) for v in seq):
        return None
    x0, x1, y0, y1 = seq
    if x0 >= x1 or y0 >= y1:
        return None
    return (x0, x1, y0, y1)


def parse_point(seq):
    if not isinstance(seq, list) or len(seq) != 2:
        return None
    if not all(is_num(v) for v in seq):
        return None
    return (seq[0], seq[1])


def rect_center(r):
    return ((r[0] + r[1]) / 2.0, (r[2] + r[3]) / 2.0)


def fmt_rect(r):
    return "x %s…%s, y %s…%s" % (num(r[0]), num(r[1]), num(r[2]), num(r[3]))


def fmt_size(r):
    return "%s×%s" % (num(r[1] - r[0]), num(r[3] - r[2]))


def fmt_ov(v):
    """一维交叠长度；负数按间隙表述。"""
    if v is None:
        return "—"
    if v < 0:
        return "间隙 %s cm" % num(-v)
    return "%s cm" % num(v)


def overlap_1d(a0, a1, b0, b1):
    """一维交叠长度；负数表示分离间隙。"""
    return min(a1, b1) - max(a0, b0)


def relation(a, b):
    """返回 (形态, 交叠面积, 公共边长, x 间隙, y 间隙)。

    形态取值：完全重复 / 正面积相交 / 共边 / 角点 / 分离。
    """
    dx = overlap_1d(a[0], a[1], b[0], b[1])
    dy = overlap_1d(a[2], a[3], b[2], b[3])
    gx = -dx if dx < 0 else 0
    gy = -dy if dy < 0 else 0
    if a == b:
        return ("完全重复", (a[1] - a[0]) * (a[3] - a[2]), max(a[1] - a[0], a[3] - a[2]), 0, 0)
    if dx > 0 and dy > 0:
        return ("正面积相交", dx * dy, 0, 0, 0)
    if dx == 0 and dy > 0:
        return ("共边", 0, dy, 0, 0)
    if dy == 0 and dx > 0:
        return ("共边", 0, dx, 0, 0)
    if dx == 0 and dy == 0:
        return ("角点", 0, 0, 0, 0)
    return ("分离", 0, 0, gx, gy)


def coverage(rects, clip):
    """坐标压缩求并集面积、重复面积（被 >=2 个矩形覆盖的部分只计一次）与最大覆盖层数。"""
    cl = []
    xs = set()
    ys = set()
    for r in rects:
        x0 = max(r[0], clip[0])
        x1 = min(r[1], clip[1])
        y0 = max(r[2], clip[2])
        y1 = min(r[3], clip[3])
        if x0 < x1 and y0 < y1:
            cl.append((x0, x1, y0, y1))
            xs.add(x0)
            xs.add(x1)
            ys.add(y0)
            ys.add(y1)
    if not cl:
        return 0, 0, 0
    xs = sorted(xs)
    ys = sorted(ys)
    union = 0
    dup = 0
    maxc = 0
    for i in range(len(xs) - 1):
        cx0, cx1 = xs[i], xs[i + 1]
        for j in range(len(ys) - 1):
            cy0, cy1 = ys[j], ys[j + 1]
            c = 0
            for (x0, x1, y0, y1) in cl:
                if x0 <= cx0 and cx1 <= x1 and y0 <= cy0 and cy1 <= y1:
                    c += 1
            if c:
                area = (cx1 - cx0) * (cy1 - cy0)
                union += area
                if c >= 2:
                    dup += area
                if c > maxc:
                    maxc = c
    return union, dup, maxc


def sha256_of(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(1 << 20)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


# ---------------------------------------------------------------------------
# 诊断
# ---------------------------------------------------------------------------

class Diag(object):
    __slots__ = ("level", "kind", "file", "ids", "field", "expect", "actual", "basis")

    def __init__(self, level, kind, file, ids, field, expect, actual, basis):
        self.level = level
        self.kind = kind
        self.file = file
        self.ids = ids
        self.field = field
        self.expect = expect
        self.actual = actual
        self.basis = basis

    def head(self):
        return "[%s] %s | 文件=%s | 编号=%s | 字段=%s" % (
            self.level, self.kind, self.file, self.ids, self.field)

    def body(self):
        return ["        期望: %s" % self.expect,
                "        实测: %s" % self.actual,
                "        依据: %s" % self.basis]


class Report(object):
    def __init__(self):
        self.diags = []
        self.sections = []
        self.notes = []

    def add(self, level, kind, file, ids, field, expect, actual, basis):
        self.diags.append(Diag(level, kind, file, ids, field, expect, actual, basis))

    def note(self, text):
        self.notes.append(text)

    def section(self, title, lines):
        self.sections.append((title, lines))

    def counts(self):
        e = sum(1 for d in self.diags if d.level == "ERROR")
        w = sum(1 for d in self.diags if d.level == "WARN")
        n = sum(1 for d in self.diags if d.level == "说明")
        return e, w, n


# ---------------------------------------------------------------------------
# 单份输入的解析
# ---------------------------------------------------------------------------

class Crossing(object):
    __slots__ = ("cid", "group", "src", "rect", "road", "axis", "name")

    def __init__(self, cid, group, src, rect, name):
        self.cid = cid
        self.group = group
        self.src = src
        self.rect = rect
        self.name = name
        self.road = None
        self.axis = None


class Road(object):
    __slots__ = ("rid", "rect", "axis", "label")

    def __init__(self, rid, rect, axis, label):
        self.rid = rid
        self.rect = rect
        self.axis = axis
        self.label = label


class Station(object):
    __slots__ = ("sid", "group", "rec", "plat", "bay", "ret", "cross", "cap",
                 "tier", "term", "name", "side", "cx", "crossSide", "row")

    def __init__(self, sid, group, rec):
        self.sid = sid
        self.group = group
        self.rec = rec
        self.plat = None
        self.bay = None
        self.ret = None
        self.cross = None
        self.cap = rec.get("cap") if isinstance(rec, dict) else None
        self.tier = rec.get("tier") if isinstance(rec, dict) else None
        self.term = rec.get("term") if isinstance(rec, dict) else None
        self.name = rec.get("name") if isinstance(rec, dict) else None
        self.side = rec.get("side") if isinstance(rec, dict) else None
        self.cx = rec.get("cx") if isinstance(rec, dict) else None
        self.crossSide = rec.get("crossSide") if isinstance(rec, dict) else None
        self.row = None


class Band(object):
    __slots__ = ("tier", "key", "name", "y0", "y1")

    def __init__(self, tier, key, name, y0, y1):
        self.tier = tier
        self.key = key
        self.name = name
        self.y0 = y0
        self.y1 = y1


class Input(object):
    def __init__(self, rel, path):
        self.rel = rel
        self.path = path
        self.data = None
        self.ok = False
        self.err = None
        self.crossings = []
        self.roads = []
        self.stations = []
        self.bands_n = []
        self.bands_f = []
        self.vehicle_rects = []
        self.building_rects = []
        self.map_n = None
        self.map_f = None
        self.bridge = None
        self.street = None
        self.sig = {}


def load_input(root, rel):
    inp = Input(rel, os.path.join(root, rel.replace("/", os.sep)))
    if not os.path.isfile(inp.path):
        inp.err = "文件不存在"
        return inp
    try:
        with open(inp.path, "r", encoding="utf-8") as f:
            data = json.load(f)
    except Exception as exc:
        inp.err = "JSON 解析失败：%s" % exc
        return inp
    if not isinstance(data, dict):
        inp.err = "根节点不是对象"
        inp.data = data
        return inp
    inp.data = data
    inp.ok = True
    return inp


def get_list(data, key):
    v = data.get(key)
    return v if isinstance(v, list) else None


def collect_bands(lst, rep, rel, tag):
    out = []
    if not isinstance(lst, list):
        rep.add("ERROR", "结构错误", rel, tag, "bands",
                "数组", "缺失或不是数组", "数据结构错误")
        return out
    for i, b in enumerate(lst):
        if not isinstance(b, dict):
            rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), "bands",
                    "对象", type(b).__name__, "数据结构错误")
            continue
        if type(b.get("tier")) is not int or not isinstance(b.get("key"), str) or not b["key"].strip():
            rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), "tier/key",
                    "整数层级和非空带名", str(b)[:80], "无效带不参与道路推导")
            continue
        y0 = b.get("y0")
        y1 = b.get("y1")
        if not is_num(y0) or not is_num(y1) or y0 >= y1:
            rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), "y0/y1",
                    "数值且 y0 < y1", json.dumps(b, ensure_ascii=False)[:80], "数据结构错误")
            continue
        out.append(Band(b.get("tier"), b.get("key"), b.get("name"), y0, y1))
    return out


def collect_roads(inp, rep):
    rel = inp.rel
    data = inp.data
    roads = []
    for b in inp.bands_n if inp.map_n is not None else ():
        if b.key == "road":
            rid = "N-road-tier%s" % b.tier
            roads.append(Road(rid, (inp.map_n[0], inp.map_n[1], b.y0, b.y1), "y",
                              "北岸 %s 车行道 y %s…%s" % (b.name, num(b.y0), num(b.y1))))
    for b in inp.bands_f if inp.map_f is not None else ():
        if b.key == "road":
            rid = "F-road-tier%s" % b.tier
            roads.append(Road(rid, (inp.map_f[0], inp.map_f[1], b.y0, b.y1), "y",
                              "对岸 %s 车行道 y %s…%s" % (b.name, num(b.y0), num(b.y1))))
    br = inp.bridge
    if br is not None:
        road = br.get("road")
        if isinstance(road, dict) and is_num(road.get("x0")) and is_num(road.get("x1")) \
                and road["x0"] < road["x1"]:
            roads.append(Road("BR1-road",
                              (road["x0"], road["x1"], br["y0"], br["y1"]), "x",
                              "桥车行道 x %s…%s，y %s…%s" % (
                                  num(road["x0"]), num(road["x1"]), num(br["y0"]), num(br["y1"]))))
        else:
            rep.add("ERROR", "结构错误", rel, "BR1", "bridge.road",
                    "含 x0、x1 的对象且 x0 < x1",
                    json.dumps(road, ensure_ascii=False)[:80], "数据结构错误")
    return roads


def collect_crossings(inp, rep):
    rel = inp.rel
    data = inp.data
    out = []
    seen = {}

    def push(cid, group, src, rect, name):
        if cid in seen:
            rep.add("ERROR", "编号重复", rel, cid, src,
                    "编号唯一", "出现 %d 次" % (seen[cid] + 1), "数据结构错误")
            seen[cid] += 1
            return
        seen[cid] = 1
        if rect is None:
            rep.add("ERROR", "结构错误", rel, cid, src,
                    "含 x0、x1、y0、y1 的对象且 x0 < x1、y0 < y1",
                    "矩形不合法", "数据结构错误；该记录不参与衍生运算")
            return
        out.append(Crossing(cid, group, src, rect, name))

    for s in inp.stations:
        push(s.sid + ".cross", s.group, "%s.%s.cross" % ("stops" if s.group == "北岸" else "far.stops", s.sid),
             s.cross, s.name)
    for key, group, tag in (("extraCrossings", "北岸", "extraCrossings"),
                            ("far.crossings", "对岸", "far.crossings"),
                            ("crossCrossings", "桥头", "crossCrossings")):
        lst = None
        if key == "far.crossings":
            far = data.get("far")
            lst = far.get("crossings") if isinstance(far, dict) else None
        else:
            lst = data.get(key)
        if lst is None:
            rep.add("ERROR", "结构错误", rel, tag, key, "数组", "缺失或不是数组", "数据结构错误")
            continue
        if not isinstance(lst, list):
            rep.add("ERROR", "结构错误", rel, tag, key, "数组", type(lst).__name__, "数据结构错误")
            continue
        for i, c in enumerate(lst):
            if not isinstance(c, dict):
                rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), key,
                        "对象", type(c).__name__, "数据结构错误")
                continue
            cid = c.get("id")
            if not isinstance(cid, str) or not cid:
                rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), "id",
                        "非空字符串", json.dumps(c, ensure_ascii=False)[:80], "数据结构错误")
                continue
            push(cid, group, "%s[%s]" % (tag, cid), parse_rect(c), c.get("name"))
    return out


def collect_stations(inp, rep):
    rel = inp.rel
    data = inp.data
    out = []
    for group, key, tag in (("北岸", "stops", "stops"), ("对岸", None, "far.stops")):
        lst = None
        if key is None:
            far = data.get("far")
            lst = far.get("stops") if isinstance(far, dict) else None
        else:
            lst = data.get(key)
        if not isinstance(lst, list):
            rep.add("ERROR", "结构错误", rel, tag, tag, "数组", "缺失或不是数组", "数据结构错误")
            continue
        for i, s in enumerate(lst):
            if not isinstance(s, dict):
                rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), tag,
                        "对象", type(s).__name__, "数据结构错误")
                continue
            sid = s.get("id")
            if not isinstance(sid, str) or not sid:
                rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), "id",
                        "非空字符串", json.dumps(s, ensure_ascii=False)[:80], "数据结构错误")
                continue
            fields = {"cx": is_num(s.get("cx")), "tier": type(s.get("tier")) is int,
                      "term": type(s.get("term", False)) is bool,
                      "side": s.get("side") in ("N", "S") if group == "对岸" or "side" in s else True,
                      "crossSide": "crossSide" not in s or
                      (type(s["crossSide"]) is int and s["crossSide"] in (-1, 1))}
            for k in ("name", "cap"):
                fields[k] = isinstance(s.get(k), str) and bool(s[k].strip())
            for k, valid in fields.items():
                if not valid:
                    rep.add("ERROR", "结构错误", rel, sid, tag + "." + k,
                            "有效站点字段，数值与布尔类型严格区分", repr(s.get(k)), "站点记录格式")
            if not all(fields.values()):
                continue
            st = Station(sid, group, s)
            for k in ("plat", "bay", "ret", "cross"):
                r = parse_rect(s.get(k))
                setattr(st, k, r)
                if r is None:
                    rep.add("ERROR", "结构错误", rel, sid, "%s.%s" % (tag, k),
                            "含 x0、x1、y0、y1 的对象且 x0 < x1、y0 < y1",
                            json.dumps(s.get(k), ensure_ascii=False)[:80],
                            "数据结构错误；该字段不参与衍生运算")
            out.append(st)
    return out


def attach_rows(inp, rep):
    rel = inp.rel
    data = inp.data
    for group, key, tag in (("北岸", "checks", "checks.stopRows"), ("对岸", "farChecks", "farChecks.stopRows")):
        holder = data.get(key)
        rows = holder.get("stopRows") if isinstance(holder, dict) else None
        if not isinstance(rows, list):
            rep.add("ERROR", "结构错误", rel, tag, tag, "数组", "缺失或不是数组", "数据结构错误")
            continue
        index = {}
        for i, r in enumerate(rows):
            if not isinstance(r, dict):
                rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), tag,
                        "对象", type(r).__name__, "数据结构错误")
                continue
            rid = r.get("id")
            if not isinstance(rid, str) or not rid:
                rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), "id",
                        "非空字符串", json.dumps(r, ensure_ascii=False)[:80], "数据结构错误")
                continue
            if rid in index:
                rep.add("ERROR", "编号重复", rel, rid, tag,
                        "编号唯一", "出现多次", "数据结构错误")
                continue
            index[rid] = r
        for st in inp.stations:
            if st.group != group:
                continue
            st.row = index.get(st.sid)
            if st.row is None:
                rep.add("ERROR", "站表缺号", rel, st.sid, tag,
                        "站表含同编号行", "站表无此编号", "按编号互比")
        for rid in index:
            if not any(s.sid == rid and s.group == group for s in inp.stations):
                rep.add("ERROR", "站表多号", rel, rid, tag,
                        "站表编号都对应站点记录", "站点记录无此编号", "按编号互比")


def collect_vehicle_and_buildings(inp, rep):
    rel = inp.rel
    data = inp.data
    veh = []
    bld = []

    for st in inp.stations:
        if st.bay is not None:
            veh.append(("bay", st.sid, st.bay))
    for prefix, holder in (("", data), ("far.", data.get("far"))):
        if not isinstance(holder, dict):
            continue
        for key in ("buildings", "trikeBays", "vanBays", "bikeBay", "crossBays"):
            if key not in holder:
                continue
            tag = prefix + key
            entries = [holder[key]] if key == "bikeBay" else holder[key]
            if not isinstance(entries, list):
                rep.add("ERROR", "结构错误", rel, tag, tag, "数组", type(entries).__name__, "障碍物清单")
                continue
            seen = set()
            for i, obj in enumerate(entries):
                r = parse_rect(obj)
                cid = obj.get("id") if isinstance(obj, dict) else None
                if not isinstance(cid, str) or not cid or cid in seen or r is None:
                    rep.add("ERROR", "结构错误", rel, "%s[%d]" % (tag, i), tag,
                            "唯一编号和有效矩形", repr(obj)[:100], "无效障碍物不参与推导")
                    continue
                seen.add(cid)
                dest = bld if key == "buildings" else veh
                dest.append((tag, cid, r))
    inp.vehicle_rects = veh
    inp.building_rects = bld


def build_signature(inp):
    sig = {}
    for c in inp.crossings:
        sig["cross:" + c.cid] = c.rect
    for s in inp.stations:
        sig["st:%s:plat" % s.sid] = s.plat
        sig["st:%s:bay" % s.sid] = s.bay
        sig["st:%s:ret" % s.sid] = s.ret
        sig["st:%s:cross" % s.sid] = s.cross
        sig["st:%s:cap" % s.sid] = s.cap
        sig["st:%s:tier" % s.sid] = s.tier
        sig["st:%s:term" % s.sid] = s.term
        sig["st:%s:name" % s.sid] = s.name
        sig["st:%s:side" % s.sid] = s.side
        sig["st:%s:cx" % s.sid] = s.cx
        sig["st:%s:crossSide" % s.sid] = s.crossSide
        row = s.row
        if isinstance(row, dict):
            sig["row:%s:plat" % s.sid] = parse_point(row.get("plat"))
            sig["row:%s:ret" % s.sid] = parse_point(row.get("ret"))
            sig["row:%s:bay" % s.sid] = parse_rect4(row.get("bay"))
            sig["row:%s:cross" % s.sid] = parse_rect4(row.get("cross"))
            sig["row:%s:cap" % s.sid] = row.get("cap")
            sig["row:%s:tier" % s.sid] = row.get("tier")
            sig["row:%s:term" % s.sid] = row.get("term")
            sig["row:%s:name" % s.sid] = row.get("name")
            sig["row:%s:side" % s.sid] = row.get("side")
    for tag, cid, rect in inp.vehicle_rects + inp.building_rects:
        sig["obstacle:%s:%s" % (tag, cid)] = rect
    bands = {}
    for prefix, items in (("bandN", inp.bands_n), ("bandF", inp.bands_f)):
        for b in items:
            bands.setdefault("%s:%s:%s" % (prefix, b.tier, b.key), []).append((b.y0, b.y1))
    sig.update({k: sorted(v) for k, v in bands.items()})
    for r in inp.roads:
        sig["road:" + r.rid] = r.rect
    sig["mapN"] = inp.map_n
    sig["mapF"] = inp.map_f
    if isinstance(inp.bridge, dict):
        sig["bridge:bounds"] = parse_rect(inp.bridge)  # road 的有效矩形已按 rid 比对
    if isinstance(inp.street, dict):
        sig["street:x"] = (inp.street.get("x0"), inp.street.get("x1"))
        sig["street:y"] = (inp.street.get("y0"), inp.street.get("y1"))
        segs = inp.street.get("segs")
        if isinstance(segs, list):
            sig["street:segs"] = sorted([
                (s.get("kind"), s.get("side"), s.get("x0"), s.get("x1"),
                 s.get("y0"), s.get("y1"), s.get("zA"), s.get("zB"), s.get("z"))
                for s in segs if isinstance(s, dict)
            ], key=repr)
    far = inp.data.get("far")
    if isinstance(far, dict):
        sig["far:stopOrder"] = far.get("stopOrder")
    cl = inp.data.get("crossLine")
    if isinstance(cl, dict):
        sig["crossLine:stops"] = cl.get("stops")
    inp.sig = sig


# ---------------------------------------------------------------------------
# 检查
# ---------------------------------------------------------------------------

def check_ids(inp, rep):
    rel = inp.rel
    got_n = sorted(s.sid for s in inp.stations if s.group == "北岸")
    got_f = sorted(s.sid for s in inp.stations if s.group == "对岸")
    exp_n = sorted(DOC["northStations"])
    exp_f = sorted(DOC["farStations"])
    for tag, got, exp, src in (("北岸站", got_n, exp_n, DOC_SRC["northStations"]),
                               ("对岸站", got_f, exp_f, DOC_SRC["farStations"])):
        if got != exp:
            missing = [x for x in exp if x not in got]
            extra = [x for x in got if x not in exp]
            rep.add("ERROR", "编号集合不一致", rel, tag, "id",
                    "与文档列出的编号一致",
                    "缺 %s；多 %s" % (missing or "无", extra or "无"), src)
        else:
            rep.add("说明", "编号集合一致", rel, tag, "id",
                    "与文档列出的编号一致", "、".join(got), src)
    for tag, prefix, exp, src in (("北岸另加斑马线", "extraCrossings[", DOC["northExtra"], DOC_SRC["northExtra"]),
                                  ("对岸另加斑马线", "far.crossings[", DOC["farExtra"], DOC_SRC["farExtra"]),
                                  ("桥头斑马线", "crossCrossings[", DOC["bridgeCross"], DOC_SRC["bridgeCross"])):
        got = sorted(c.cid for c in inp.crossings if c.src.startswith(prefix))
        if got != sorted(exp):
            missing = [x for x in exp if x not in got]
            extra = [x for x in got if x not in exp]
            rep.add("ERROR", "编号集合不一致", rel, tag, prefix.rstrip("["),
                    "与文档列出的编号一致",
                    "缺 %s；多 %s" % (missing or "无", extra or "无"), src)
        else:
            rep.add("说明", "编号集合一致", rel, tag, prefix.rstrip("["),
                    "与文档列出的编号一致", "、".join(got), src)
    for holder, key, group in (("checks", "stops", "北岸"), ("farChecks", "stops", "对岸")):
        h = inp.data.get(holder)
        v = h.get(key) if isinstance(h, dict) else None
        n = sum(1 for s in inp.stations if s.group == group)
        if not is_num(v):
            rep.add("ERROR", "结构错误", rel, holder, "%s.%s" % (holder, key),
                    "数值", json.dumps(v, ensure_ascii=False)[:60], "数据结构错误")
        elif v != n:
            rep.add("ERROR", "站数不一致", rel, holder, "%s.%s" % (holder, key),
                    str(n), str(v), "与站点记录条数互比")
        else:
            rep.add("说明", "站数一致", rel, holder, "%s.%s" % (holder, key),
                    str(n), str(v), "与站点记录条数互比")
    far = inp.data.get("far")
    order = far.get("stopOrder") if isinstance(far, dict) else None
    if isinstance(order, list) and order:
        ids = set(s.sid for s in inp.stations if s.group == "对岸")
        if all(isinstance(x, str) for x in order) and ids - set(order):
            rep.add("ERROR", "引用缺失", rel, "far.stopOrder", "far.stopOrder",
                    "覆盖对岸站", str(sorted(ids - set(order))), "按编号核对，允许返程重复")
        for x in order:
            if not isinstance(x, str) or x not in ids:
                rep.add("ERROR", "引用缺失", rel, str(x), "far.stopOrder",
                        "引用存在的对岸站", "站点记录中没有该编号", "按编号互比")
    else:
        rep.add("ERROR", "结构错误", rel, "far.stopOrder", "far.stopOrder",
                "数组", json.dumps(order, ensure_ascii=False)[:60], "数据结构错误")
    cl = inp.data.get("crossLine")
    cstops = cl.get("stops") if isinstance(cl, dict) else None
    if isinstance(cstops, list) and cstops:
        if cstops != ["ST4", "ST10", "ST9"]:
            rep.add("ERROR", "站序错误", rel, "L3", "crossLine.stops",
                    "ST4 → ST10 → ST9", str(cstops), "第 22 号文档 §4.4")
        ids = set(s.sid for s in inp.stations)
        for x in cstops:
            if not isinstance(x, str) or x not in ids:
                rep.add("ERROR", "引用缺失", rel, str(x), "crossLine.stops",
                        "引用存在的站", "站点记录中没有该编号", "按编号互比")
    else:
        rep.add("ERROR", "结构错误", rel, "crossLine.stops", "crossLine.stops",
                "数组", json.dumps(cstops, ensure_ascii=False)[:60], "数据结构错误")


def assign_roads(inp, rep):
    rel = inp.rel
    for c in inp.crossings:
        if ((c.group == "北岸" and inp.map_n is None)
                or (c.group == "对岸" and inp.map_f is None)
                or (c.group == "桥头" and inp.bridge is None)):
            continue
        hits = []
        for r in inp.roads:
            dx = overlap_1d(c.rect[0], c.rect[1], r.rect[0], r.rect[1])
            dy = overlap_1d(c.rect[2], c.rect[3], r.rect[2], r.rect[3])
            if dx > 0 and dy > 0:
                hits.append((r, dx, dy))
        if not hits:
            rep.add("ERROR", "漏跨", rel, c.cid, c.src,
                    "斑马线横跨一条车行道", "不与任何车行道带正面积相交",
                    "初版 4.4 与第 9 章：每站一条斑马线横跨车行道")
            continue
        if len(hits) > 1:
            rep.add("ERROR", "跨多条道路", rel, c.cid, c.src,
                    "斑马线只跨一条车行道",
                    "与 %d 条车行道带正面积相交：%s" % (len(hits), "、".join(h[0].rid for h in hits)),
                    "数据结构错误")
            continue
        road, dx, dy = hits[0]
        c.road = road
        c.axis = road.axis
        if road.axis == "y":
            span = overlap_1d(c.rect[2], c.rect[3], road.rect[2], road.rect[3])
            need = road.rect[3] - road.rect[2]
        else:
            span = overlap_1d(c.rect[0], c.rect[1], road.rect[0], road.rect[1])
            need = road.rect[1] - road.rect[0]
        if span < need:
            rep.add("ERROR", "漏跨", rel, c.cid, c.src,
                    "沿行进方向覆盖车行道整段 %s cm" % num(need),
                    "只覆盖 %s cm" % num(span),
                    "初版 4.4 与第 9 章：斑马线横跨车行道")
        elif road.axis == "y" and c.rect[3] - c.rect[2] > need:
            rep.add("WARN", "伸出道路带", rel, c.cid, c.src,
                    "斑马线沿行进方向不超出车行道带",
                    "超出 %s cm" % num(c.rect[3] - c.rect[2] - need),
                    "初版 4.4 与第 9 章：斑马线横跨车行道")
        else:
            rep.add("说明", "完整横跨", rel, c.cid, c.src,
                    "沿行进方向覆盖车行道整段 %s cm" % num(need),
                    "覆盖 %s cm，道路=%s" % (num(span), road.rid),
                    "初版 4.4 与第 9 章：斑马线横跨车行道")


def check_bounds_and_intrusion(inp, rep):
    rel = inp.rel
    for c in inp.crossings:
        maps = []
        if c.group == "北岸":
            maps = [("meta.map", inp.map_n)]
        elif c.group == "对岸":
            maps = [("meta.mapFar", inp.map_f)]
        else:
            maps = [("meta.map", inp.map_n), ("meta.mapFar", inp.map_f)]
        inside = False
        for tag, m in maps:
            if m is None:
                continue
            if c.rect[0] >= m[0] and c.rect[1] <= m[1] and c.rect[2] >= m[2] and c.rect[3] <= m[3]:
                inside = True
                break
        if not inside and all(m is not None for _, m in maps):
            rep.add("ERROR", "越界", rel, c.cid, c.src,
                    "斑马线落在所属岸的地图范围内",
                    fmt_rect(c.rect), "按 meta.map 与 meta.mapFar 判定")
        for tag, cid, r in inp.vehicle_rects:
            kind, area, shared, gx, gy = relation(c.rect, r)
            if kind in ("正面积相交", "完全重复"):
                rep.add("ERROR", "侵入车行区域", rel, "%s × %s" % (c.cid, cid), c.src,
                        "斑马线不与车行矩形正面积相交",
                        "与 %s[%s] 交叠 %s cm²" % (tag, cid, num(area)),
                        "初版 4.6：站台与车位分开；斑马线不得占用车位")
        for tag, cid, r in inp.building_rects:
            kind, area, shared, gx, gy = relation(c.rect, r)
            if kind in ("正面积相交", "完全重复"):
                rep.add("ERROR", "被建筑占用", rel, "%s × %s" % (c.cid, cid), c.src,
                        "斑马线不与建筑正面积相交",
                        "与 %s[%s] 交叠 %s cm²" % (tag, cid, num(area)),
                        "初版 4.6：所有建筑入口门点落在人行道带内")
        for s in inp.stations:
            for k in ("plat", "bay", "ret"):
                r = getattr(s, k)
                if r is None:
                    continue
                kind, area, shared, gx, gy = relation(c.rect, r)
                if kind in ("正面积相交", "完全重复"):
                    rep.add("ERROR", "侵入站台", rel, "%s × %s.%s" % (c.cid, s.sid, k), c.src,
                            "斑马线不与站台、港湾、返程下车点正面积相交",
                            "与 %s.%s 交叠 %s cm²" % (s.sid, k, num(area)),
                            "初版 4.4 与第 9 章：站台、港湾、返程下车点与斑马线分开")


def check_sizes(inp, rep):
    rel = inp.rel
    for c in inp.crossings:
        w = c.rect[1] - c.rect[0]
        d = c.rect[3] - c.rect[2]
        if c.group == "桥头":
            exp = DOC["bridgeCrossSize"]
            src = DOC_SRC["bridgeCrossSize"]
        else:
            exp = DOC["crossSize"]
            src = DOC_SRC["crossSize"]
        if (w, d) != exp:
            rep.add("WARN", "与初版不一致", rel, c.cid, c.src,
                    "%s×%s" % (num(exp[0]), num(exp[1])),
                    "%s×%s" % (num(w), num(d)), src)
        else:
            rep.add("说明", "尺寸一致", rel, c.cid, c.src,
                    "%s×%s" % (num(exp[0]), num(exp[1])),
                    "%s×%s" % (num(w), num(d)), src)
    for s in inp.stations:
        if s.group != "对岸":
            continue
        for k, exp, src in (("plat", DOC["platSize"], DOC_SRC["platSize"]),
                            ("bay", DOC["baySize"], DOC_SRC["baySize"]),
                            ("ret", DOC["retSize"], DOC_SRC["retSize"])):
            r = getattr(s, k)
            if r is None:
                continue
            w = r[1] - r[0]
            d = r[3] - r[2]
            if (w, d) != exp:
                rep.add("WARN", "与初版不一致", rel, s.sid, "far.stops.%s" % k,
                        "%s×%s" % (num(exp[0]), num(exp[1])),
                        "%s×%s" % (num(w), num(d)), src)
            else:
                rep.add("说明", "尺寸一致", rel, s.sid, "far.stops.%s" % k,
                        "%s×%s" % (num(exp[0]), num(exp[1])),
                        "%s×%s" % (num(w), num(d)), src)


def pair_analysis(inp, rep):
    """同一条道路带上的所有斑马线两两配对；返回配对结果与道路覆盖。"""
    rel = inp.rel
    by_road = {}
    for c in inp.crossings:
        if c.road is not None:
            by_road.setdefault(c.road.rid, []).append(c)
    pairs = []
    for rid in sorted(by_road.keys()):
        lst = sorted(by_road[rid], key=lambda x: x.cid)
        for i in range(len(lst)):
            for j in range(i + 1, len(lst)):
                a, b = lst[i], lst[j]
                kind, area, shared, gx, gy = relation(a.rect, b.rect)
                pairs.append((rid, a, b, kind, area, shared, gx, gy))
                ids = "%s × %s" % (a.cid, b.cid)
                if kind == "完全重复":
                    rep.add("ERROR", "完全重复", rel, ids, "%s / %s" % (a.src, b.src),
                            "同一道路上的斑马线矩形不重复",
                            "两矩形完全相同 %s" % fmt_rect(a.rect),
                            "数据结构错误")
                elif kind == "正面积相交":
                    rep.add("WARN", "斑马线重叠", rel, ids, "%s / %s" % (a.src, b.src),
                            "同一道路上的斑马线不重叠",
                            "交叠 %s×%s = %s cm²" % (
                                num(min(a.rect[1], b.rect[1]) - max(a.rect[0], b.rect[0])),
                                num(min(a.rect[3], b.rect[3]) - max(a.rect[2], b.rect[2])),
                                num(area)),
                            "既有未裁定的重叠，本轮只记录")
                else:
                    rep.add("说明", "配对形态", rel, ids, "%s / %s" % (a.src, b.src),
                            "形态由两矩形几何决定",
                            "形态=%s；公共边长=%s cm；x 间隙=%s cm；y 间隙=%s cm" % (
                                kind, num(shared), num(gx), num(gy)),
                            "同路两两配对，不依赖数组顺序与固定数量")
    # 不同道路也可能在桥头相邻。按全图配对，覆盖面积仍分别按道路裁剪。
    others = sorted((c for c in inp.crossings if c.road is not None), key=lambda c: c.cid)
    for i, a in enumerate(others):
        for b in others[i + 1:]:
            if a.road.rid == b.road.rid:
                continue
            kind, area, shared, gx, gy = relation(a.rect, b.rect)
            pairs.append(("跨路", a, b, kind, area, shared, gx, gy))
            if area > 0:
                rep.add("ERROR" if kind == "完全重复" else "WARN", "跨路斑马线重叠",
                        rel, a.cid + " × " + b.cid, a.src + " / " + b.src,
                        "不同道路横道分离", "%s cm²" % num(area), "平面投影，立体关系待验证")
    roads = []
    for r in inp.roads:
        lst = by_road.get(r.rid, [])
        rects = [c.rect for c in lst]
        union, dup, maxc = coverage(rects, r.rect)
        roads.append((r, len(lst), union, dup, maxc))
        rep.add("说明", "道路覆盖", rel, r.rid, "道路覆盖",
                "按道路计算并集与重复面积",
                "%d 条斑马线；并集 %s cm²；重复 %s cm²；最多 %d 层" % (
                    len(lst), num(union), num(dup), maxc),
                "坐标压缩逐格统计，三重覆盖只计一次")
        if dup > 0:
            ids = "、".join(sorted(c.cid for c in lst))
            rep.add("WARN", "道路重复覆盖", rel, r.rid, "道路覆盖",
                    "同一道路上的斑马线不重复覆盖",
                    "%s 条斑马线重复覆盖 %s cm²，最多 %d 层" % (len(lst), num(dup), maxc),
                    "按道路计算并集与重复面积，三重覆盖只计一次")
    return pairs, roads


def station_links(inp, rep):
    """逐站核对斑马线两端到候车侧、返程侧的衔接。"""
    rel = inp.rel
    out = []
    bands_by_group = {"北岸": inp.bands_n, "对岸": inp.bands_f}
    for s in inp.stations:
        if s.cross is None or s.plat is None or s.bay is None or s.ret is None:
            continue
        cross = None
        for c in inp.crossings:
            if c.cid == s.sid + ".cross":
                cross = c
                break
        if cross is None or cross.road is None:
            continue
        road = cross.road
        expected = ("N" if s.group == "北岸" else "F") + "-road-tier%s" % s.tier
        if road.rid != expected:
            rep.add("ERROR", "站点道路不一致", rel, s.sid, "tier", expected, road.rid, "按岸别、层级和交叠道路核对")
            continue
        ry0, ry1 = road.rect[2], road.rect[3]
        wait_top = max(s.plat[3], s.bay[3])
        wait_bot = min(s.plat[2], s.bay[2])
        if wait_top <= ry0:
            wait_side = "low"
        elif wait_bot >= ry1:
            wait_side = "high"
        else:
            rep.add("ERROR", "站台侵入道路", rel, s.sid, "plat/bay",
                    "候车侧元素整体位于车行道带之外",
                    "plat %s；bay %s；道路 y %s…%s" % (fmt_rect(s.plat), fmt_rect(s.bay),
                                                  num(ry0), num(ry1)),
                    "初版 4.4 与第 9 章：站台与车位分开")
            continue
        if s.ret[3] <= ry0:
            ret_side = "low"
        elif s.ret[2] >= ry1:
            ret_side = "high"
        else:
            rep.add("ERROR", "下车点侵入道路", rel, s.sid, "ret",
                    "返程下车点整体位于车行道带之外",
                    "ret %s；道路 y %s…%s" % (fmt_rect(s.ret), num(ry0), num(ry1)),
                    "初版 4.4 与第 9 章：返程在对侧设路侧下车点")
            continue
        if wait_side == ret_side:
            rep.add("ERROR", "方向错误", rel, s.sid, "plat/bay/ret",
                    "候车侧与返程侧分居车行道两侧",
                    "两侧同在 %s 侧" % wait_side, "初版 4.4 与第 9 章：返程在对侧设下车点")
            continue
        if s.side is not None:
            want = "S" if wait_side == "low" else "N"
            if s.side != want:
                rep.add("ERROR", "方向字段不一致", rel, s.sid, "side",
                        "与几何推导一致（%s）" % want, str(s.side),
                        "初版第 9 章：对岸路在南侧港湾、大道在北侧崖顶观景带")
                continue
        if wait_side != ("high" if s.tier == 1 else "low"):
            rep.add("ERROR", "方向错误", rel, s.sid, "tier/side", "二层北侧，其余南侧",
                    wait_side, "初版第 4、9 章")
            continue
        if any(rect_center(r)[0] != s.cx for r in (s.plat, s.ret)):
            rep.add("ERROR", "站点中心不一致", rel, s.sid, "cx", num(s.cx),
                    str((rect_center(s.plat)[0], rect_center(s.ret)[0])), "按站台和下车点中心核对")
            continue
        low = wait_side == "low"
        contacts = ((s.bay[3], s.ret[2], s.bay[2], s.plat[3]) if low else
                    (s.ret[3], s.bay[2], s.bay[3], s.plat[2]))
        if contacts[:2] != (ry0, ry1) or contacts[2] != contacts[3] or min(s.plat[1], s.bay[1]) <= max(s.plat[0], s.bay[0]):
            rep.add("ERROR", "站点边界不一致", rel, s.sid, "plat/bay/ret",
                    "港湾与下车点贴道路两侧，站台与港湾外沿共边", str(contacts), "站点结构")
            continue
        for key, edge in (("roadS", ry0), ("roadN", ry1)):
            if key in s.rec and (not is_num(s.rec[key]) or s.rec[key] != edge):
                rep.add("ERROR", "站点道路不一致", rel, s.sid, key, num(edge), repr(s.rec[key]), "道路南北边界")
        if s.cross[2:] != (ry0, ry1):
            continue
        rows = []
        for label, side, elems in (("候车侧", wait_side, (("plat", s.plat), ("bay", s.bay))),
                                   ("返程侧", ret_side, (("ret", s.ret),))):
            line = ry0 if side == "low" else ry1
            band = None
            for b in bands_by_group[s.group]:
                if side == "low" and abs(b.y1 - line) < 1e-9:
                    band = b
                    break
                if side == "high" and abs(b.y0 - line) < 1e-9:
                    band = b
                    break
            best_shared = 0
            best_kind = "分离"
            best_gap = None
            best_name = None
            for name, e in elems:
                if e is None:
                    continue
                touches = abs(e[3] - line) < 1e-9 or abs(e[2] - line) < 1e-9
                if not touches:
                    continue
                dx = overlap_1d(cross.rect[0], cross.rect[1], e[0], e[1])
                if dx > 0:
                    if dx > best_shared:
                        best_shared = dx
                        best_kind = "直接相接"
                        best_name = name
                        best_gap = 0
                elif dx == 0:
                    if best_kind != "直接相接":
                        best_kind = "角点"
                        best_name = name
                        best_gap = 0
                else:
                    gap = -dx
                    if best_kind == "分离" and (best_gap is None or gap < best_gap):
                        best_gap = gap
                        best_name = name
            veh_hits = []
            if band is not None:
                for tag, cid, r in inp.vehicle_rects:
                    if r[2] >= band.y0 and r[3] <= band.y1:
                        dx = overlap_1d(cross.rect[0], cross.rect[1], r[0], r[1])
                        if dx > 0:
                            veh_hits.append((tag, cid, dx))
            veh_hit = veh_hits[0] if veh_hits else None
            if veh_hits:
                rep.add("WARN", "斑马线端头正对车行矩形", rel,
                        "%s %s" % (s.sid, label), "cross",
                        "斑马线端头的 x 投影不与紧邻带内的车行矩形重叠",
                        "；".join("%s[%s] 重叠 %s cm" % (t, c, num(d)) for t, c, d in veh_hits),
                        "初版 4.6：站台与车位分开；斑马线不得落在车位上")
            if veh_hit is not None or (best_kind == "直接相接" and best_name == "bay"):
                cls = "端头受车位影响"
                dist = None
                reason = "端头投影不能证明侵入或直达站台 " + "、".join(
                    "%s[%s]（x 投影重叠 %s cm）" % (t, c, num(d)) for t, c, d in veh_hits)
            elif best_kind == "直接相接":
                cls, dist, reason = "直接相接", None, ""
            elif band is not None and band.key in WALK_KEYS and best_gap is not None:
                cls = "需沿步行带绕行"
                dist = best_gap if best_name == "ret" else None
                reason = "仅为水平间隙，未验证净宽和路径"
                if best_name == "bay":
                    gap = max(0, -overlap_1d(*cross.rect[:2], *s.plat[:2]))
                    reason = "至站台 x 间隙 %s cm，港湾纵深 %s cm，绕行长度未验证" % (
                        num(gap), num(s.bay[3] - s.bay[2]))
            else:
                cls = "缺证"
                dist = None
                bk = band.key if band is not None else "无"
                reason = "紧邻带 key=%s 不是步行带（步行带取 walk、side）；斑马线与%s%s" % (
                    bk, best_name or "站元素",
                    "仅角点接触，无宽度通路" if best_kind == "角点" else
                    ("分离，x 间隙 %s cm" % num(best_gap) if best_gap is not None else "不贴道路边界线"))
            rows.append({
                "label": label, "side": side, "line": line, "band": band,
                "kind": best_kind, "shared": best_shared, "gap": best_gap,
                "elem": best_name, "cls": cls, "dist": dist, "reason": reason,
            })
            rep.add("说明", "衔接", rel, "%s %s" % (s.sid, label), "cross",
                    "按道路边界、带宽与步行带判定衔接分类",
                    "分类=%s；形态=%s；共享边长=%s cm；紧邻带=%s；元素=%s；间隙=%s" % (
                        cls, best_kind, num(best_shared),
                        band.key if band is not None else "无",
                        best_name or "—",
                        num(best_gap) if best_gap is not None else "—"),
                    "初版 4.4、4.6 与第 9 章")
        out.append((s, cross, road, rows))
    return out


def check_rows(inp, rep):
    rel = inp.rel
    for s in inp.stations:
        row = s.row
        tag = "checks.stopRows" if s.group == "北岸" else "farChecks.stopRows"
        if not isinstance(row, dict):
            continue
        ok = True
        for k in ("plat", "ret"):
            r = getattr(s, k)
            p = parse_point(row.get(k))
            if r is None or p is None:
                rep.add("ERROR", "站表字段错误", rel, s.sid, "%s.%s" % (tag, k),
                        "站表为两项中心点数组", json.dumps(row.get(k), ensure_ascii=False)[:60],
                        "数据结构错误")
                ok = False
                continue
            c = rect_center(r)
            if abs(c[0] - p[0]) > 1e-9 or abs(c[1] - p[1]) > 1e-9:
                rep.add("ERROR", "站表坐标不一致", rel, s.sid, "%s.%s" % (tag, k),
                        "站表中心点等于站点矩形中心 [%s, %s]" % (num(c[0]), num(c[1])),
                        "[%s, %s]" % (num(p[0]), num(p[1])), "按编号互比")
                ok = False
        for k in ("bay", "cross"):
            r = getattr(s, k)
            rr = parse_rect4(row.get(k))
            if r is None or rr is None:
                rep.add("ERROR", "站表字段错误", rel, s.sid, "%s.%s" % (tag, k),
                        "站表为四项矩形数组", json.dumps(row.get(k), ensure_ascii=False)[:60],
                        "数据结构错误")
                ok = False
                continue
            if r != rr:
                rep.add("ERROR", "站表坐标不一致", rel, s.sid, "%s.%s" % (tag, k),
                        fmt_rect(r), fmt_rect(rr), "按编号互比")
                ok = False
        if row.get("cap") != s.cap:
            rep.add("ERROR", "摘要不一致", rel, s.sid, "%s.cap" % tag,
                    "站表 cap 与站点记录 cap 一致",
                    "站点=%s；站表=%s" % (s.cap, row.get("cap")),
                    "现行 22 号 4.4：站表 cap 须与站点同编号 cap 一致")
            ok = False
        for k in ("tier", "term", "name", "side"):
            if k == "side" and s.side is None and k not in row:
                continue
            a = s.rec.get("term", False) if k == "term" else getattr(s, k)
            b = row.get(k)
            if k not in row or type(a) is not type(b) or a != b:
                rep.add("ERROR", "站表字段不一致", rel, s.sid, "%s.%s" % (tag, k),
                        str(a), str(b), "按编号互比")
                ok = False
        if s.crossSide is not None and s.cross is not None and s.bay is not None:
            dx = overlap_1d(s.cross[0], s.cross[1], s.bay[0], s.bay[1])
            if dx > 0:
                rep.add("WARN", "方向字段不一致", rel, s.sid, "crossSide",
                        "斑马线与港湾 x 投影重叠时不带 crossSide",
                        "crossSide=%s，x 投影重叠 %s cm" % (s.crossSide, num(dx)),
                        "按几何推导")
                ok = False
            else:
                want = 1 if s.cross[0] >= s.bay[1] else -1
                if s.crossSide != want:
                    rep.add("ERROR", "方向字段不一致", rel, s.sid, "crossSide",
                            str(want), str(s.crossSide), "按几何推导")
                    ok = False
        if ok:
            rep.add("说明", "站表一致", rel, s.sid, tag,
                    "站表与站点记录逐字段一致",
                    "plat/ret 中心点、bay/cross 矩形、cap、tier、term、name、side 均一致",
                    "按编号互比")


def street_entrance(inp, rep):
    """按 far.street 的最低一段台阶推导步行街口位置。"""
    rel = inp.rel
    st = inp.street
    if not isinstance(st, dict):
        rep.add("ERROR", "结构错误", rel, "far.street", "far.street",
                "对象", json.dumps(st, ensure_ascii=False)[:60], "数据结构错误")
        return None
    segs = st.get("segs")
    if not isinstance(segs, list) or not segs:
        rep.add("ERROR", "结构错误", rel, "far.street.segs", "far.street.segs",
                "非空数组", json.dumps(segs, ensure_ascii=False)[:60], "数据结构错误")
        return None
    stairs = []
    for i, s in enumerate(segs):
        if (parse_rect(s) is None or not isinstance(s.get("kind"), str)
                or (s["kind"] == "stair" and not is_num(s.get("zA")))):
            rep.add("ERROR", "结构错误", rel, "far.street.segs[%d]" % i, "far.street.segs",
                    "有效矩形，台阶段带 zA", repr(s)[:80], "不据残缺台阶推导入口")
            return None
        if s["kind"] == "stair":
            stairs.append((i, s))
    if not stairs:
        rep.add("ERROR", "结构错误", rel, "far.street.segs", "far.street.segs",
                "至少一段台阶", "没有 kind=stair 的段", "数据结构错误")
        return None
    i, s = min(stairs, key=lambda item: item[1]["zA"])
    ent = {
        "x0": s["x0"], "x1": s["x1"],
        "y": s["y1"],
        "ent_w": s["x1"] - s["x0"],
        "street_x0": st.get("x0"), "street_x1": st.get("x1"),
        "street_y0": st.get("y0"), "street_y1": st.get("y1"),
        "seg_index": i,
    }
    return ent


def corridor_check(inp, ent, road):
    """步行街口与所在道路之间的走廊是否被建筑或车位占用。"""
    if ent is None or road is None:
        return []
    if road.rect[2] <= ent["y"]:
        return []
    corridor = (ent["x0"], ent["x1"], ent["y"], road.rect[2])
    blockers = []
    for tag, cid, r in inp.building_rects:
        kind, area, shared, gx, gy = relation(corridor, r)
        if kind in ("正面积相交", "完全重复"):
            blockers.append(("建筑", tag, cid, r, area))
    for tag, cid, r in inp.vehicle_rects:
        kind, area, shared, gx, gy = relation(corridor, r)
        if kind in ("正面积相交", "完全重复"):
            blockers.append(("车位", tag, cid, r, area))
    for st in inp.stations:
        if st.plat is not None:
            area = relation(corridor, st.plat)[1]
            if area > 0:
                blockers.append(("站台投影", "plat", st.sid, st.plat, area))
    return blockers


def st9_x3_focus(inp, rep, ent, pairs):
    """ST9.cross 与 X3 专项复算。"""
    rel = inp.rel
    a = None
    b = None
    for c in inp.crossings:
        if c.cid == "ST9.cross":
            a = c
        elif c.cid == "X3":
            b = c
    if a is None or b is None or a.road is None or a.road is not b.road:
        return None
    kind, area, shared, gx, gy = relation(a.rect, b.rect)
    ox = max(0, overlap_1d(a.rect[0], a.rect[1], b.rect[0], b.rect[1]))
    oy = max(0, overlap_1d(a.rect[2], a.rect[3], b.rect[2], b.rect[3]))
    union, dup, maxc = coverage([a.rect, b.rect], a.road.rect if a.road else a.rect)
    info = {
        "a": a, "b": b, "kind": kind, "area": area, "ox": ox, "oy": oy,
        "union": union, "dup": dup, "maxc": maxc,
        "a_area": (a.rect[1] - a.rect[0]) * (a.rect[3] - a.rect[2]),
        "b_area": (b.rect[1] - b.rect[0]) * (b.rect[3] - b.rect[2]),
    }
    info["blockers"] = corridor_check(inp, ent, b.road)
    if ent is not None:
        info["ent"] = ent
        info["a_ent"] = max(0, overlap_1d(a.rect[0], a.rect[1], ent["x0"], ent["x1"]))
        info["b_ent"] = max(0, overlap_1d(b.rect[0], b.rect[1], ent["x0"], ent["x1"]))
        ent_w = ent["x1"] - ent["x0"]
        info["ent_w"] = ent_w
        free = []
        if a.rect[0] > ent["x0"]:
            free.append(ent["x0"])
            free.append(min(a.rect[0], ent["x1"]))
        if a.rect[1] < ent["x1"]:
            free.append(max(a.rect[1], ent["x0"]))
            free.append(ent["x1"])
        best = 0
        if len(free) >= 2:
            best = max(free[1] - free[0], free[3] - free[2]) if len(free) >= 4 else free[1] - free[0]
        info["ent_free_max"] = best
        need = b.rect[1] - b.rect[0]
        info["need"] = need
        info["feasible"] = best >= need
    return info


def candidate_eval(inp, rep, info, ent):
    """候选整改的坐标复算，不改图。"""
    rel = inp.rel
    a, b = info["a"], info["b"]
    if ent is None:
        return []
    out = []
    # 候选一：保留两条并统一处理重叠（现状）
    out.append({
        "name": "保留两条并统一处理重叠",
        "rect": None,
        "overlap": info["ox"],
        "ent": info.get("b_ent"),
        "note": "两条记录并存，重叠区 %s×%s 由两条共同覆盖；数据条数、渲染重叠与让行触发不是同一个量" % (
            num(info["ox"]), num(info["oy"])),
    })
    # 候选二：X3 东移到 ST9.cross 以东
    nx0 = a.rect[1]
    nx1 = nx0 + (b.rect[1] - b.rect[0])
    newr = (nx0, nx1, b.rect[2], b.rect[3])
    ox = max(0, overlap_1d(newr[0], newr[1], a.rect[0], a.rect[1]))
    ent_ov = max(0, overlap_1d(newr[0], newr[1], ent["x0"], ent["x1"]))
    hits = []
    for c in inp.crossings:
        if c.cid in ("ST9.cross", "X3"):
            continue
        k, ar, sh, gx, gy = relation(newr, c.rect)
        if k in ("正面积相交", "完全重复"):
            hits.append(c.cid)
    veh = []
    for tag, cid, r in inp.vehicle_rects:
        k, ar, sh, gx, gy = relation(newr, r)
        if k in ("正面积相交", "完全重复"):
            veh.append("%s[%s]" % (tag, cid))
    out.append({
        "name": "X3 东移到 ST9.cross 以东",
        "rect": newr,
        "overlap": ox,
        "ent": ent_ov,
        "note": "新位置 %s；与 ST9.cross 交叠 %s cm；与步行街口 x 投影重叠 %s cm；与其他斑马线正面积相交：%s；与车行矩形正面积相交：%s" % (
            fmt_rect(newr), num(ox), num(ent_ov) if ent_ov is not None else "—",
            "、".join(hits) or "无", "、".join(veh) or "无"),
    })
    # 候选三：合并，删除 X3，保留 ST9.cross
    out.append({
        "name": "合并为一条，删除 X3",
        "rect": None,
        "overlap": 0,
        "ent": info.get("a_ent"),
        "note": "对岸斑马线记录减少 1 条；步行街口 x 投影重叠 %s cm（步行街口宽 %s cm）" % (
            num(info.get("a_ent")) if info.get("a_ent") is not None else "—",
            num(info.get("ent_w")) if info.get("ent_w") is not None else "—"),
    })
    # 候选四：ST9.cross 移到标准位（港湾东缘起 300）
    if inp.stations:
        st9 = None
        for s in inp.stations:
            if s.sid == "ST9":
                st9 = s
                break
        if st9 is not None and st9.bay is not None:
            sx0 = st9.bay[1]
            sx1 = sx0 + (a.rect[1] - a.rect[0])
            sr = (sx0, sx1, a.rect[2], a.rect[3])
            ox2 = overlap_1d(sr[0], sr[1], b.rect[0], b.rect[1])
            ent2 = overlap_1d(sr[0], sr[1], ent["x0"], ent["x1"]) if ent else None
            shared_bay = overlap_1d(sr[0], sr[1], st9.bay[0], st9.bay[1])
            shared_ret = overlap_1d(sr[0], sr[1], st9.ret[0], st9.ret[1]) if st9.ret else None
            out.append({
                "name": "ST9.cross 移到港湾东缘起 300 的标准位",
                "rect": sr,
                "overlap": max(0, ox2),
                "ent": max(0, ent2),
                "note": "新位置 %s；与 X3 交叠 %s cm；与步行街口 x 投影 %s；与港湾 x 投影 %s；与返程下车点 x 投影 %s" % (
                    fmt_rect(sr), num(max(0, ox2)), fmt_ov(ent2),
                    fmt_ov(shared_bay), fmt_ov(shared_ret)),
            })
    return out


# ---------------------------------------------------------------------------
# 输出
# ---------------------------------------------------------------------------

def render_input(inp, rep, pairs, roads, links, info, cands, ent, blockers):
    rel = inp.rel
    lines = []
    lines.append("---- %s ----" % rel)
    lines.append("斑马线记录：北岸 %d 条、对岸 %d 条、桥头 %d 条，合计 %d 条" % (
        sum(1 for c in inp.crossings if c.group == "北岸"),
        sum(1 for c in inp.crossings if c.group == "对岸"),
        sum(1 for c in inp.crossings if c.group == "桥头"),
        len(inp.crossings)))
    lines.append("站点记录：北岸 %d 个、对岸 %d 个" % (
        sum(1 for s in inp.stations if s.group == "北岸"),
        sum(1 for s in inp.stations if s.group == "对岸")))
    lines.append("")
    lines.append("==== 斑马线枚举 ====")
    for c in sorted(inp.crossings, key=lambda x: (x.group, x.cid)):
        lines.append("[%s] %-10s | 来源=%s | %s | 尺寸 %s | 道路=%s | 名称=%s" % (
            c.group, c.cid, c.src, fmt_rect(c.rect), fmt_size(c.rect),
            c.road.rid if c.road else "—", c.name or "—"))
    lines.append("")
    lines.append("==== 道路覆盖（并集与重复面积） ====")
    for r, n, union, dup, maxc in roads:
        lines.append("%-14s | %s | 斑马线 %d 条 | 并集 %s cm² | 重复 %s cm² | 最多 %d 层" % (
            r.rid, r.label, n, num(union), num(dup), maxc))
    lines.append("")
    lines.append("==== 全部配对（同路与跨路） ====")
    for rid, a, b, kind, area, shared, gx, gy in pairs:
        detail = ""
        if kind == "正面积相交":
            detail = "交叠 %s×%s = %s cm²" % (
                num(min(a.rect[1], b.rect[1]) - max(a.rect[0], b.rect[0])),
                num(min(a.rect[3], b.rect[3]) - max(a.rect[2], b.rect[2])), num(area))
        elif kind == "共边":
            detail = "公共边长 %s cm" % num(shared)
        elif kind == "角点":
            detail = "只共享一个角点"
        elif kind == "完全重复":
            detail = "矩形完全相同"
        else:
            detail = "x 间隙 %s cm，y 间隙 %s cm" % (num(gx), num(gy))
        lines.append("%-14s | %s × %s | %s | %s" % (rid, a.cid, b.cid, kind, detail))
    lines.append("")
    lines.append("==== 逐站衔接 ====")
    for s, cross, road, rows in links:
        lines.append("[%s] 岸=%s | 层=%s | 终点站=%s | 道路=%s | 斑马线 %s | 站表=%s" % (
            s.sid, s.group, s.tier, "是" if s.term else "否", road.rid,
            fmt_rect(cross.rect), "有" if s.row is not None else "无"))
        for r in rows:
            extra = ""
            if r["cls"] == "需沿步行带绕行" and r["dist"] is not None:
                extra = " | 沿带水平间隙=%s cm" % num(r["dist"])
            if r["reason"]:
                extra += " | 受阻=%s" % r["reason"]
            lines.append("        %s: 分类=%s | 形态=%s | 共享边长=%s cm | 紧邻带=%s | 元素=%s | 间隙=%s%s" % (
                r["label"], r["cls"], r["kind"], num(r["shared"]),
                r["band"].key if r["band"] is not None else "无",
                r["elem"] or "—",
                num(r["gap"]) if r["gap"] is not None else "—", extra))
    lines.append("")
    if info is not None:
        lines.append("==== ST9.cross 与 X3 专项 ====")
        lines.append("ST9.cross | %s | 面积 %s cm²" % (fmt_rect(info["a"].rect), num(info["a_area"])))
        lines.append("X3        | %s | 面积 %s cm²" % (fmt_rect(info["b"].rect), num(info["b_area"])))
        lines.append("形态=%s | 交叠 %s×%s = %s cm² | 并集 %s cm² | 重复 %s cm² | 最多 %d 层" % (
            info["kind"], num(info["ox"]), num(info["oy"]), num(info["area"]),
            num(info["union"]), num(info["dup"]), info["maxc"]))
        if ent is not None:
            lines.append("步行街口 | x %s…%s | y = %s | 宽 %s cm | 取自 far.street 第 %d 段台阶" % (
                num(ent["x0"]), num(ent["x1"]), num(ent["y"]), num(ent["ent_w"]), ent["seg_index"]))
            lines.append("步行街口对齐 | ST9.cross x 投影重叠 %s cm | X3 x 投影重叠 %s cm" % (
                num(info["a_ent"]), num(info["b_ent"])))
            lines.append("几何可行性 | 步行街口内不被 ST9.cross 占用的最大连续宽度 %s cm；一条 %s cm 宽斑马线%s同时落在步行街口内且与 ST9.cross 不重叠" % (
                num(info["ent_free_max"]), num(info["need"]),
                "可以" if info["feasible"] else "不能"))
            if blockers:
                lines.append("走廊占用 | %s" % "；".join(
                    "%s %s[%s] %s 占用 %s cm²" % (k, t, c, fmt_rect(r), num(ar))
                    for k, t, c, r, ar in blockers))
            else:
                lines.append("走廊占用 | 步行街口与对岸路之间没有建筑或车位占用")
        for c in inp.crossings:
            if c.cid in ("ST9.cross", "ST10.cross"):
                lines.append("相关站点 | %s %s，斑马线 x %s…%s" % (
                    c.cid, c.name, num(c.rect[0]), num(c.rect[1])))
        lines.append("")
        lines.append("==== 候选整改复算（不改图） ====")
        for c in cands:
            lines.append("%s | 新矩形=%s | 两横道 x 交叠=%s cm | 与步行街口重叠=%s cm" % (
                c["name"], fmt_rect(c["rect"]) if c["rect"] else "不变",
                num(c["overlap"]), num(c["ent"]) if c["ent"] is not None else "—"))
            lines.append("        %s" % c["note"])
    return lines


def main(argv=None):
    ap = argparse.ArgumentParser(description="M15 两岸站点过街、斑马线重叠与候车衔接复核")
    ap.add_argument("--root", default=None, help="仓库根目录；缺省按脚本位置定位")
    args = ap.parse_args(argv)

    if args.root:
        root = os.path.abspath(args.root)
    else:
        here = os.path.dirname(os.path.abspath(__file__))
        root = os.path.dirname(os.path.dirname(here))
    if not os.path.isdir(root):
        sys.stdout.write("根目录不存在：%s\n" % root)
        sys.stdout.write("退出码：2\n")
        return 2

    rep = Report()
    inputs = []
    before = {}
    for rel in REL_INPUTS:
        inp = load_input(root, rel)
        inputs.append(inp)
        if inp.err is None:
            before[rel] = sha256_of(inp.path)

    for inp in inputs:
        if inp.err == "根节点不是对象":
            rep.add("ERROR", "结构错误", inp.rel, "根节点", "根节点",
                    "JSON 对象", type(inp.data).__name__, "文件已解析，结构错误返回 1")
        elif not inp.ok:
            rep.add("ERROR", "读取或解析失败", inp.rel, "输入文件", "文件",
                    "可读的合法 JSON 对象", inp.err or "未知错误",
                    "参数、读取或解析失败返回 2；另一份输入仍检查")

    parsed = [i for i in inputs if i.ok]
    per_input = {}
    for inp in parsed:
        data = inp.data
        meta = data.get("meta")
        if isinstance(meta, dict):
            inp.map_n = parse_rect(meta.get("map"))
            inp.map_f = parse_rect(meta.get("mapFar"))
        if inp.map_n is None or inp.map_f is None:
            rep.add("ERROR", "结构错误", inp.rel, "meta", "meta.map/meta.mapFar",
                    "含 x0、x1、y0、y1 的对象", "缺失或不合法", "数据结构错误")
        br = data.get("bridge")
        if parse_rect(br) is not None:
            inp.bridge = br
        else:
            rep.add("ERROR", "结构错误", inp.rel, "BR1", "bridge",
                    "含 x0、x1、y0、y1 的对象", json.dumps(br, ensure_ascii=False)[:60],
                    "数据结构错误")
        far = data.get("far")
        inp.street = far.get("street") if isinstance(far, dict) else None
        inp.bands_n = collect_bands(data.get("bands"), rep, inp.rel, "bands")
        inp.bands_f = collect_bands(far.get("bands") if isinstance(far, dict) else None,
                                    rep, inp.rel, "far.bands")
        inp.stations = collect_stations(inp, rep)
        attach_rows(inp, rep)
        inp.crossings = collect_crossings(inp, rep)
        inp.roads = collect_roads(inp, rep)
        collect_vehicle_and_buildings(inp, rep)
        build_signature(inp)

        check_ids(inp, rep)
        assign_roads(inp, rep)
        check_bounds_and_intrusion(inp, rep)
        check_sizes(inp, rep)
        check_rows(inp, rep)
        pairs, roads = pair_analysis(inp, rep)
        links = station_links(inp, rep)
        ent = street_entrance(inp, rep)
        info = st9_x3_focus(inp, rep, ent, pairs)
        blockers = info["blockers"] if info is not None else []
        cands = candidate_eval(inp, rep, info, ent) if info is not None else []
        per_input[inp.rel] = (pairs, roads, links, info, cands, ent, blockers)

    if len(parsed) == 2:
        a, b = parsed[0], parsed[1]
        keys = sorted(set(a.sig.keys()) | set(b.sig.keys()))
        for k in keys:
            va = a.sig.get(k)
            vb = b.sig.get(k)
            if va != vb:
                rep.add("ERROR", "两份输入不一致", "%s × %s" % (a.rel, b.rel), k, k,
                        "两份输入的同编号字段一致",
                        "甲=%s；乙=%s" % (json.dumps(va, ensure_ascii=False)[:120],
                                      json.dumps(vb, ensure_ascii=False)[:120]),
                        "按编号互比相关字段")

    out = []
    out.append("M15 两岸站点过街、斑马线重叠与候车衔接复核")
    out.append("根目录：%s" % root)
    out.append("")
    out.append("---- 输入文件运行前 SHA-256 ----")
    for rel in REL_INPUTS:
        if rel in before:
            out.append("      %s %s" % (rel, before[rel]))
        else:
            out.append("      %s （未能读取）" % rel)
    out.append("")
    for inp in parsed:
        pairs, roads, links, info, cands, ent, blockers = per_input[inp.rel]
        out.extend(render_input(inp, rep, pairs, roads, links, info, cands, ent, blockers))
        out.append("")
    out.append("---- 输入文件运行后 SHA-256 ----")
    for rel in REL_INPUTS:
        if rel in before:
            now = sha256_of(os.path.join(root, rel.replace("/", os.sep)))
            out.append("      %s %s（%s）" % (rel, now, "未变" if now == before[rel] else "已变"))
        else:
            out.append("      %s （未能读取）" % rel)
    out.append("")

    for title, level in (("错误清单（ERROR）", "ERROR"),
                         ("待裁定与资料分歧（WARN，不影响退出码）", "WARN"),
                         ("已核对一致（说明，不影响退出码）", "说明")):
        out.append("==== %s ====" % title)
        for d in rep.diags:
            if d.level == level:
                out.append(d.head())
                out.extend(d.body())
        out.append("")
    out.append("==== 未验证项 ====")
    for i, t in enumerate(UNVERIFIED_ITEMS, 1):
        out.append("      - %s" % t)
    out.append("")

    e, w, n = rep.counts()
    out.append("ERROR %d 项，WARN %d 项，说明 %d 项，未验证项 %d 条" % (
        e, w, n, len(UNVERIFIED_ITEMS)))
    read_fail = any(not i.ok and i.err != "根节点不是对象" for i in inputs)
    if read_fail:
        code = 2
    elif e:
        code = 1
    else:
        code = 0
    out.append("退出码：%d" % code)
    sys.stdout.write("\n".join(out) + "\n")
    return code


if __name__ == "__main__":
    sys.exit(main())
