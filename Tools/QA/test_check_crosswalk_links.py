#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M15 检查器回归。

在自建临时目录里写两份输入，用真实命令运行 Tools/QA/check_crosswalk_links.py 并把
--root 指向该临时目录，断言退出码与具体诊断；场景结束时清理临时目录，收尾场景再核对
本脚本创建的目录是否全部消失、正式输入摘要是否未变。

最小独立夹具的坐标全部是本脚本自定的非文档常数；编号集合沿用文档列出的编号，尺寸按
初版 4.4、第 9 章与 10.6 的口径取值，期望值由本脚本按几何手算给出，不调用检查器或
合并工具代算。
"""

import copy
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
CHECKER = os.path.join(HERE, "check_crosswalk_links.py")

REL_A = "ArtPreviews/MapDesign/地图摆放数据.json"
REL_B = "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json"

FAILED = []
ASSERTIONS = [0]
SCENARIOS = [0]


def note(msg):
    sys.stdout.write(msg + "\n")


def check(cond, label):
    ASSERTIONS[0] += 1
    if not cond:
        FAILED.append(label)
        note("  [失败] " + label)
    return cond


def sha256_of(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(1 << 20)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


class Probe(object):
    """自建临时目录，退出时清理本次创建的全部文件与目录。"""

    def __init__(self):
        self.root = None

    def __enter__(self):
        self.root = tempfile.mkdtemp(prefix="m15-probe-")
        return self

    def __exit__(self, exc_type, exc, tb):
        if self.root and os.path.isdir(self.root):
            shutil.rmtree(self.root, ignore_errors=True)
        self.root = None
        return False

    def write(self, rel, data):
        path = os.path.join(self.root, rel.replace("/", os.sep))
        d = os.path.dirname(path)
        if d and not os.path.isdir(d):
            os.makedirs(d)
        with open(path, "w", encoding="utf-8") as f:
            json.dump(data, f, ensure_ascii=False, indent=1)
        return path

    def write_text(self, rel, text):
        path = os.path.join(self.root, rel.replace("/", os.sep))
        d = os.path.dirname(path)
        if d and not os.path.isdir(d):
            os.makedirs(d)
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
        return path

    def copy_official(self):
        for rel in (REL_A, REL_B):
            src = os.path.join(REPO, rel.replace("/", os.sep))
            dst = os.path.join(self.root, rel.replace("/", os.sep))
            d = os.path.dirname(dst)
            if d and not os.path.isdir(d):
                os.makedirs(d)
            shutil.copyfile(src, dst)


def run(root):
    p = subprocess.run([sys.executable, "-X", "utf8", CHECKER, "--root", root],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, encoding="utf-8")
    return p.returncode, p.stdout, p.stderr


def parse(out):
    diags = []
    lines = out.splitlines()
    i = 0
    while i < len(lines):
        ln = lines[i]
        if ln.startswith("[") and " | " in ln:
            close = ln.find("]")
            level = ln[1:close]
            if level in ("ERROR", "WARN", "说明"):
                parts = ln.split(" | ")
                kind = parts[0][close + 1:].strip()
                kv = {}
                for p in parts[1:]:
                    if "=" in p:
                        k, v = p.split("=", 1)
                        kv[k.strip()] = v.strip()
                body = []
                j = i + 1
                while j < len(lines) and lines[j].startswith("        "):
                    body.append(lines[j].strip())
                    j += 1
                diags.append({
                    "level": level, "kind": kind, "file": kv.get("文件", ""),
                    "ids": kv.get("编号", ""), "field": kv.get("字段", ""),
                    "body": body,
                })
                i = j
                continue
        i += 1
    m = re.search(r"ERROR (\d+) 项，WARN (\d+) 项，说明 (\d+) 项，未验证项 (\d+) 条", out)
    counts = None
    if m:
        counts = {"error": int(m.group(1)), "warn": int(m.group(2)),
                  "note": int(m.group(3)), "unverified": int(m.group(4))}
    m2 = re.search(r"退出码：(\d+)", out)
    printed = int(m2.group(1)) if m2 else None
    return diags, counts, printed


def has(diags, level, kind=None, ids=None, field=None, text=None):
    for d in diags:
        if d["level"] != level:
            continue
        if kind is not None and d["kind"] != kind:
            continue
        if ids is not None and d["ids"] != ids:
            continue
        if field is not None and d["field"] != field:
            continue
        if text is not None and text not in " ".join(d["body"]):
            continue
        return True
    return False


def count_level(diags, level):
    return sum(1 for d in diags if d["level"] == level)


def count_class(diags, cls):
    """按衔接诊断的实测行统计分类条数；两份输入合计。"""
    n = 0
    for d in diags:
        if d["level"] != "说明" or d["kind"] != "衔接":
            continue
        if any(b.startswith("实测: 分类=%s" % cls) for b in d["body"]):
            n += 1
    return n


# ---------------------------------------------------------------------------
# 最小独立夹具：坐标全部自定，编号集合沿用文档
# ---------------------------------------------------------------------------

CAP = "候车 5 人；车位 1 公交 + 1 三轮"

NORTH_TIERS = {
    0: {"plat": (-1300, -1180), "bay": (-1180, -1000), "ret": (-400, -200),
        "road": (-1000, -400)},
    1: {"plat": (1380, 1500), "bay": (1200, 1380), "ret": (400, 600),
        "road": (600, 1200)},
    2: {"plat": (2500, 2620), "bay": (2620, 2800), "ret": (3400, 3600),
        "road": (2800, 3400)},
}

FAR_TIERS = {
    0: {"plat": (-5000, -4880), "bay": (-4880, -4700), "ret": (-4100, -3900),
        "road": (-4700, -4100), "side": "S"},
    1: {"plat": (-6020, -5900), "bay": (-6200, -6020), "ret": (-7100, -6800),
        "road": (-6800, -6200), "side": "N"},
}


def rect(x0, x1, y0, y1):
    return {"x0": x0, "x1": x1, "y0": y0, "y1": y1}


def center_of(r):
    return [(r["x0"] + r["x1"]) / 2.0, (r["y0"] + r["y1"]) / 2.0]


def row_of(rec):
    row = {"id": rec["id"], "name": rec["name"], "tier": rec["tier"],
           "term": bool(rec.get("term")),
           "plat": center_of(rec["plat"]),
           "bay": [rec["bay"]["x0"], rec["bay"]["x1"], rec["bay"]["y0"], rec["bay"]["y1"]],
           "ret": center_of(rec["ret"]),
           "cross": [rec["cross"]["x0"], rec["cross"]["x1"],
                     rec["cross"]["y0"], rec["cross"]["y1"]],
           "cap": rec["cap"]}
    if "side" in rec:
        row["side"] = rec["side"]
    return row


def north_station(sid, name, cx, tier, term=False, west=False, cross=None):
    t = NORTH_TIERS[tier]
    plat = rect(cx - 200, cx + 200, t["plat"][0], t["plat"][1])
    bay = rect(cx - 210, cx + 210, t["bay"][0], t["bay"][1])
    ret = rect(cx - 200, cx + 200, t["ret"][0], t["ret"][1])
    if cross is None:
        if west:
            cross = rect(cx - 510, cx - 210, t["road"][0], t["road"][1])
        else:
            cross = rect(cx + 210, cx + 510, t["road"][0], t["road"][1])
    rec = {"id": sid, "name": name, "tier": tier, "cx": cx,
           "plat": plat, "bay": bay, "ret": ret, "cross": cross, "cap": CAP,
           "crossSide": -1 if west else 1}
    if term:
        rec["term"] = True
    return rec, row_of(rec)


def far_station(sid, name, cx, tier, term=False, cross=None):
    t = FAR_TIERS[tier]
    plat = rect(cx - 200, cx + 200, t["plat"][0], t["plat"][1])
    bay = rect(cx - 210, cx + 210, t["bay"][0], t["bay"][1])
    ret = rect(cx - 200, cx + 200, t["ret"][0], t["ret"][1])
    if cross is None:
        cross = rect(cx + 210, cx + 510, t["road"][0], t["road"][1])
    rec = {"id": sid, "name": name, "tier": tier, "cx": cx, "side": t["side"],
           "plat": plat, "bay": bay, "ret": ret, "cross": cross, "cap": CAP}
    if term:
        rec["term"] = True
    return rec, row_of(rec)


def fixture():
    d = {}
    d["meta"] = {
        "unit": "cm",
        "map": rect(-4000, 4000, -2000, 4000),
        "mapFar": rect(-4000, 4000, -7500, -3000),
    }
    d["bands"] = [
        {"tier": 0, "key": "walk", "name": "步道", "y0": -1500, "y1": -1300},
        {"tier": 0, "key": "bay", "name": "港湾带", "y0": -1300, "y1": -1000},
        {"tier": 0, "key": "road", "name": "一层车行道", "y0": -1000, "y1": -400},
        {"tier": 0, "key": "side", "name": "人行道", "y0": -400, "y1": -200},
        {"tier": 0, "key": "build", "name": "建筑带", "y0": -200, "y1": 200},
        {"tier": -1, "key": "cliff", "name": "崖带", "y0": 200, "y1": 400},
        {"tier": 1, "key": "walk", "name": "观景带", "y0": 400, "y1": 600},
        {"tier": 1, "key": "road", "name": "二层车行道", "y0": 600, "y1": 1200},
        {"tier": 1, "key": "bay", "name": "港湾带", "y0": 1200, "y1": 1500},
        {"tier": 1, "key": "side", "name": "人行道", "y0": 1500, "y1": 1700},
        {"tier": 1, "key": "build", "name": "建筑带", "y0": 1700, "y1": 2100},
        {"tier": -1, "key": "cliff", "name": "崖带", "y0": 2100, "y1": 2300},
        {"tier": 2, "key": "walk", "name": "观景带", "y0": 2300, "y1": 2500},
        {"tier": 2, "key": "bay", "name": "港湾带", "y0": 2500, "y1": 2800},
        {"tier": 2, "key": "road", "name": "三层车行道", "y0": 2800, "y1": 3400},
        {"tier": 2, "key": "side", "name": "人行道", "y0": 3400, "y1": 3600},
        {"tier": 2, "key": "build", "name": "建筑带", "y0": 3600, "y1": 4000},
    ]
    far = {}
    far["bands"] = [
        {"tier": 0, "key": "walk", "name": "江滩步道", "y0": -3500, "y1": -3300},
        {"tier": 0, "key": "quay", "name": "码头区", "y0": -3800, "y1": -3500},
        {"tier": 0, "key": "ret", "name": "下车点带", "y0": -4100, "y1": -3800},
        {"tier": 0, "key": "road", "name": "对岸路", "y0": -4700, "y1": -4100},
        {"tier": 0, "key": "bay", "name": "港湾带", "y0": -5000, "y1": -4700},
        {"tier": 0, "key": "side", "name": "人行道", "y0": -5200, "y1": -5000},
        {"tier": 0, "key": "build", "name": "建筑带", "y0": -5600, "y1": -5200},
        {"tier": -1, "key": "cliff", "name": "崖带", "y0": -5900, "y1": -5600},
        {"tier": 1, "key": "walk", "name": "崖顶观景带", "y0": -6200, "y1": -5900},
        {"tier": 1, "key": "road", "name": "对岸大道", "y0": -6800, "y1": -6200},
        {"tier": 1, "key": "bay", "name": "港湾带", "y0": -7100, "y1": -6800},
        {"tier": 1, "key": "side", "name": "人行道", "y0": -7300, "y1": -7100},
        {"tier": 1, "key": "build", "name": "建筑带", "y0": -7500, "y1": -7300},
    ]

    n_stops = []
    n_rows = []
    for sid, name, cx, tier, term, west in (
        ("ST0", "总站", -3400, 0, True, False),
        ("ST1", "一站", -2400, 0, False, False),
        ("ST2", "二站", -1400, 0, False, False),
        ("ST3", "三站", -400, 0, False, False),
        ("ST4", "四站", 600, 0, False, False),
        ("ST5", "五站", -3000, 1, False, False),
        ("ST6", "六站", -1000, 1, False, False),
        ("ST7", "七站", -2000, 2, False, False),
        ("ST8", "八站", 1000, 2, True, True),
    ):
        rec, row = north_station(sid, name, cx, tier, term, west)
        n_stops.append(rec)
        n_rows.append(row)
    d["stops"] = n_stops
    d["checks"] = {"stopRows": n_rows, "stops": 9}

    f_stops = []
    f_rows = []
    st9_cross = rect(-3190, -2890, -4700, -4100)
    for sid, name, cx, tier, term, ov in (
        ("ST9", "码头站", -3400, 0, True, st9_cross),
        ("ST10", "茶坊站", -1400, 0, False, None),
        ("ST11", "电玩站", -3000, 1, False, None),
        ("ST12", "商场站", -1500, 1, False, None),
        ("ST13", "别墅站", 0, 1, False, None),
        ("ST14", "索道站", 1400, 1, True, None),
        ("ST15", "洗浴站", 1000, 0, False, None),
        ("ST16", "商街站", 2200, 1, False, None),
        ("ST17", "游园站", 2000, 0, False, None),
    ):
        rec, row = far_station(sid, name, cx, tier, term, ov)
        f_stops.append(rec)
        f_rows.append(row)
    far["stops"] = f_stops
    far["crossings"] = []
    far["crossingAliases"] = {"X3": "ST9.cross"}
    far["street"] = {
        "id": "W01", "name": "阶梯步行街",
        "x0": -2600, "x1": -1800, "y0": -5600, "y1": -5200,
        "segs": [
            {"kind": "stair", "side": "W", "x0": -2600, "x1": -2200,
             "y0": -5300, "y1": -5200, "zA": 0, "zB": 100},
            {"kind": "plat", "side": "", "x0": -2600, "x1": -1800,
             "y0": -5600, "y1": -5300, "z": 100},
        ],
        "planters": [],
    }
    far["buildings"] = [{"id": "D01", "name": "楼", "x0": 400, "x1": 800,
                         "y0": -5600, "y1": -5200}]
    far["trikeBays"] = [{"id": "W1", "name": "三轮车位", "x0": 1550, "x1": 1750,
                         "y0": -4100, "y1": -3900}]
    far["vanBays"] = []
    far["stopOrder"] = ["ST9", "ST10", "ST17", "ST15", "ST11", "ST12",
                        "ST13", "ST14", "ST16"]
    d["far"] = far
    d["farChecks"] = {"stopRows": f_rows, "stops": 9}

    d["buildings"] = [{"id": "B01", "name": "铺", "x0": -3900, "x1": -3500,
                       "y0": -200, "y1": 200}]
    d["trikeBays"] = []
    d["vanBays"] = []
    d["extraCrossings"] = [
        {"id": "X1", "name": "梯坎口一", "x0": -2000, "x1": -1700,
         "y0": 600, "y1": 1200},
        {"id": "X2", "name": "梯坎口二", "x0": 500, "x1": 800,
         "y0": 600, "y1": 1200},
    ]
    d["crossCrossings"] = [
        {"id": "X4", "name": "北引道斑马线", "x0": 2950, "x1": 3750,
         "y0": -1900, "y1": -1600},
        {"id": "X5", "name": "南引道斑马线", "x0": 2950, "x1": 3750,
         "y0": -7400, "y1": -7100},
    ]
    d["bridge"] = {
        "id": "BR1", "x0": 2900, "x1": 3700, "y0": -7500, "y1": -1000,
        "road": {"x0": 3000, "x1": 3600},
        "walkW": {"x0": 2900, "x1": 3000},
        "walkE": {"x0": 3600, "x1": 3700},
        "lanes": {"south": {"x0": 3000, "x1": 3300},
                  "north": {"x0": 3300, "x1": 3600}},
        "northApproach": {"y0": -3000, "y1": -1000},
        "main": {"y0": -6000, "y1": -3000},
        "southApproach": {"y0": -7500, "y1": -6000},
    }
    d["crossLine"] = {"stops": ["ST4", "ST10", "ST9"]}
    d["trees"], far["trees"] = [], []
    d["pedestrianAccess"] = {
        "minWidth": 200, "curbWidth": 20, "flushCrossings": True,
        "stationLinks": {st["id"]: [st["cross"]["x0"] + 50, st["cross"]["x1"] - 50]
                         for st in n_stops + f_stops},
        "streetLink": {"id": "W01", "via": "X3", "side": "S", "entryX": [-2600, -2400]},
    }
    return d


def legacy_pair():
    # 仅在反例恢复旧双实体。即使偏移后不再重叠，也必须拒绝独立 X3。
    d = fixture()
    set_station(d, "ST9", "cross", rect(-3300, -3000, -4700, -4100))
    d["far"]["crossings"] = [dict(rect(-2600, -2300, -4700, -4100), id="X3")]
    return d


def holders(d, sid):
    if sid in ("X1", "X2"):
        return d["extraCrossings"], None
    if sid == "X3":
        return d["far"]["crossings"], None
    if sid in ("X4", "X5"):
        return d["crossCrossings"], None
    if int(sid[2:]) <= 8:
        return d["stops"], d["checks"]["stopRows"]
    return d["far"]["stops"], d["farChecks"]["stopRows"]


def set_crossing(d, cid, r):
    lst, _ = holders(d, cid)
    for c in lst:
        if c.get("id") == cid:
            c["x0"] = r["x0"]
            c["x1"] = r["x1"]
            c["y0"] = r["y0"]
            c["y1"] = r["y1"]


def set_station(d, sid, key, value):
    stops, rows = holders(d, sid)
    for s in stops:
        if s["id"] == sid:
            s[key] = value
    for row in rows:
        if row["id"] != sid:
            continue
        if key in ("plat", "ret"):
            row[key] = center_of(value)
        elif key in ("bay", "cross"):
            row[key] = [value["x0"], value["x1"], value["y0"], value["y1"]]
        else:
            row[key] = value


def write_pair(p, a, b=None):
    p.write(REL_A, a)
    p.write(REL_B, b if b is not None else copy.deepcopy(a))


def scenario(title):
    SCENARIOS[0] += 1
    note("S%02d %s" % (SCENARIOS[0], title))


def run_pair(p, a, b=None):
    write_pair(p, a, b)
    code, out, err = run(p.root)
    diags, counts, printed = parse(out)
    return code, out, err, diags, counts, printed


# ---------------------------------------------------------------------------
# 场景
# ---------------------------------------------------------------------------

def s_official():
    scenario("正式两份原样")
    with Probe() as p:
        p.copy_official()
        code, out, err = run(p.root)
        diags, counts, printed = parse(out)
        check(code == 0, "正式输入退出码 0，实际 %s" % code)
        check(printed == 0, "打印退出码 0，实际 %s" % printed)
        check(counts is not None and counts["error"] == 0,
              "正式输入 ERROR 0，实际 %s" % (counts and counts["error"]))
        check(counts["warn"] == 0 and counts["unverified"] == 6, "静态无警告，保留 UE 待验项")
        check("北岸 11 条、对岸 9 条、桥头 2 条，合计 22 条" in out, "实体条数")
        check("ST9.cross × X3" not in out and "X3 共享 ST9.cross" in out, "无第二个实体")
        check(count_class(diags, "经指定连接区") == 72, "两图各 36 个连接端")
        check(not has(diags, "WARN", "道路重复覆盖"), "各路无重复覆盖")
        check(out.count("跨路 ") == 394, "每份 231 对中含 197 对跨路矩形")
        for rel in (REL_A, REL_B):
            with open(os.path.join(p.root, rel), encoding="utf8") as f:
                data = json.load(f)
            far = data["far"]
            st9 = next(s for s in far["stops"] if s["id"] == "ST9")
            check(st9["cross"] == rect(-3260, -2960, -8500, -7900), "共享横道坐标")
            for bank, key, x in ((data, "V1", -3940), (far, "W3", 3760)):
                bay = next(b for b in bank["trikeBays"] if b["id"] == key)
                check([bay["x0"], bay["x1"]] == [x, x + 240], key + " 挪位")
            for st in data["stops"] + far["stops"]:
                r = st["ret"]
                depth = 300 if st["id"] in ("ST11", "ST12", "ST13", "ST14", "ST16") else 200
                check((r["x1"] - r["x0"], r["y1"] - r["y0"]) == (400, depth), st["id"] + " 返程尺寸")


def s_fixture():
    scenario("最小独立夹具")
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, fixture())
        check(code == 0, "夹具退出码 0，实际 %s；%s" % (code, err[:200]))
        check(counts is not None and counts["error"] == 0,
              "夹具 ERROR 0，实际 %s" % (counts and counts["error"]))
        check(counts["warn"] == 0, "夹具无警告")
        check(count_class(diags, "经指定连接区") == 72, "不同坐标的两岸各站通行复算")
        check("步行街口 | x -2600…-2200" in out, "夹具推导步行街口")
        check(has(diags, "说明", "步行街连接"), "夹具 W01 横接无占用")
        check("（未变）" in out, "夹具输入运行前后摘要未变")


def s_shuffle():
    scenario("数组乱序与无关字段")
    base = fixture()
    a = copy.deepcopy(base)
    a["stops"] = list(reversed(a["stops"]))
    a["checks"]["stopRows"] = list(reversed(a["checks"]["stopRows"]))
    a["far"]["stops"] = list(reversed(a["far"]["stops"]))
    a["farChecks"]["stopRows"] = list(reversed(a["farChecks"]["stopRows"]))
    a["extraCrossings"] = list(reversed(a["extraCrossings"]))
    a["far"]["crossings"] = list(reversed(a["far"]["crossings"]))
    a["crossCrossings"] = list(reversed(a["crossCrossings"]))
    a["meta"]["note"] = "无关字段"
    a["stops"][0]["note"] = "无关字段"
    with Probe() as p:
        code0, out0, err0, d0, c0, pr0 = run_pair(p, fixture())
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 0, "乱序退出码 0，实际 %s；%s" % (code, err[:200]))
        check(counts == c0, "乱序后计数与原夹具一致：%s 对 %s" % (counts, c0))
        check(sorted((d["level"], d["kind"], d["ids"], d["field"]) for d in diags)
              == sorted((d["level"], d["kind"], d["ids"], d["field"]) for d in d0),
              "乱序后诊断集合与原夹具一致")


def s_adjacent_no_cross():
    scenario("相邻无交")
    a = legacy_pair()
    set_crossing(a, "X3", rect(-2999, -2699, -4700, -4100))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "旧实体被拒，相邻无交退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "编号集合不一致", "对岸另加斑马线"), "独立 X3 违规")
        check(not has(diags, "WARN", "斑马线重叠"), "相邻无交不报重叠")
        check(not has(diags, "WARN", "道路重复覆盖"), "相邻无交不报道路重复覆盖")
        check("ST9.cross × X3 | 分离" in out, "相邻无交判为分离")
        check("x 间隙 1 cm" in out, "相邻无交间隙 1 cm")

def s_partial_overlap():
    scenario("部分重叠")
    a = legacy_pair()
    set_crossing(a, "X3", rect(-3100, -2800, -4700, -4100))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "旧实体被拒，部分重叠退出码 1，实际 %s" % code)
        check(has(diags, "WARN", "斑马线重叠", "ST9.cross × X3"), "部分重叠报 WARN")
        check("交叠 100×600" in out, "部分重叠尺寸 100×600")
        check(has(diags, "WARN", "道路重复覆盖", "F-road-tier0",
                  text="重复覆盖 60000 cm²"), "部分重叠重复面积 60000 cm²")


def s_shared_edge():
    scenario("共边")
    a = legacy_pair()
    set_crossing(a, "X3", rect(-3000, -2700, -4700, -4100))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "旧实体被拒，共边退出码 1，实际 %s" % code)
        check("ST9.cross × X3 | 共边" in out, "共边判为共边")
        check("公共边长 600 cm" in out, "共边公共边长 600 cm")
        check(not has(diags, "WARN", "斑马线重叠"), "共边不报重叠")
        check(not has(diags, "WARN", "道路重复覆盖"), "共边不报道路重复覆盖")


def s_corner():
    scenario("角点接触")
    a = legacy_pair()
    set_station(a, "ST9", "cross", rect(-3300, -3000, -4700, -4400))
    set_crossing(a, "X3", rect(-3000, -2700, -4400, -4100))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "角点退出码 1，实际 %s" % code)
        check("ST9.cross × X3 | 角点" in out, "角点接触判为角点")
        check(not has(diags, "WARN", "斑马线重叠"), "角点不报重叠")
        check(not has(diags, "WARN", "道路重复覆盖"), "角点不报道路重复覆盖")
        check(has(diags, "ERROR", "漏跨", "ST9.cross"), "角点夹具的 ST9.cross 报漏跨")
        check(has(diags, "ERROR", "漏跨", "X3"), "角点夹具的 X3 报漏跨")


def s_identical():
    scenario("完全重合")
    a = legacy_pair()
    set_crossing(a, "X3", rect(-3300, -3000, -4700, -4100))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "完全重合退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "完全重复", "ST9.cross × X3"), "完全重合报 ERROR")
        check("重复 180000 cm²" in out, "完全重合重复面积 180000 cm²")


def s_triple_overlap():
    scenario("三重重叠")
    a = legacy_pair()
    set_crossing(a, "X3", rect(-3200, -2900, -4700, -4100))
    set_station(a, "ST10", "cross", rect(-3100, -2800, -4700, -4100))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "旧实体被拒，三重重叠退出码 1，实际 %s" % code)
        check("最多 3 层" in out, "道路覆盖出现 3 层")
        check("重复 180000 cm²" in out, "三重覆盖只计一次：重复 180000 cm²")
        check("并集 660000 cm²" in out, "三重重叠并集含同路另两条：660000 cm²")
        check(has(diags, "WARN", "斑马线重叠", "ST9.cross × X3"), "ST9.cross × X3 报重叠")
        check(has(diags, "WARN", "斑马线重叠", "ST10.cross × ST9.cross"),
              "ST10.cross × ST9.cross 报重叠")
        check(has(diags, "WARN", "斑马线重叠", "ST10.cross × X3"), "ST10.cross × X3 报重叠")


def s_shift_remove():
    scenario("偏移后消除重叠")
    a = legacy_pair()
    set_crossing(a, "X3", rect(-3100, -2800, -4700, -4100))
    b = legacy_pair()
    set_crossing(b, "X3", rect(-2900, -2600, -4700, -4100))
    with Probe() as p:
        code1, out1, err1, d1, c1, pr1 = run_pair(p, a)
        code2, out2, err2, d2, c2, pr2 = run_pair(p, b)
        check(has(d1, "WARN", "斑马线重叠", "ST9.cross × X3"), "偏移前有重叠")
        check(code2 == 1, "旧实体被拒，偏移后退出码 1，实际 %s" % code2)
        check(not has(d2, "WARN", "斑马线重叠"), "偏移后不再报重叠")
        check(not has(d2, "WARN", "道路重复覆盖"), "偏移后不再报道路重复覆盖")
        check("ST9.cross × X3 | 分离" in out2, "偏移后判为分离")


def s_shift_add():
    scenario("偏移后新增重叠")
    a = legacy_pair()
    set_crossing(a, "X3", rect(-1300, -1000, -4700, -4100))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "旧实体被拒，新增重叠退出码 1，实际 %s" % code)
        check(has(diags, "WARN", "斑马线重叠", "ST10.cross × X3"), "新增重叠报 WARN")
        check(not has(diags, "WARN", "斑马线重叠", "ST9.cross × X3"), "原重叠已消除")
        check(has(diags, "WARN", "道路重复覆盖", "F-road-tier0",
                  text="重复覆盖 114000 cm²"), "新增重叠重复面积 114000 cm²")


def s_wrong_direction():
    scenario("方向错误")
    a = fixture()
    set_station(a, "ST1", "plat", rect(-2600, -2200, -400, -280))
    set_station(a, "ST1", "bay", rect(-2610, -2190, -280, -100))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "方向错误退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "方向错误", "ST1"), "方向错误报 ERROR")


def s_missing_id():
    scenario("缺号")
    a = fixture()
    a["stops"] = [s for s in a["stops"] if s["id"] != "ST3"]
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "缺号退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "站表多号", "ST3"), "站点缺号时站表多号")
        check(has(diags, "ERROR", "编号集合不一致", "北岸站"), "缺号报编号集合不一致")
        check(has(diags, "ERROR", "站数不一致", "checks"), "缺号报站数不一致")


def s_row_missing():
    scenario("站表缺行")
    a = fixture()
    a["checks"]["stopRows"] = [r for r in a["checks"]["stopRows"] if r["id"] != "ST3"]
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "站表缺行退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "站表缺号", "ST3"), "站表缺行报站表缺号")


def s_duplicate_id():
    scenario("重号")
    a = fixture()
    a["extraCrossings"].append({"id": "X1", "name": "重号副本",
                                "x0": -1900, "x1": -1600, "y0": 600, "y1": 1200})
    a["checks"]["stopRows"].append(copy.deepcopy(a["checks"]["stopRows"][0]))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "重号退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "编号重复", "X1"), "重号斑马线报编号重复")
        check(has(diags, "ERROR", "编号重复", "ST0"), "重号站表行报编号重复")
        check(not has(diags, "WARN", "斑马线重叠"),
              "重号记录不参与衍生运算，不产生重叠")


def s_both_wrong():
    scenario("同错双图")
    a = fixture()
    set_station(a, "ST2", "cross", rect(-1190, -890, -1000, -500))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a, copy.deepcopy(a))
        check(code == 1, "同错双图退出码 1，实际 %s" % code)
        check(count_level(diags, "ERROR") >= 2, "同错双图两份都报")
        files = set(d["file"] for d in diags
                    if d["level"] == "ERROR" and d["kind"] == "漏跨")
        check(len(files) == 2, "漏跨在两份输入上各报一次")


def s_single_offset():
    scenario("单图偏移")
    a = fixture()
    b = copy.deepcopy(a)
    set_station(b, "ST4", "cross", rect(900, 1200, -1000, -400))
    set_station(b, "ST4", "cap", "候车 9 人")
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a, b)
        check(code == 1, "单图偏移退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "两份输入不一致"), "单图偏移报两份输入不一致")
        check(count_level(diags, "ERROR") >= 3, "单图偏移按字段逐项报出")


def s_out_of_bounds():
    scenario("越界")
    a = fixture()
    set_crossing(a, "X1", rect(3900, 4200, 600, 1200))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "越界退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "越界", "X1"), "越界报 ERROR")


def s_partial_span():
    scenario("漏跨")
    a = fixture()
    set_crossing(a, "X2", rect(500, 800, 600, 900))
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "漏跨退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "漏跨", "X2"), "漏跨报 ERROR")


def s_summary_mismatch():
    scenario("摘要错误")
    a = fixture()
    a["checks"]["stopRows"][0]["cap"] = "候车 9 人"
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "摘要错误退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "摘要不一致", "ST0"), "摘要错误报 ERROR")


def s_bool_null_extreme():
    scenario("布尔、null 与极端值")
    a = fixture()
    a["stops"][1]["cross"]["x0"] = True
    a["stops"][2]["cross"]["y0"] = None
    a["stops"][3]["cross"]["x1"] = 10 ** 18
    a["checks"]["stopRows"][3]["cross"] = [-190, 10 ** 18, -1000, -400]
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "非法值退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "结构错误", "ST1"), "布尔值报结构错误")
        check(has(diags, "ERROR", "结构错误", "ST2"), "null 报结构错误")
        check(has(diags, "ERROR", "越界", "ST3.cross"), "极端值报越界")
        check("Traceback" not in out and "Traceback" not in err,
              "非法值不产生未处理异常")


def s_bad_json():
    scenario("坏 JSON")
    a = fixture()
    with Probe() as p:
        p.write(REL_A, a)
        p.write_text(REL_B, "{ 不是合法 JSON")
        code, out, err = run(p.root)
        diags, counts, printed = parse(out)
        check(code == 2, "坏 JSON 退出码 2，实际 %s" % code)
        check(has(diags, "ERROR", "读取或解析失败"), "坏 JSON 报读取或解析失败")
        check("斑马线记录：北岸 11 条" in out, "另一份输入仍被检查")


def s_missing_file():
    scenario("缺文件")
    a = fixture()
    with Probe() as p:
        p.write(REL_A, a)
        code, out, err = run(p.root)
        diags, counts, printed = parse(out)
        check(code == 2, "缺文件退出码 2，实际 %s" % code)
        check(has(diags, "ERROR", "读取或解析失败"), "缺文件报读取或解析失败")
        check("斑马线记录：北岸 11 条" in out, "另一份输入仍被检查")


def s_mixed():
    scenario("混合错误")
    a = fixture()
    set_station(a, "ST1", "cross", rect(-2190, -1890, -1000, -500))
    with Probe() as p:
        p.write(REL_A, a)
        p.write_text(REL_B, "{ 坏 JSON")
        code, out, err = run(p.root)
        diags, counts, printed = parse(out)
        check(code == 2, "混合错误退出码 2，实际 %s" % code)
        check(has(diags, "ERROR", "漏跨", "ST1.cross"), "混合错误仍报数据错误")
        check(has(diags, "ERROR", "读取或解析失败"), "混合错误仍报读取失败")


def s_multi_errors():
    scenario("多错并存")
    a = fixture()
    set_station(a, "ST0", "cross", rect(-3190, -2890, -1000, -500))
    set_crossing(a, "X1", rect(3900, 4200, 600, 1200))
    a["checks"]["stopRows"][1]["cap"] = "候车 9 人"
    with Probe() as p:
        code, out, err, diags, counts, printed = run_pair(p, a)
        check(code == 1, "多错并存退出码 1，实际 %s" % code)
        check(has(diags, "ERROR", "漏跨", "ST0.cross"), "多错并存报漏跨")
        check(has(diags, "ERROR", "越界", "X1"), "多错并存报越界")
        check(has(diags, "ERROR", "摘要不一致", "ST1"), "多错并存报摘要不一致")


def s_bad_root():
    scenario("参数错误")
    code, out, err = run(os.path.join(tempfile.gettempdir(), "m15-not-exist-root"))
    check(code == 2, "根目录不存在退出码 2，实际 %s" % code)
    check("根目录不存在" in out, "参数错误给出说明")


def s_extra():
    scenario("缺边界或非法根节点，仍检查另一份")
    a = fixture()
    del a["meta"]["map"]
    with Probe() as p:
        code, out, err, ds, _, printed = run_pair(p, a, [])
        check(code == printed == 1 and not err, "已解析的结构错误返回 1")
        check(has(ds, "ERROR", "结构错误", "meta") and has(ds, "ERROR", "结构错误", "根节点"),
              "两份结构错误分别定位")
        check(not has(ds, "ERROR", "漏跨", "ST0.cross"), "无北岸边界不推导北岸漏跨")

    scenario("两图同错，严格检查字段类型和站序")
    a = fixture()
    a["checks"]["stopRows"][0]["term"] = "False"
    del a["farChecks"]["stopRows"][0]["side"]
    a["stops"][1]["cx"] = False
    a["stops"][2]["plat"]["x1"] = 10 ** 400
    a["bands"][0]["key"] = []
    a["far"]["stopOrder"] = [{}]
    a["crossLine"]["stops"] = []
    a["far"]["street"]["segs"][0]["zA"] = None
    with Probe() as p:
        code, out, err, ds, _, printed = run_pair(p, a)
        check(code == printed == 1 and not err, "多处同错不崩溃")
        for kind, ids in (("站表字段不一致", "ST0"), ("站表字段不一致", "ST9"),
                          ("结构错误", "ST1"), ("结构错误", "ST2"), ("结构错误", "bands[0]"),
                          ("引用缺失", "{}"), ("结构错误", "crossLine.stops"),
                          ("结构错误", "far.street.segs[0]")):
            check(sum(d["kind"] == kind and d["ids"] == ids and d["level"] == "ERROR"
                      for d in ds) == 2, "两份均定位 " + ids)

    scenario("层级和摘要一起改错，港湾后站台错位")
    a = fixture()
    a["stops"][0]["tier"] = a["checks"]["stopRows"][0]["tier"] = 1
    a["stops"][1]["plat"]["y1"] += 1
    a["stops"][2]["cx"] += 1
    with Probe() as p:
        code, out, err, ds, _, printed = run_pair(p, a)
        check(code == printed == 1 and not err, "几何与记录不符返回 1")
        check(has(ds, "ERROR", "站点道路不一致", "ST0"), "层级按实际道路核对")
        check(has(ds, "ERROR", "站点边界不一致", "ST1"), "站台压港湾")
        check(has(ds, "ERROR", "站点中心不一致", "ST2"), "中心偏移")

    scenario("单图车位偏移，带与台阶乱序及无关备注")
    a, b = fixture(), fixture()
    b["bands"].reverse()
    b["far"]["street"]["segs"].reverse()
    b["bridge"]["road"]["note"] = "备注"
    b["far"]["trikeBays"][0]["x1"] += 1
    with Probe() as p:
        code, out, err, ds, _, printed = run_pair(p, a, b)
        check(code == printed == 1 and not err, "仅车位偏移返回 1")
        check(count_level(ds, "ERROR") == 1 and has(ds, "ERROR", "两份输入不一致",
              "obstacle:far.trikeBays:W1"), "乱序无影响，仅报车位差异")

    scenario("横道伸出道路带与端头证据")
    a = fixture()
    a["extraCrossings"][0]["y0"] -= 1
    with Probe() as p:
        code, out, err, ds, _, printed = run_pair(p, a)
        check(code == printed == 0 and not err, "只伸出 1 cm 不判漏跨")
        check(has(ds, "WARN", "伸出道路带", "X1", text="超出 1 cm"), "按原始长度检查伸出")
        check(has(ds, "说明", "衔接", "ST9 候车侧", text="分类=经指定连接区"), "港湾角点不判直达")
        check(has(ds, "说明", "衔接", "ST9 返程侧", text="分类=经指定连接区"), "返程侧横接")

    scenario("同错双图的共享引用、尺寸、通行门槛")
    a = fixture()
    a["far"]["crossingAliases"]["X3"] = "ST10.cross"
    set_station(a, "ST11", "ret", rect(-3200, -2800, -7000, -6800))
    set_station(a, "ST5", "ret", rect(-3200, -2800, 300, 600))
    a["pedestrianAccess"]["stationLinks"]["ST0"] = [-3190, -2991]
    a["pedestrianAccess"]["stationLinks"]["ST1"] = [-1890, -1690]
    a["pedestrianAccess"]["streetLink"]["entryX"] = [-2600, -2401]
    with Probe() as p:
        code, out, err, ds, _, printed = run_pair(p, a)
        check(code == printed == 1 and not err, "同错拒绝")
        for kind, key in (("共享横道错误", "X3"), ("站点尺寸不符", "ST11"), ("站点尺寸不符", "ST5"),
                          ("连接区间错误", "ST0"), ("连接区间错误", "ST1"), ("步行街连接错误", "W01 × X3")):
            check(len({d["file"] for d in ds if d["kind"] == kind and d["ids"] == key}) == 2, kind + key)

    scenario("树木、摆件、路缘及 W01 连接区")
    a = fixture()
    a["far"]["trees"] = [[-1450, -5960]]
    a["props"] = [{"id": "bench", "x": -3100, "y": -1100}]
    a["far"]["buildings"].append(dict(rect(-2700, -2580, -5200, -5100), id="hall"))
    with Probe() as p:
        code, out, err, ds, _, printed = run_pair(p, a)
        check(code == printed == 1 and not err, "遮挡返回数据错误")
        check(has(ds, "ERROR", "端头连接受阻", "ST12 候车侧", text="trees"), "站台树木")
        check(has(ds, "ERROR", "端头连接受阻", "ST0 候车侧", text="bench"), "摆件")
        check(has(ds, "ERROR", "步行街连接受阻", text="hall"), "横接段阻挡")
        a["pedestrianAccess"]["flushCrossings"] = False
        check(has(run_pair(p, a)[3], "ERROR", "通行规则错误"), "路缘未开口")

    scenario("正式老车位回退与旧树位")
    with open(os.path.join(REPO, REL_A), encoding="utf8") as f:
        a = json.load(f)
    for bank, key, x in ((a, "V1", -3990), (a["far"], "W3", 3700)):
        next(b for b in bank["trikeBays"] if b["id"] == key).update(x0=x, x1=x + 240)
    a["far"]["trees"].append([-1400, -11650])
    with Probe() as p:
        code, out, err, ds, _, printed = run_pair(p, a)
        check(code == printed == 1 and not err, "原车位影响端头")
        for key, obstacle in (("ST0 候车侧", "V1"), ("ST14 返程侧", "W3"), ("ST12 候车侧", "trees")):
            check(has(ds, "ERROR", "端头连接受阻", key, text=obstacle), key + obstacle)


def s_current_bounds():
    scenario("连接主通道与端口错位")
    a = fixture()
    a["far"]["bands"] = [b for b in a["far"]["bands"] if b["key"] != "ret"]
    a["pedestrianAccess"]["curbWidth"] = 21
    with Probe() as p:
        check(has(run_pair(p, a)[3], "ERROR", "通行规则错误"), "20 cm 路缘计入既有横断面")
        a["pedestrianAccess"]["curbWidth"] = 20
        code, out, err, ds, _, printed = run_pair(p, a)
        check(code == printed == 1 and not err and has(ds, "ERROR", "连接带不连续"), "缺下车点带")
        check(has(ds, "ERROR", "连接端不完整"), "缺证不能静默跳过")
        a = fixture()
        del a["far"]["crossingAliases"]
        check(has(run_pair(p, a)[3], "ERROR", "共享横道错误"), "缺共享引用")
        a = fixture()
        set_station(a, "ST9", "cross", rect(-3180, -2890, -4700, -4100))
        check(has(run_pair(p, a)[3], "ERROR", "横道尺寸不符", "ST9.cross"), "站点横道宽度不可缩减")


def s_svg():
    scenario("俯视图与底图逐项投影")
    with open(os.path.join(REPO, REL_A), encoding="utf8") as f:
        data = json.load(f)
    far = data["far"]
    root = ET.parse(os.path.join(REPO, "ArtPreviews/MapDesign/地图俯视布局图.svg")).getroot()
    rects = list(root.iter("{http://www.w3.org/2000/svg}rect"))
    def box(node):
        return tuple(float(node.get(k, 0)) for k in ("x", "y", "width", "height"))
    def project(obj):
        return (570 + obj["x0"] / 10, 620 - obj["y1"] / 10,
                (obj["x1"] - obj["x0"]) / 10, (obj["y1"] - obj["y0"]) / 10)
    def coords(x, y):
        return "%g,%g" % (570 + x / 10, 620 - y / 10)
    stops = data["stops"] + far["stops"]
    marks = [st["cross"] for st in stops] + data["extraCrossings"] + data["crossCrossings"]
    actual = [box(e) for e in rects if e.get("fill") == "#ffffff" and box(e)[2:] in ((30, 60), (80, 30))]
    check(sorted(actual) == sorted(map(project, marks)), "22 条横道各绘一次，不残留 X3")
    for st in stops:
        check(sum(box(e) == project(st["ret"]) and e.get("fill") == "#f5c08a"
                  for e in rects) == 1, st["id"] + " 下车点")
        x = sum(data["pedestrianAccess"]["stationLinks"][st["id"]]) / 2
        for part in ("plat", "ret"):
            obj = st[part]
            y = (obj["y0"] + obj["y1"]) / 2
            edge = st["cross"]["y0"] if y < st["cross"]["y0"] else st["cross"]["y1"]
            line = root.find(".//*[@id='link-%s-%s']" % (st["id"], part))
            check(line is not None and line.get("points").split() == [
                coords(x, edge), coords(x, y), coords(st["cx"], y)], st["id"] + part + " 连接线")
    for bank, cid in ((data, "V1"), (far, "W3")):
        slot = next(v for v in bank["trikeBays"] if v["id"] == cid)
        check(box(root.find(".//*[@id='parking-%s']" % cid)) == project(slot), cid + " 车位")
    check(root.find(".//*[@id='link-W01-X3']").get("points") ==
          "230,1580 230,1510 259,1510 259,1470", "步行街共享横道引导线")
    trees = [(float(c.get("cx")), float(c.get("cy"))) for c in root.iter("{http://www.w3.org/2000/svg}circle")
             if c.get("fill") == "#7fae6d"]
    check(trees.count((380, 1785)) == 1 and (430, 1785) not in trees and
          [-1900, -11650] in far["trees"] and [-1400, -11650] not in far["trees"], "ST12 树木图数一致")


def s_cleanup():
    scenario("收尾：临时目录清理与正式输入摘要")
    before = {}
    for rel in (REL_A, REL_B):
        before[rel] = sha256_of(os.path.join(REPO, rel.replace("/", os.sep)))
    roots = []
    for _ in range(2):
        p = Probe()
        p.__enter__()
        roots.append(p.root)
        p.write(REL_A, fixture())
        p.write(REL_B, fixture())
        run(p.root)
        p.__exit__(None, None, None)
    check(all(not os.path.isdir(r) for r in roots), "本次创建的临时目录已全部清理")
    for rel in (REL_A, REL_B):
        after = sha256_of(os.path.join(REPO, rel.replace("/", os.sep)))
        check(after == before[rel], "正式输入摘要未变：%s" % rel)


def main():
    s_official()
    s_fixture()
    s_shuffle()
    s_adjacent_no_cross()
    s_partial_overlap()
    s_shared_edge()
    s_corner()
    s_identical()
    s_triple_overlap()
    s_shift_remove()
    s_shift_add()
    s_wrong_direction()
    s_missing_id()
    s_row_missing()
    s_duplicate_id()
    s_both_wrong()
    s_single_offset()
    s_out_of_bounds()
    s_partial_span()
    s_summary_mismatch()
    s_bool_null_extreme()
    s_bad_json()
    s_missing_file()
    s_mixed()
    s_multi_errors()
    s_bad_root()
    s_extra()
    s_current_bounds()
    s_svg()
    s_cleanup()
    note("")
    note("M15 回归：场景 %d 组，断言 %d 项，失败 %d 项" % (
        SCENARIOS[0], ASSERTIONS[0], len(FAILED)))
    if FAILED:
        note("失败清单：")
        for f in FAILED:
            note("  - " + f)
        note("结论：存在失败")
        return 1
    note("结论：全部通过")
    return 0


if __name__ == "__main__":
    sys.exit(main())
