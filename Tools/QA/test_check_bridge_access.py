#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M14 桥头通行与让行复核的回归脚本。

每个场景在自建的临时目录里写两份输入，再用真实命令运行检查器：

    python -X utf8 check_bridge_access.py --root <临时目录>

随后断言退出码与实际诊断文本，不只断言进程是否失败。临时目录在场景结束时
自动清理，脚本收尾再核对一次本脚本自己创建的目录是否全部消失。仓库中的正式
输入只读不改。

基准夹具 minimal() 刻意不采用初版设计文档与现行布局修订的常数：桥宽 900、
车行道 660、车道 380 / 280、人行道各 120、斑马线纵深 250、车位 540×260、
车位与港湾净距 160 / 180、站台 380×100、港湾 440×160、返程下车点 380×180、
站点斑马线 280×560。这样任何把文档值写死的实现都会在本脚本里失败。
"""

import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import traceback
from pathlib import Path

HERE = Path(__file__).resolve().parent
CHECKER = HERE / "check_bridge_access.py"
REPO = HERE.parents[1]
REL_A = "ArtPreviews/MapDesign/地图摆放数据.json"
REL_B = "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json"
TMP_PREFIX = "m14-qa-%d-" % os.getpid()

STATS = {"scenarios": 0, "assertions": 0, "failures": 0}
FAILURES = []
SCENARIOS = []

DIAG_RE = re.compile(
    r"^\[(ERROR|WARN|说明)\] .+ \| 文件=.+ \| 方向=.+ \| 目标=.+ \| 字段=.+$")


def scenario(name):
    def deco(fn):
        SCENARIOS.append((name, fn))
        return fn
    return deco


class Case(object):
    """一个场景的临时仓库副本。"""

    def __init__(self, name):
        self.name = name
        STATS["scenarios"] += 1
        self.tmp = Path(tempfile.mkdtemp(prefix=TMP_PREFIX))
        (self.tmp / "ArtPreviews" / "MapDesign").mkdir(parents=True)
        (self.tmp / "Docs" / "地图数据-20261226").mkdir(parents=True)

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        shutil.rmtree(str(self.tmp), ignore_errors=True)
        return False

    def write(self, rel, data, indent=2, sort_keys=False, separators=None):
        p = self.tmp / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        with open(str(p), "w", encoding="utf-8", newline="\n") as fh:
            json.dump(data, fh, ensure_ascii=False, indent=indent,
                      sort_keys=sort_keys, separators=separators)

    def write_raw(self, rel, text):
        p = self.tmp / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        with open(str(p), "w", encoding="utf-8", newline="\n") as fh:
            fh.write(text)

    def copy_real(self):
        for rel in (REL_A, REL_B):
            dst = self.tmp / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(str(REPO / rel), str(dst))

    def read_real(self, rel):
        with open(str(REPO / rel), "r", encoding="utf-8") as fh:
            return json.load(fh)

    def run(self, extra=None):
        cmd = [sys.executable, "-X", "utf8", str(CHECKER)]
        if extra is None:
            cmd += ["--root", str(self.tmp)]
        else:
            cmd += list(extra)
        proc = subprocess.run(cmd, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, encoding="utf-8",
                              errors="replace")
        return proc.returncode, proc.stdout, proc.stderr


class Probe(object):
    """不建临时目录的收尾场景。"""

    def __init__(self, name):
        self.name = name
        STATS["scenarios"] += 1

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        return False


def ok(c, cond, label, detail=""):
    STATS["assertions"] += 1
    if not cond:
        STATS["failures"] += 1
        FAILURES.append("%s | %s | %s" % (c.name, label, detail))


def eq(c, got, want, label):
    ok(c, got == want, label, "期望 %r 实际 %r" % (want, got))


def has(c, out, needle, label):
    ok(c, needle in out, label, "未出现：%s" % needle)


def hasnt(c, out, needle, label):
    ok(c, needle not in out, label, "不应出现：%s" % needle)


def diag_lines(out, level):
    return [ln for ln in out.splitlines() if ln.startswith("[" + level + "] ")]


def n_errors(out):
    return len(diag_lines(out, "ERROR"))


def n_warns(out):
    return len(diag_lines(out, "WARN"))


def has_diag(out, level, kind, fields=None):
    for ln in diag_lines(out, level):
        if not ln.startswith("[" + level + "] " + kind + " |"):
            continue
        if fields is None:
            return True
        if all(("%s=%s" % (k, v)) in ln for k, v in fields.items()):
            return True
    return False


def kinds(out, level):
    res = []
    for ln in diag_lines(out, level):
        body = ln.split(" | ", 1)[0]
        res.append(body[len(level) + 3:])
    return sorted(res)


def errors_for(out, rel):
    return [ln for ln in diag_lines(out, "ERROR") if ("文件=%s" % rel) in ln]


def expect_error(c, out, kind, fields, label):
    ok(c, has_diag(out, "ERROR", kind, fields), label,
       "缺少诊断：%s %s" % (kind, fields))


def expect_warn(c, out, kind, fields, label):
    ok(c, has_diag(out, "WARN", kind, fields), label,
       "缺少诊断：%s %s" % (kind, fields))


def expect_note(c, out, kind, fields, label):
    ok(c, has_diag(out, "说明", kind, fields), label,
       "缺少诊断：%s %s" % (kind, fields))


def no_error(c, out, kind, label):
    ok(c, not has_diag(out, "ERROR", kind), label, "不应出现 ERROR：%s" % kind)


def no_diag(c, out, level, kind, fields, label):
    ok(c, not has_diag(out, level, kind, fields), label,
       "不应出现：%s %s" % (kind, fields))


def sha256_of(path):
    h = hashlib.sha256()
    with open(str(path), "rb") as fh:
        while True:
            chunk = fh.read(1 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


REAL_BEFORE = {}


# ------------------------------------------------------------------ 夹具

def rect(x0, x1, y0, y1):
    return {"x0": x0, "x1": x1, "y0": y0, "y1": y1}


def station(sid, cx, bay, plat, ret, cross, cap):
    return {"id": sid, "name": sid, "cx": cx, "cap": cap,
            "bay": rect(*bay), "plat": rect(*plat), "ret": rect(*ret),
            "cross": rect(*cross)}


def stop_row(sid, cx, bay, plat, ret, cross, cap):
    return {"id": sid, "name": sid, "cap": cap,
            "bay": list(bay),
            "plat": [cx, (plat[2] + plat[3]) / 2.0],
            "ret": [cx, (ret[2] + ret[3]) / 2.0],
            "cross": list(cross)}


CAP_A = "候车 8 人；车位 1 公交 + 1 三轮"
CAP_B = "候车 6 人；车位 1 公交 + 1 三轮"

ST4_BAY = (1600, 2040, -1300, -1140)
ST4_PLAT = (1600, 1980, -1400, -1300)
ST4_RET = (1600, 1980, -520, -340)
ST4_CROSS = (2040, 2320, -1140, -580)

ST17_BAY = (1620, 2060, -6600, -6440)
ST17_PLAT = (1620, 2000, -6700, -6600)
ST17_RET = (1620, 2000, -5840, -5660)
ST17_CROSS = (2060, 2340, -6440, -5880)


def shift_x(tup, dx):
    return (tup[0] + dx, tup[1] + dx, tup[2], tup[3])


def minimal():
    """最小独立对照：全部由本脚本给出，与正式输入和文档常数都不同。

    桥 x 0…900（车行道 120…780 = 南行 120…500 + 北行 500…780，两侧人行道各
    120），y -6000…-1000；南引道 1000、主桥 3000、北引道 1000。
    斑马线 X4 y -1650…-1400、X5 y -5350…-5100，各纵深 250，横跨 x 0…900。
    上行 x = 250 走南行车道，下行 x = 550 走北行车道，两向各 7800 cm。
    上行 X5 的入口前 300 cm 跨主桥与南引道两段；下行 X4 的入口前 300 cm 全在
    北引道。车位 PK1 x 900…1440、y -1400…-1140；PK2 x 900…1440、
    y -6700…-6440，均为 540×260。PK1 与桥外框、桥东侧人行道共边，与 X4 共享
    角点 (900, -1400)；PK2 与桥东侧人行道在 y 方向相距 440 cm。
    """
    st10_bay = shift_x(ST17_BAY, -4700)
    st10_plat = shift_x(ST17_PLAT, -4700)
    st10_ret = shift_x(ST17_RET, -4700)
    st10_cross = shift_x(ST17_CROSS, -4700)
    st15_bay = shift_x(ST17_BAY, 3900)
    st15_plat = shift_x(ST17_PLAT, 3900)
    st15_ret = shift_x(ST17_RET, 3900)
    st15_cross = shift_x(ST17_CROSS, 3900)
    return {
        "bridge": {
            "id": "BR1", "name": "跨江大桥",
            "x0": 0, "x1": 900, "y0": -6000, "y1": -1000,
            "road": {"x0": 120, "x1": 780},
            "walkW": {"x0": 0, "x1": 120},
            "walkE": {"x0": 780, "x1": 900},
            "lanes": {"south": {"x0": 120, "x1": 500},
                      "north": {"x0": 500, "x1": 780}},
            "northApproach": {"y0": -2000, "y1": -1000, "z": 0},
            "main": {"y0": -5000, "y1": -2000, "zPeak": 120, "segs": 8,
                     "segLen": 375, "rise": 30, "slope": 8, "clearance": 220},
            "southApproach": {"y0": -6000, "y1": -5000, "z": 0},
            "piers": [-4500, -3500, -2500],
            "speed": 400,
        },
        "crossLine": {
            "id": "L3", "name": "跨江线",
            "up": [[900, -500], [250, -500], [250, -6500], [-900, -6500]],
            "down": [[-900, -6800], [550, -6800], [550, -800], [900, -800]],
            "stops": ["ST4", "ST10", "ST9"],
            "length": 16300, "loopSec": 60, "interval": 30, "buses": 2,
            "fare": 2, "hours": "06:00–23:00", "cargo": False,
        },
        "crossCrossings": [
            {"id": "X4", "name": "北引道斑马线", "x0": 0, "x1": 900,
             "y0": -1650, "y1": -1400},
            {"id": "X5", "name": "南引道斑马线", "x0": 0, "x1": 900,
             "y0": -5350, "y1": -5100},
        ],
        "crossBays": [
            {"id": "PK1", "name": "玩家车位·北桥头", "x0": 900, "x1": 1440,
             "y0": -1400, "y1": -1140},
            {"id": "PK2", "name": "玩家车位·南桥头", "x0": 900, "x1": 1440,
             "y0": -6700, "y1": -6440},
        ],
        "bands": [
            {"key": "walk", "name": "滨江步道", "tier": 0,
             "y0": -1650, "y1": -1400},
            {"key": "bay", "name": "港湾带", "tier": 0,
             "y0": -1400, "y1": -1140},
            {"key": "road", "name": "滨江路", "tier": 0,
             "y0": -1140, "y1": -540},
            {"key": "side", "name": "北侧人行道", "tier": 0,
             "y0": -540, "y1": -340},
        ],
        "stops": [station("ST4", 1790, ST4_BAY, ST4_PLAT, ST4_RET,
                          ST4_CROSS, CAP_A)],
        "far": {
            "bands": [
                {"key": "walk", "name": "江滩步道", "tier": 0,
                 "y0": -5840, "y1": -5640},
                {"key": "road", "name": "对岸路", "tier": 0,
                 "y0": -6440, "y1": -5840},
                {"key": "bay", "name": "港湾带", "tier": 0,
                 "y0": -6700, "y1": -6440},
                {"key": "side", "name": "南侧人行道", "tier": 0,
                 "y0": -7000, "y1": -6700},
            ],
            "crossings": [],
            "stops": [
                station("ST10", -2890, st10_bay, st10_plat, st10_ret,
                        st10_cross, CAP_B),
                station("ST15", 5710, st15_bay, st15_plat, st15_ret,
                        st15_cross, CAP_B),
                station("ST17", 1810, ST17_BAY, ST17_PLAT, ST17_RET,
                        ST17_CROSS, CAP_B),
            ],
            "stopOrder": ["ST10", "ST17", "ST15", "ST15", "ST17", "ST10"],
        },
        "checks": {"stopRows": [stop_row("ST4", 1790, ST4_BAY, ST4_PLAT,
                                         ST4_RET, ST4_CROSS, CAP_A)]},
        "farChecks": {"stopRows": [stop_row("ST17", 1810, ST17_BAY, ST17_PLAT,
                                            ST17_RET, ST17_CROSS, CAP_B)]},
        "extraCrossings": [],
        "trees": [[-300, -1200], [1100, -1500]],
        "meta": {"river": {"width": 3000, "y0": -5000, "y1": -2000}},
        "shops": [],
    }


def fixture(c, mutate=None, both=True, which="B"):
    a = minimal()
    b = minimal()
    if mutate is not None:
        if both:
            mutate(a)
            mutate(b)
        elif which == "A":
            mutate(a)
        else:
            mutate(b)
    c.write(REL_A, a)
    c.write(REL_B, b)
    return a, b


def find_crossing(ds, cid):
    for it in ds["crossCrossings"]:
        if it["id"] == cid:
            return it
    return None


def find_bay(ds, pid):
    for it in ds["crossBays"]:
        if it["id"] == pid:
            return it
    return None


def find_far_stop(ds, sid):
    for it in ds["far"]["stops"]:
        if it["id"] == sid:
            return it
    return None


def find_near_stop(ds, sid):
    for it in ds["stops"]:
        if it["id"] == sid:
            return it
    return None


def find_row(rows, sid):
    for it in rows:
        if it["id"] == sid:
            return it
    return None


# ------------------------------------------------------------------ 正例

@scenario("S01 正式两份原样")
def s01(c):
    c.copy_real()
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, err.strip(), "", "标准错误为空")
    eq(c, n_errors(out), 0, "ERROR 项数")
    eq(c, n_warns(out), 2, "WARN 项数")
    has(c, out, "ERROR 0 项，WARN 2 项，说明 226 项，未验证项 12 条", "结论行")
    has(c, out, "退出码：0", "退出码行")
    has(c, out, "入口 [1350, -2000]（里程 2250 cm），出口 [1350, -2300]（里程 2550 cm），穿越长度 300 cm",
        "上行 X4 穿越")
    has(c, out, "入口 [1350, -6800]（里程 7050 cm），出口 [1350, -7100]（里程 7350 cm），穿越长度 300 cm",
        "上行 X5 穿越")
    has(c, out, "入口 [1650, -7100]（里程 6400 cm），出口 [1650, -6800]（里程 6700 cm），穿越长度 300 cm",
        "下行 X5 穿越")
    has(c, out, "入口 [1650, -2300]（里程 11200 cm），出口 [1650, -2000]（里程 11500 cm），穿越长度 300 cm",
        "下行 X4 穿越")
    has(c, out, "起点 [1350, -1700]（里程 1950 cm），途经分区 北引道 300 cm", "上行 X4 减速区")
    has(c, out, "起点 [1350, -6500]（里程 6750 cm），途经分区 主桥 300 cm", "上行 X5 减速区")
    has(c, out, "起点 [1650, -2600]（里程 10900 cm），途经分区 北引道 300 cm", "下行 X4 减速区")
    has(c, out, "起点 [1650, -7400]（里程 6100 cm），途经分区 南引道 300 cm", "下行 X5 减速区")
    has(c, out, "共享 y = -6800，线段 x 1100…1900，长 800 cm", "X5 与主桥共享边界")
    has(c, out, "穿越合计 4 次", "穿越合计")
    expect_note(c, out, "水平净距与文档一致",
                {"目标": "PK1", "字段": "crossBays.PK1 × stops.bay"}, "PK1 与 ST4 港湾 150")
    expect_note(c, out, "水平净距与文档一致",
                {"目标": "PK2", "字段": "crossBays.PK2 × far.stops.bay"}, "PK2 与 ST17 港湾 200")
    expect_note(c, out, "减速区落在主桥", {"方向": "上行", "目标": "X5"}, "上行 X5 减速区在主桥")
    expect_warn(c, out, "缺少坡口实体", {"目标": "PK1"}, "PK1 缺坡口实体")
    expect_note(c, out, "车位未邻接东人行道", {"目标": "PK2"}, "PK2 与东人行道不邻接")
    expect_note(c, out, "与现行布局一致", {"目标": "对岸斑马线"}, "对岸斑马线条数")
    has(c, out, "PK2 与桥东侧人行道不共享边界，间隙 600 cm", "PK2 间隙 600")
    no_error(c, out, "输入字段不一致", "两份输入一致")
    has(c, out, "未变", "输入运行前后未变")


@scenario("S02 最小独立对照")
def s02(c):
    fixture(c)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, err.strip(), "", "标准错误为空")
    eq(c, n_errors(out), 0, "ERROR 项数")
    has(c, out, "入口 [250, -1400]（里程 1550 cm），出口 [250, -1650]（里程 1800 cm），穿越长度 250 cm",
        "上行 X4 穿越")
    has(c, out, "入口 [250, -5100]（里程 5250 cm），出口 [250, -5350]（里程 5500 cm），穿越长度 250 cm",
        "上行 X5 穿越")
    has(c, out, "入口 [550, -5350]（里程 2900 cm），出口 [550, -5100]（里程 3150 cm），穿越长度 250 cm",
        "下行 X5 穿越")
    has(c, out, "入口 [550, -1650]（里程 6600 cm），出口 [550, -1400]（里程 6850 cm），穿越长度 250 cm",
        "下行 X4 穿越")
    has(c, out, "起点 [250, -1100]（里程 1250 cm），途经分区 北引道 300 cm", "上行 X4 减速区")
    has(c, out, "起点 [250, -4800]（里程 4950 cm），途经分区 主桥 200 cm、南引道 100 cm",
        "上行 X5 减速区")
    has(c, out, "起点 [550, -1950]（里程 6300 cm），途经分区 北引道 300 cm", "下行 X4 减速区")
    has(c, out, "起点 [550, -5650]（里程 2600 cm），途经分区 南引道 300 cm", "下行 X5 减速区")
    has(c, out, "穿越合计 4 次", "穿越合计")
    expect_note(c, out, "与 X4 的关系", {"目标": "PK1"}, "PK1 与 X4")
    has(c, out, "角点（只共享一个点）", "角点形态")
    expect_note(c, out, "与桥外框的关系", {"目标": "PK1"}, "PK1 与桥外框")
    has(c, out, "共边（共享边界线段）", "共边形态")
    expect_note(c, out, "减速区跨分区边界", {"方向": "上行", "目标": "X5"}, "上行 X5 跨分区")
    expect_note(c, out, "减速区落在主桥", {"方向": "上行", "目标": "X5"}, "上行 X5 落在主桥")
    has(c, out, "减速区在主桥内 200 cm", "主桥内 200 cm")
    expect_warn(c, out, "缺少坡口实体", {"目标": "PK1"}, "PK1 缺坡口实体")
    expect_note(c, out, "坡口不适用", {"目标": "PK2"}, "PK2 坡口不适用")
    expect_note(c, out, "车位未邻接东人行道", {"目标": "PK2"}, "PK2 不邻接")
    has(c, out, "PK2 与桥东侧人行道不共享边界，间隙 440 cm", "PK2 间隙 440")
    expect_warn(c, out, "水平净距与文档不一致",
                {"目标": "PK1", "字段": "crossBays.PK1 × stops.bay"}, "PK1 港湾净距 160")
    expect_warn(c, out, "水平净距与文档不一致",
                {"目标": "PK2", "字段": "crossBays.PK2 × far.stops.bay"}, "PK2 港湾净距 180")
    expect_note(c, out, "ST17 不加入 L3", {"目标": "ST17"}, "ST17 不加入 L3")
    expect_note(c, out, "ST17 属对岸线", {"目标": "ST17"}, "ST17 在对岸线次序")
    expect_note(c, out, "与现行裁定一致",
                {"目标": "ST17", "字段": "far.stops.ST17 × ST10"}, "ST17 平移 4700")
    expect_note(c, out, "与现行裁定一致",
                {"目标": "ST17", "字段": "far.stops.ST10.cx × ST17.cx"}, "站距 ST10 到 ST17")
    expect_note(c, out, "与现行裁定一致",
                {"目标": "ST17", "字段": "far.stops.ST15.cx × ST17.cx"}, "站距 ST17 到 ST15")
    expect_note(c, out, "各容一辆", {"目标": "PK1"}, "PK1 各容一辆")
    expect_note(c, out, "各容一辆", {"目标": "PK2"}, "PK2 各容一辆")
    expect_note(c, out, "完整落在港湾带", {"目标": "PK2"}, "PK2 落在港湾带")
    expect_note(c, out, "站表几何一致",
                {"目标": "ST17", "字段": "farChecks.stopRows.plat"}, "ST17 站表中心点")
    expect_note(c, out, "容量一致", {"目标": "ST4"}, "ST4 容量一致")
    expect_note(c, out, "树到桥的最小净距", {"目标": "树"}, "树到桥净距")
    has(c, out, "200 cm（trees[1] [1100, -1500]）", "树净距 200")
    no_error(c, out, "输入字段不一致", "两份输入一致")


@scenario("S03 仅排版变化")
def s03(c):
    a = minimal()
    b = minimal()
    c.write(REL_A, a, indent=2)
    c.write(REL_B, b, indent=None, sort_keys=True, separators=(",", ":"))
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    no_error(c, out, "输入字段不一致", "排版不影响比较")
    has(c, out, "入口 [250, -1400]（里程 1550 cm）", "上行 X4 入口不变")
    has(c, out, "穿越合计 4 次", "穿越合计")


def mut_unrelated(ds):
    ds["shops"] = [{"id": "SH1", "name": "桥头小卖部", "x": 100, "y": -3000}]
    ds["props"] = [{"id": "PR1", "kind": "bench", "x": 200, "y": -3200}]
    ds["version"] = 3
    ds["updatedAt"] = "2026-12-26"
    ds["meta"]["mapName"] = "江安"


@scenario("S04 无关字段变化")
def s04(c):
    fixture(c, mut_unrelated, both=False, which="B")
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    no_error(c, out, "输入字段不一致", "无关字段不参与比较")
    has(c, out, "不对整份 JSON 求相等", "比较范围说明")
    has(c, out, "入口 [250, -1400]（里程 1550 cm）", "上行 X4 入口不变")


def mut_reorder(ds):
    ds["crossCrossings"].reverse()
    ds["crossBays"].reverse()
    ds["far"]["stops"].reverse()
    ds["far"]["bands"].reverse()
    ds["bands"].reverse()
    ds["trees"].reverse()


@scenario("S05 编号重排")
def s05(c):
    fixture(c, mut_reorder)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    no_error(c, out, "输入字段不一致", "数组重排不报错")
    has(c, out, "入口 [250, -1400]（里程 1550 cm）", "上行 X4 入口不变")
    has(c, out, "入口 [550, -5350]（里程 2900 cm）", "下行 X5 入口不变")
    has(c, out, "200 cm（trees[0] [1100, -1500]）", "树按内容定位而非下标")
    expect_note(c, out, "与现行裁定一致",
                {"目标": "ST17", "字段": "far.stops.ST17 × ST10"}, "ST17 平移仍核")


def mut_shared(ds):
    find_crossing(ds, "X5")["y1"] = -5000


@scenario("S06 共享边界与角点形态")
def s06(c):
    fixture(c, mut_shared)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    expect_note(c, out, "与主桥共享边界", {"目标": "X5"}, "X5 与主桥共边")
    has(c, out, "共享 y = -5000，线段 x 0…900，长 900 cm", "共享边界文本")
    has(c, out, "江面 y -5000…-2000，重叠形态 触边", "X5 与江面只触边")
    expect_note(c, out, "与主桥分离", {"目标": "X4"}, "X4 与主桥分离")
    expect_note(c, out, "与 X4 的关系", {"目标": "PK1"}, "PK1 与 X4")
    has(c, out, "角点（只共享一个点）", "角点形态")
    has(c, out, "入口 [250, -5000]（里程 5150 cm），出口 [250, -5350]（里程 5500 cm），穿越长度 350 cm",
        "上行 X5 穿越")
    has(c, out, "起点 [250, -4700]（里程 4850 cm），途经分区 主桥 300 cm", "上行 X5 减速区")
    expect_note(c, out, "减速区落在主桥", {"方向": "上行", "目标": "X5"}, "上行 X5 落在主桥")
    has(c, out, "减速区在主桥内 300 cm", "主桥内 300 cm")
    has(c, out, "入口 [550, -5350]（里程 2900 cm），出口 [550, -5000]（里程 3250 cm），穿越长度 350 cm",
        "下行 X5 穿越")
    has(c, out, "起点 [550, -5650]（里程 2600 cm），途经分区 南引道 300 cm", "下行 X5 减速区")
    hasnt(c, out, "减速区跨分区边界", "本例无跨分区区间")
    has(c, out, "不相交（纵向净距 1090 cm）", "PK2 与 X5 净距")


def mut_split_in_crossing(ds):
    ds["crossLine"]["up"] = [[900, -500], [250, -500], [250, -1500],
                             [250, -6500], [-900, -6500]]


@scenario("S07 斑马线内共线拆点")
def s07(c):
    fixture(c, mut_split_in_crossing)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    has(c, out, "上行（南行）：5 个点，4 段，轴向总长 7800 cm", "拆点后段数")
    no_error(c, out, "重复穿越", "共线拆点不判重复")
    has(c, out, "入口 [250, -1400]（里程 1550 cm），出口 [250, -1650]（里程 1800 cm），穿越长度 250 cm",
        "上行 X4 仍为一次穿越")
    has(c, out, "起点 [250, -1100]（里程 1250 cm），途经分区 北引道 300 cm", "上行 X4 减速区")
    has(c, out, "入口 [250, -5100]（里程 5250 cm）", "上行 X5 入口不变")
    has(c, out, "穿越合计 4 次", "穿越合计")


def mut_split_in_slow(ds):
    ds["crossLine"]["up"] = [[900, -500], [250, -500], [250, -1100],
                             [250, -1250], [250, -6500], [-900, -6500]]


@scenario("S08 减速区共线拆点")
def s08(c):
    fixture(c, mut_split_in_slow)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    has(c, out, "上行（南行）：6 个点，5 段，轴向总长 7800 cm", "拆点后段数")
    has(c, out, "入口 [250, -1400]（里程 1550 cm），出口 [250, -1650]（里程 1800 cm），穿越长度 250 cm",
        "上行 X4 穿越")
    has(c, out, "起点 [250, -1100]（里程 1250 cm），途经分区 北引道 300 cm", "减速区起点落在拆点上")
    has(c, out, "长度 300 cm", "减速区长度仍为 300")
    no_diag(c, out, "说明", "减速区跨分区边界", {"方向": "上行", "目标": "X4"},
            "X4 减速区不跨分区")
    no_error(c, out, "穿越长度不符", "穿越长度不受拆点影响")


def mut_x4_south(ds):
    x4 = find_crossing(ds, "X4")
    x4["y0"] = -1750
    x4["y1"] = -1500


@scenario("S09 减速区跨分区边界")
def s09(c):
    fixture(c, mut_x4_south)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    has(c, out, "入口 [550, -1750]（里程 6500 cm），出口 [550, -1500]（里程 6750 cm），穿越长度 250 cm",
        "下行 X4 穿越")
    has(c, out, "起点 [550, -2050]（里程 6200 cm），途经分区 主桥 50 cm、北引道 250 cm",
        "下行 X4 减速区跨分区")
    expect_note(c, out, "减速区跨分区边界", {"方向": "下行", "目标": "X4"}, "跨分区说明")
    expect_note(c, out, "减速区落在主桥", {"方向": "下行", "目标": "X4"}, "落在主桥 50 cm")
    has(c, out, "减速区在主桥内 50 cm", "主桥内 50 cm")
    has(c, out, "入口 [250, -1500]（里程 1650 cm），出口 [250, -1750]（里程 1900 cm），穿越长度 250 cm",
        "上行 X4 穿越")
    has(c, out, "起点 [250, -1200]（里程 1350 cm），途经分区 北引道 300 cm", "上行 X4 减速区")
    expect_note(c, out, "与 X4 的关系", {"目标": "PK1"}, "PK1 与 X4")
    has(c, out, "不相交（纵向净距 100 cm）", "PK1 与 X4 净距 100")


def mut_slow_turn(ds):
    ds["crossLine"]["up"] = [[900, -500], [250, -500], [250, -1150],
                             [400, -1150], [400, -1250], [250, -1250],
                             [250, -6500], [-900, -6500]]


@scenario("S10 减速区回溯跨转折")
def s10(c):
    fixture(c, mut_slow_turn)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    has(c, out, "上行（南行）：8 个点，7 段，轴向总长 8100 cm", "折线段数与总长")
    has(c, out, "入口 [250, -1400]（里程 1850 cm），出口 [250, -1650]（里程 2100 cm），穿越长度 250 cm",
        "上行 X4 穿越")
    has(c, out, "起点 [400, -1250]（里程 1550 cm），途经分区 北引道 300 cm",
        "减速区起点落在转折段")
    expect_note(c, out, "减速区几何", {"方向": "上行", "目标": "X4"}, "减速区几何说明")
    no_diag(c, out, "说明", "减速区跨分区边界", {"方向": "上行", "目标": "X4"},
            "X4 减速区不跨分区")
    has(c, out, "入口 [250, -5100]（里程 5550 cm），出口 [250, -5350]（里程 5800 cm），穿越长度 250 cm",
        "上行 X5 穿越")
    has(c, out, "起点 [250, -4800]（里程 5250 cm），途经分区 主桥 200 cm、南引道 100 cm",
        "上行 X5 减速区")
    has(c, out, "入口 [550, -5350]（里程 2900 cm）", "下行 X5 入口不变")
    has(c, out, "穿越合计 4 次", "穿越合计")


def mut_slow_truncated(ds):
    ds["crossLine"]["up"] = [[250, -1200], [250, -6500], [-900, -6500]]


@scenario("S11 减速区被路线起点截断")
def s11(c):
    fixture(c, mut_slow_truncated)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    has(c, out, "上行（南行）：3 个点，2 段，轴向总长 6450 cm", "折线段数与总长")
    expect_warn(c, out, "减速区被路线起点截断", {"方向": "上行", "目标": "X4"}, "截断为 WARN")
    has(c, out, "路线起点只提供 200 cm", "截断文本")
    has(c, out, "入口 [250, -1400]（里程 200 cm），出口 [250, -1650]（里程 450 cm），穿越长度 250 cm",
        "上行 X4 穿越")
    has(c, out, "起点 [250, -1200]（里程 0 cm），途经分区 北引道 200 cm", "上行 X4 减速区")
    has(c, out, "入口 [250, -5100]（里程 3900 cm），出口 [250, -5350]（里程 4150 cm），穿越长度 250 cm",
        "上行 X5 穿越")
    has(c, out, "起点 [250, -4800]（里程 3600 cm），途经分区 主桥 200 cm、南引道 100 cm",
        "上行 X5 减速区")
    has(c, out, "穿越合计 4 次", "穿越合计")


# ---- 正例结束 ----


# ------------------------------------------------------------------ 反例

def mut_touch_west(ds):
    find_crossing(ds, "X4")["x1"] = 120


@scenario("S12 两份同错：X4 只到西人行道内缘")
def s12(c):
    fixture(c, mut_touch_west)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    eq(c, err.strip(), "", "标准错误为空")
    expect_error(c, out, "斑马线只触边",
                 {"目标": "X4", "字段": "crossCrossings.X4 × 南行车道"}, "南行车道只触边")
    expect_error(c, out, "斑马线漏跨",
                 {"目标": "X4", "字段": "crossCrossings.X4 × 北行车道"}, "北行车道漏跨")
    expect_error(c, out, "斑马线漏跨",
                 {"目标": "X4", "字段": "crossCrossings.X4 × 东人行道"}, "东人行道漏跨")
    expect_error(c, out, "漏穿", {"方向": "上行", "目标": "X4", "字段": "crossLine.up"}, "上行漏穿")
    expect_error(c, out, "漏穿", {"方向": "下行", "目标": "X4", "字段": "crossLine.down"}, "下行漏穿")
    has(c, out, "只在 x = 120 触边，未横跨", "触边文本")
    eq(c, len(errors_for(out, REL_A)), 5, "原图 ERROR 项数")
    eq(c, len(errors_for(out, REL_B)), 5, "完整版 ERROR 项数")
    eq(c, n_errors(out), 10, "ERROR 合计")
    has(c, out, "穿越合计 2 次", "只剩 X5 两次穿越")


def mut_bay_shift(ds):
    find_bay(ds, "PK1")["x1"] = 1500


@scenario("S13 单份偏移：仅完整版 PK1 东缘不同")
def s13(c):
    fixture(c, mut_bay_shift, both=False, which="B")
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    eq(c, err.strip(), "", "标准错误为空")
    expect_error(c, out, "输入字段不一致",
                 {"文件": REL_B, "字段": "crossBays[0].x1"}, "跨文件差异定位到字段")
    has(c, out, "期望: 1440", "期望为原图值")
    has(c, out, "实际: 1500", "实际为完整版值")
    eq(c, n_errors(out), 1, "ERROR 项数")
    eq(c, len(errors_for(out, REL_A)), 0, "原图无 ERROR")


def mut_dup_bay(ds):
    ds["crossBays"].append(dict(find_bay(ds, "PK1")))


@scenario("S14 重复编号：crossBays 出现两个 PK1")
def s14(c):
    fixture(c, mut_dup_bay)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "编号重复", {"目标": "PK1", "字段": "crossBays[2].id"}, "元素级重复")
    expect_error(c, out, "编号重复", {"目标": "PK1", "字段": "crossBays.id"}, "列表级重复")
    has(c, out, "出现 2 次", "重复次数")
    eq(c, n_errors(out), 4, "ERROR 项数")
    expect_note(c, out, "各容一辆", {"目标": "PK1"}, "首个 PK1 仍参与推算")


def mut_drop_x5(ds):
    ds["crossCrossings"] = [it for it in ds["crossCrossings"] if it["id"] != "X5"]


@scenario("S15 缺号：crossCrossings 缺少 X5")
def s15(c):
    fixture(c, mut_drop_x5)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "编号缺失", {"目标": "X5", "字段": "crossCrossings"}, "X5 缺号")
    eq(c, n_errors(out), 2, "ERROR 项数")
    has(c, out, "穿越合计 2 次", "只剩 X4 两次穿越")
    expect_note(c, out, "各容一辆", {"目标": "PK1"}, "车位仍核")


def mut_bad_id(ds):
    ds["crossCrossings"][0]["id"] = 4


@scenario("S16 编号非法：X4 的 id 为数字")
def s16(c):
    fixture(c, mut_bad_id)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "编号非法",
                 {"目标": "编号列表", "字段": "crossCrossings[0].id"}, "编号非法")
    expect_error(c, out, "编号缺失", {"目标": "X4", "字段": "crossCrossings"}, "X4 缺号")
    eq(c, n_errors(out), 4, "ERROR 项数")


def mut_touch_east(ds):
    find_crossing(ds, "X4")["x1"] = 780


@scenario("S17 仅触边：X4 东缘只到东人行道内缘")
def s17(c):
    fixture(c, mut_touch_east)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    eq(c, n_errors(out), 2, "ERROR 项数")
    expect_error(c, out, "斑马线只触边",
                 {"目标": "X4", "字段": "crossCrossings.X4 × 东人行道"}, "东人行道只触边")
    has(c, out, "只在 x = 780 触边，未横跨", "触边文本")
    no_error(c, out, "斑马线漏跨", "无漏跨")
    no_error(c, out, "漏穿", "无漏穿")
    has(c, out, "穿越合计 4 次", "穿越仍为四次")


def mut_partial(ds):
    x4 = find_crossing(ds, "X4")
    x4["x0"] = 130
    x4["x1"] = 880


@scenario("S18 漏跨：X4 两侧各缩进")
def s18(c):
    fixture(c, mut_partial)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    eq(c, n_errors(out), 6, "ERROR 项数")
    expect_error(c, out, "斑马线漏跨",
                 {"目标": "X4", "字段": "crossCrossings.X4 × 西人行道"}, "西人行道无重叠")
    expect_error(c, out, "斑马线漏跨",
                 {"目标": "X4", "字段": "crossCrossings.X4 × 南行车道"}, "南行车道部分覆盖")
    expect_error(c, out, "斑马线漏跨",
                 {"目标": "X4", "字段": "crossCrossings.X4 × 东人行道"}, "东人行道部分覆盖")
    has(c, out, "与该带无重叠", "无重叠文本")
    has(c, out, "只覆盖 x 130…500（部分覆盖）", "南行部分覆盖文本")
    has(c, out, "只覆盖 x 780…880（部分覆盖）", "东人行道部分覆盖文本")
    expect_note(c, out, "完整横跨",
                {"目标": "X4", "字段": "crossCrossings.X4 × 北行车道"}, "北行车道仍完整")


def mut_double_cross(ds):
    ds["crossLine"]["up"] = [[900, -500], [250, -500], [250, -1500],
                             [700, -1500], [700, -1300], [250, -1300],
                             [250, -6500], [-900, -6500]]


@scenario("S19 重复穿越：上行在 X4 内绕行两次")
def s19(c):
    fixture(c, mut_double_cross)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "重复穿越",
                 {"方向": "上行", "目标": "X4", "字段": "crossLine.up"}, "上行 X4 重复穿越")
    expect_error(c, out, "穿越含转折",
                 {"方向": "上行", "目标": "X4", "字段": "crossLine.up"}, "上行 X4 含转折")
    has(c, out, "穿过 2 次：里程 1550…2200、2850…3100", "两次穿越里程")
    has(c, out, "里程 1550…2200 同时含纵向与横向片段", "转折文本")
    eq(c, n_errors(out), 4, "ERROR 项数")
    has(c, out, "穿越合计 5 次", "穿越合计 5")
    no_error(c, out, "错车道", "车道未错")


def mut_wrong_lane(ds):
    ds["crossLine"]["up"] = [[900, -500], [550, -500], [550, -6500],
                             [-900, -6500]]


@scenario("S20 错车道：上行改走北行车道")
def s20(c):
    fixture(c, mut_wrong_lane)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "错车道",
                 {"方向": "上行", "目标": "X4", "字段": "crossLine.up"}, "上行 X4 错车道")
    expect_error(c, out, "错车道",
                 {"方向": "上行", "目标": "X5", "字段": "crossLine.up"}, "上行 X5 错车道")
    has(c, out, "入口 x = 550 落在南行车道", "期望车道文本")
    eq(c, n_errors(out), 4, "ERROR 项数")
    no_diag(c, out, "ERROR", "错车道", {"方向": "下行"}, "下行无错车道")


def mut_bay_into_station(ds):
    find_bay(ds, "PK1")["x1"] = 1700


@scenario("S21 车位侵入站台与港湾")
def s21(c):
    fixture(c, mut_bay_into_station)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "车位侵入站台",
                 {"目标": "PK1", "字段": "crossBays.PK1 × stops.plat"}, "侵入站台")
    expect_error(c, out, "车位侵入港湾",
                 {"目标": "PK1", "字段": "crossBays.PK1 × stops.bay"}, "侵入港湾")
    eq(c, n_errors(out), 4, "ERROR 项数")
    no_error(c, out, "车位侵入桥区", "未侵入桥区")


def mut_bay_out_of_band(ds):
    find_bay(ds, "PK1")["y1"] = -1000


@scenario("S22 车位越出港湾带")
def s22(c):
    fixture(c, mut_bay_out_of_band)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "车位越出港湾带",
                 {"目标": "PK1", "字段": "crossBays.PK1.y0/y1"}, "越出港湾带")
    has(c, out, "车位 y -1400…-1000；候选港湾带 -1400…-1140", "越界文本")
    eq(c, n_errors(out), 2, "ERROR 项数")
    expect_note(c, out, "完整落在港湾带", {"目标": "PK2"}, "PK2 仍在港湾带")


def mut_bay_too_small(ds):
    find_bay(ds, "PK1")["x1"] = 1000


@scenario("S23 车位容不下车")
def s23(c):
    fixture(c, mut_bay_too_small)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "车位容不下车",
                 {"目标": "PK1", "字段": "crossBays.PK1 尺寸"}, "容不下车")
    has(c, out, "纵向 0 辆、横向 1 辆", "容量文本")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_bay_into_walk(ds):
    find_bay(ds, "PK1")["x0"] = 850


@scenario("S24 车位侵入桥区与东人行道")
def s24(c):
    fixture(c, mut_bay_into_walk)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "车位侵入桥区",
                 {"目标": "PK1", "字段": "crossBays.PK1 × 桥外框"}, "侵入桥区")
    expect_error(c, out, "车位侵入人行道",
                 {"目标": "PK1", "字段": "crossBays.PK1 × 东人行道"}, "车位段侵入东人行道")
    expect_error(c, out, "车位侵入人行道",
                 {"目标": "PK1", "字段": "crossBays.PK1 × bridge.walkE"}, "坡口段侵入东人行道")
    eq(c, n_errors(out), 6, "ERROR 项数")


def mut_bay_into_crossing(ds):
    bay = find_bay(ds, "PK1")
    bay["x0"] = 850
    bay["y0"] = -1600


@scenario("S25 车位侵入斑马线")
def s25(c):
    fixture(c, mut_bay_into_crossing)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "车位侵入斑马线",
                 {"目标": "PK1", "字段": "crossBays.PK1 × X4"}, "侵入 X4")
    expect_error(c, out, "车位侵入桥区", {"目标": "PK1"}, "侵入桥区")
    expect_error(c, out, "车位越出港湾带", {"目标": "PK1"}, "越出港湾带")
    expect_error(c, out, "树落在车位内", {"目标": "PK1", "字段": "trees[1]"}, "车位扩大后树落入其中")
    eq(c, n_errors(out), 12, "ERROR 项数")
    eq(c, len(errors_for(out, REL_A)), 6, "原图 ERROR 项数")


def mut_wrong_container(ds):
    st17 = find_far_stop(ds, "ST17")
    ds["far"]["stops"] = [it for it in ds["far"]["stops"] if it["id"] != "ST17"]
    ds["stops"].append(st17)


@scenario("S26 错误容器：ST17 被放进 stops")
def s26(c):
    fixture(c, mut_wrong_container)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "站点容器错误", {"目标": "ST17", "字段": "stops"}, "容器错误")
    has(c, out, "期望: far.stops", "期望容器")
    eq(c, n_errors(out), 2, "ERROR 项数")
    expect_note(c, out, "ST17 属对岸线", {"目标": "ST17"}, "对岸线次序仍核")


def mut_st17_in_l3(ds):
    ds["crossLine"]["stops"].append("ST17")


@scenario("S27 ST17 加入 L3")
def s27(c):
    fixture(c, mut_st17_in_l3)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "跨江线误含站点",
                 {"目标": "ST17", "字段": "crossLine.stops"}, "L3 误含 ST17")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_cap_mismatch(ds):
    find_row(ds["farChecks"]["stopRows"], "ST17")["cap"] = "候车 9 人"


@scenario("S28 容量不一致：站表容量与站点记录不同")
def s28(c):
    fixture(c, mut_cap_mismatch)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "容量不一致",
                 {"目标": "ST17", "字段": "farChecks.stopRows.cap"}, "容量不一致")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_row_geometry(ds):
    row = find_row(ds["farChecks"]["stopRows"], "ST17")
    row["bay"][0] = row["bay"][0] + 10
    row["plat"][1] = row["plat"][1] + 5


@scenario("S29 站表几何不一致：矩形与中心点都被改动")
def s29(c):
    fixture(c, mut_row_geometry)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "站表几何不一致",
                 {"目标": "ST17", "字段": "farChecks.stopRows.bay"}, "港湾矩形不一致")
    expect_error(c, out, "站表几何不一致",
                 {"目标": "ST17", "字段": "farChecks.stopRows.plat"}, "站台中心点不一致")
    eq(c, n_errors(out), 4, "ERROR 项数")
    expect_note(c, out, "站表几何一致",
                {"目标": "ST17", "字段": "farChecks.stopRows.cross"}, "斑马线仍一致")


def mut_station_missing(ds):
    del find_near_stop(ds, "ST4")["ret"]


@scenario("S30 站点字段缺失：ST4 缺少返程下车点")
def s30(c):
    fixture(c, mut_station_missing)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "输入字段缺失", {"目标": "ST4", "字段": "stops.ret"}, "ST4 缺 ret")
    expect_note(c, out, "派生结果受阻",
                {"目标": "PK1", "字段": "crossBays.PK1 × ST4"}, "PK1 与 ST4 净距未核")
    eq(c, n_errors(out), 2, "ERROR 项数")
    expect_warn(c, out, "水平净距与文档不一致",
                {"目标": "PK2", "字段": "crossBays.PK2 × far.stops.bay"}, "PK2 净距仍核")


def mut_row_dup(ds):
    rows = ds["checks"]["stopRows"]
    rows.append(dict(rows[0]))


@scenario("S31 站表编号重复：checks.stopRows 出现两个 ST4")
def s31(c):
    fixture(c, mut_row_dup)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "编号重复", {"目标": "ST4", "字段": "checks.stopRows.id"}, "站表编号重复")
    eq(c, n_errors(out), 2, "ERROR 项数")


# ---- 反例第一批结束 ----


def mut_row_type(ds):
    find_row(ds["checks"]["stopRows"], "ST4")["bay"] = "x"


@scenario("S32 站表字段类型错误：bay 不是数组")
def s32(c):
    fixture(c, mut_row_type)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "字段类型错误",
                 {"目标": "ST4", "字段": "checks.stopRows.bay"}, "站表 bay 类型错误")
    has(c, out, "期望: 四项数值数组或两项中心点", "期望形态")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_bool(ds):
    ds["bridge"]["x0"] = True


@scenario("S33 布尔：bridge.x0 为 true")
def s33(c):
    fixture(c, mut_bool)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    eq(c, err.strip(), "", "标准错误为空")
    expect_error(c, out, "字段类型错误", {"目标": "BR1", "字段": "bridge.x0"}, "布尔被拒绝")
    has(c, out, "实际: true", "实际值")
    expect_note(c, out, "派生结果受阻", {"目标": "斑马线", "字段": "crossCrossings"}, "斑马线覆盖未核")
    expect_note(c, out, "派生结果受阻", {"目标": "坡口", "字段": "bridge.walkE"}, "坡口未核")
    expect_note(c, out, "各容一辆", {"目标": "PK1"}, "车位仍核")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_null(ds):
    find_bay(ds, "PK1")["x1"] = None


@scenario("S34 null：crossBays.PK1.x1 为 null")
def s34(c):
    fixture(c, mut_null)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "字段类型错误",
                 {"目标": "PK1", "字段": "crossBays.PK1.x1"}, "null 被拒绝")
    has(c, out, "实际: null", "实际值")
    eq(c, n_errors(out), 2, "ERROR 项数")
    expect_note(c, out, "各容一辆", {"目标": "PK2"}, "PK2 仍核")
    expect_note(c, out, "完整落在港湾带", {"目标": "PK2"}, "PK2 港湾带仍核")


def mut_huge(ds):
    ds["crossLine"]["up"][1] = [10 ** 400, -500]


@scenario("S35 极端数值：折线坐标为超大整数")
def s35(c):
    fixture(c, mut_huge)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    eq(c, err.strip(), "", "标准错误为空")
    expect_error(c, out, "坐标非法",
                 {"方向": "上行", "目标": "L3", "字段": "crossLine.up[1]"}, "超大整数被拒绝")
    expect_note(c, out, "派生结果受阻",
                {"方向": "上行", "目标": "L3", "字段": "crossLine.up"}, "上行未核")
    has(c, out, "穿越合计 2 次", "下行仍完成裁切")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_huge_bay(ds):
    find_bay(ds, "PK1")["x1"] = 1e308


@scenario("S36 极端数值：车位东缘为 1e308")
def s36(c):
    fixture(c, mut_huge_bay)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    eq(c, err.strip(), "", "标准错误为空")
    expect_error(c, out, "车位侵入港湾",
                 {"目标": "PK1", "字段": "crossBays.PK1 × stops.bay"}, "侵入港湾")
    expect_error(c, out, "车位侵入站台",
                 {"目标": "PK1", "字段": "crossBays.PK1 × stops.plat"}, "侵入站台")
    eq(c, n_errors(out), 4, "ERROR 项数")


@scenario("S37 坏 JSON：完整版无法解析")
def s37(c):
    c.write(REL_A, minimal())
    c.write_raw(REL_B, '{"bridge": {"id": "BR1",')
    code, out, err = c.run()
    eq(c, code, 2, "退出码")
    expect_error(c, out, "JSON 解析失败",
                 {"文件": REL_B, "目标": "整份输入", "字段": "<root>"}, "解析失败")
    has(c, out, "另一份输入继续检查", "另一份继续")
    expect_note(c, out, "完整横跨", {"文件": REL_A, "目标": "X4"}, "原图仍被检查")
    eq(c, len(errors_for(out, REL_A)), 0, "原图无 ERROR")
    has(c, out, "跨文件比较未执行", "比较未执行")


@scenario("S38 缺文件：完整版不存在")
def s38(c):
    c.write(REL_A, minimal())
    code, out, err = c.run()
    eq(c, code, 2, "退出码")
    expect_error(c, out, "读取失败",
                 {"文件": REL_B, "目标": "整份输入", "字段": "<root>"}, "读取失败")
    has(c, out, "实际: （文件不存在）", "不存在文本")
    expect_note(c, out, "完整横跨", {"文件": REL_A, "目标": "X4"}, "原图仍被检查")
    has(c, out, "文件不存在", "运行后 SHA 提示")
    has(c, out, "跨文件比较未执行", "比较未执行")


@scenario("S39 混合错误：缺文件加数据错误")
def s39(c):
    a = minimal()
    mut_touch_east(a)
    c.write(REL_A, a)
    code, out, err = c.run()
    eq(c, code, 2, "混合错误取 2")
    expect_error(c, out, "读取失败", {"文件": REL_B}, "读取失败")
    expect_error(c, out, "斑马线只触边", {"文件": REL_A, "目标": "X4"}, "数据错误仍报")
    eq(c, n_errors(out), 2, "ERROR 项数")
    has(c, out, "结论：存在读取或解析失败", "结论行")


@scenario("S40 参数错误：未知选项与不存在的根目录")
def s40(c):
    fixture(c)
    code, out, err = c.run(extra=["--bogus"])
    eq(c, code, 2, "未知选项退出码")
    has(c, err, "unrecognized arguments", "argparse 报错")
    hasnt(c, err, "Traceback", "无回溯")
    code2, out2, err2 = c.run(extra=["--root", str(c.tmp / "nope")])
    eq(c, code2, 2, "根目录不存在退出码")
    expect_error(c, out2, "读取失败", {"文件": REL_A}, "原图读取失败")
    expect_error(c, out2, "读取失败", {"文件": REL_B}, "完整版读取失败")
    eq(c, n_errors(out2), 2, "ERROR 项数")


@scenario("S41 根节点是数组")
def s41(c):
    c.write(REL_A, [1, 2, 3])
    c.write(REL_B, minimal())
    code, out, err = c.run()
    eq(c, code, 1, "合法 JSON 的结构错误取 1")
    expect_error(c, out, "输入结构",
                 {"文件": REL_A, "目标": "整份输入", "字段": "<root>"}, "根节点不是对象")
    has(c, out, "整份输入不是 JSON 对象，本轮全部未核", "提示文本")
    expect_note(c, out, "完整横跨", {"文件": REL_B, "目标": "X4"}, "完整版仍被检查")
    has(c, out, "跨文件比较未执行", "比较未执行")


def mut_no_bridge(ds):
    del ds["bridge"]
    find_bay(ds, "PK1")["y1"] = -1000


@scenario("S42 桥对象缺失不遮蔽车位错误")
def s42(c):
    fixture(c, mut_no_bridge)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "输入字段缺失", {"目标": "BR1", "字段": "bridge"}, "桥对象缺失")
    expect_error(c, out, "车位越出港湾带", {"目标": "PK1"}, "车位错误仍报")
    expect_note(c, out, "派生结果受阻", {"目标": "斑马线", "字段": "crossCrossings"}, "斑马线未核")
    expect_warn(c, out, "水平净距与文档不一致",
                {"目标": "PK2", "字段": "crossBays.PK2 × far.stops.bay"}, "PK2 净距仍核")
    expect_note(c, out, "ST17 不加入 L3", {"目标": "ST17"}, "站点仍核")
    eq(c, n_errors(out), 4, "ERROR 项数")


def mut_x4_into_main(ds):
    x4 = find_crossing(ds, "X4")
    x4["y0"] = -2100
    x4["y1"] = -1850


@scenario("S43 斑马线侵入主桥")
def s43(c):
    fixture(c, mut_x4_into_main)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "斑马线侵入主桥", {"目标": "X4"}, "侵入主桥")
    expect_error(c, out, "斑马线跨分区", {"目标": "X4"}, "跨分区")
    expect_error(c, out, "斑马线不在所属引道", {"目标": "X4"}, "不在所属引道")
    eq(c, n_errors(out), 6, "ERROR 项数")
    no_error(c, out, "漏穿", "无漏穿")
    no_error(c, out, "重复穿越", "无重复穿越")
    has(c, out, "入口 [250, -1850]（里程 2000 cm），出口 [250, -2100]（里程 2250 cm），穿越长度 250 cm",
        "跨分区穿越仍合并为一次")
    has(c, out, "起点 [250, -1550]（里程 1700 cm），途经分区 北引道 300 cm", "上行 X4 减速区")


def mut_empty_crossings(ds):
    ds["crossCrossings"] = []


@scenario("S44 斑马线列表非法：crossCrossings 为空数组")
def s44(c):
    fixture(c, mut_empty_crossings)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "斑马线列表非法", {"目标": "斑马线", "字段": "crossCrossings"}, "列表非法")
    expect_note(c, out, "派生结果受阻",
                {"目标": "L3", "字段": "crossLine.up/down"}, "穿越合计未核")
    expect_note(c, out, "各容一辆", {"目标": "PK1"}, "车位仍核")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_trees_inside(ds):
    ds["trees"] = [[450, -3000], [1200, -1250], [450, -1500]]


@scenario("S45 树落在桥内、车位内与斑马线内")
def s45(c):
    fixture(c, mut_trees_inside)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "树落在桥内", {"目标": "桥外框", "字段": "trees[0]"}, "树在桥内")
    expect_error(c, out, "树落在桥内", {"目标": "桥外框", "字段": "trees[2]"}, "树同时在桥内")
    expect_error(c, out, "树落在车位内", {"目标": "PK1", "字段": "trees[1]"}, "树在车位内")
    expect_error(c, out, "树落在斑马线内", {"目标": "X4", "字段": "trees[2]"}, "树在斑马线内")
    eq(c, n_errors(out), 8, "ERROR 项数")
    has(c, out, "300 cm（trees[1] [1200, -1250]）", "其余树仍参与净距")


def mut_tree_close(ds):
    ds["trees"] = [[-100, -1200]]


@scenario("S46 树净距不足：距桥 100 cm")
def s46(c):
    fixture(c, mut_tree_close)
    code, out, err = c.run()
    eq(c, code, 0, "WARN 不影响退出码")
    eq(c, n_errors(out), 0, "ERROR 项数")
    expect_warn(c, out, "与初版不一致", {"目标": "树", "字段": "trees 最小净距"}, "净距不足为 WARN")
    has(c, out, "100 cm（trees[0] [-100, -1200]）", "净距文本")


def mut_diagonal(ds):
    ds["crossLine"]["up"] = [[900, -500], [300, -700], [250, -6500],
                             [-900, -6500]]


@scenario("S47 斜段：上行含非轴向段")
def s47(c):
    fixture(c, mut_diagonal)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "斜段",
                 {"方向": "上行", "目标": "L3", "字段": "crossLine.up[0]"}, "首段斜段")
    expect_error(c, out, "斜段",
                 {"方向": "上行", "目标": "L3", "字段": "crossLine.up[1]"}, "次段斜段")
    expect_note(c, out, "派生结果受阻",
                {"方向": "上行", "目标": "L3", "字段": "crossLine.up"}, "上行未核")
    has(c, out, "穿越合计 2 次", "下行仍完成裁切")
    eq(c, n_errors(out), 4, "ERROR 项数")


def mut_degenerate(ds):
    ds["crossLine"]["up"] = [[900, -500], [250, -500], [250, -500],
                             [250, -6500], [-900, -6500]]


@scenario("S48 退化段：上行含重复点")
def s48(c):
    fixture(c, mut_degenerate)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "退化段",
                 {"方向": "上行", "目标": "L3", "字段": "crossLine.up[1]"}, "退化段被拒绝")
    eq(c, n_errors(out), 2, "ERROR 项数")
    has(c, out, "穿越合计 2 次", "下行仍完成裁切")


def mut_uturn(ds):
    ds["crossLine"]["up"] = [[900, -500], [250, -500], [250, -1500],
                             [250, -1300], [250, -6500], [-900, -6500]]


@scenario("S49 同处折返：引道段内掉头")
def s49(c):
    fixture(c, mut_uturn)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "同处折返",
                 {"方向": "上行", "目标": "L3", "字段": "crossLine.up[2]"}, "首次折返")
    expect_error(c, out, "同处折返",
                 {"方向": "上行", "目标": "L3", "字段": "crossLine.up[3]"}, "二次折返")
    has(c, out, "引道段禁止掉头", "依据文本")
    eq(c, n_errors(out), 4, "ERROR 项数")


def mut_no_down(ds):
    del ds["crossLine"]["down"]


@scenario("S50 折线字段缺失：crossLine 缺少 down")
def s50(c):
    fixture(c, mut_no_down)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "输入字段缺失",
                 {"方向": "下行", "目标": "L3", "字段": "crossLine.down"}, "down 缺失")
    expect_note(c, out, "派生结果受阻",
                {"方向": "下行", "目标": "L3", "字段": "crossLine.down"}, "下行未核")
    has(c, out, "穿越合计 2 次", "上行仍完成裁切")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_bad_span(ds):
    ds["bridge"]["x0"] = 900


@scenario("S51 区间非法：bridge.x0 不小于 x1")
def s51(c):
    fixture(c, mut_bad_span)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "区间非法", {"目标": "BR1", "字段": "bridge.x0/x1"}, "区间非法")
    has(c, out, "实际: [900, 900]", "实际值")
    expect_note(c, out, "派生结果受阻", {"目标": "斑马线", "字段": "crossCrossings"}, "斑马线未核")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_lanes_type(ds):
    ds["bridge"]["lanes"] = "x"


@scenario("S52 桥字段类型错误：bridge.lanes 为字符串")
def s52(c):
    fixture(c, mut_lanes_type)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "字段类型错误", {"目标": "BR1", "字段": "bridge.lanes"}, "lanes 类型错误")
    has(c, out, "期望: 含 south 与 north 的对象", "期望形态")
    eq(c, n_errors(out), 2, "ERROR 项数")


def mut_many(ds):
    find_crossing(ds, "X4")["x1"] = 780
    find_bay(ds, "PK1")["x1"] = 1700
    st17 = find_far_stop(ds, "ST17")
    ds["far"]["stops"] = [it for it in ds["far"]["stops"] if it["id"] != "ST17"]
    ds["stops"].append(st17)
    ds["crossLine"]["stops"].append("ST17")
    ds["trees"].append(["x", 1])
    ds["crossBays"].append(dict(find_bay(ds, "PK1")))


@scenario("S53 多错并存")
def s53(c):
    fixture(c, mut_many)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    eq(c, err.strip(), "", "标准错误为空")
    expect_error(c, out, "斑马线只触边",
                 {"目标": "X4", "字段": "crossCrossings.X4 × 东人行道"}, "只触边")
    expect_error(c, out, "车位侵入港湾",
                 {"目标": "PK1", "字段": "crossBays.PK1 × stops.bay"}, "侵入港湾")
    expect_error(c, out, "车位侵入站台",
                 {"目标": "PK1", "字段": "crossBays.PK1 × stops.plat"}, "侵入站台")
    expect_error(c, out, "站点容器错误", {"目标": "ST17", "字段": "stops"}, "容器错误")
    expect_error(c, out, "跨江线误含站点", {"目标": "ST17", "字段": "crossLine.stops"}, "误入 L3")
    expect_error(c, out, "坐标非法", {"目标": "树", "字段": "trees[2]"}, "树坐标非法")
    expect_error(c, out, "编号重复", {"目标": "PK1", "字段": "crossBays[2].id"}, "元素级重复")
    expect_error(c, out, "编号重复", {"目标": "PK1", "字段": "crossBays.id"}, "列表级重复")
    eq(c, n_errors(out), 16, "ERROR 项数")
    no_error(c, out, "输入字段不一致", "两份输入同样改动")
    eq(c, len(errors_for(out, REL_A)), 8, "原图 ERROR 项数")
    eq(c, len(errors_for(out, REL_B)), 8, "完整版 ERROR 项数")


# ---- 反例第二批结束 ----


@scenario("S54 双份同时逆行，阻断对应减速区")
def s54(c):
    for rel in (REL_A, REL_B):
        d = c.read_real(rel)
        for key in ("up", "down"):
            d["crossLine"][key].reverse()
        c.write(rel, d)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    eq(c, err.strip(), "", "无异常")
    for rel in (REL_A, REL_B):
        for direction in ("上行", "下行"):
            for cid in ("X4", "X5"):
                expect_error(c, out, "逆向穿越", {"文件": rel, "方向": direction,
                             "目标": cid}, "逆向定位")
    hasnt(c, out, "减速区：起点", "不计算逆行减速区")


@scenario("S55 两份同错空站表")
def s55(c):
    for rel in (REL_A, REL_B):
        d = c.read_real(rel)
        d["crossLine"]["stops"] = []
        c.write(rel, d)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    for rel in (REL_A, REL_B):
        expect_error(c, out, "站表非法", {"文件": rel, "字段": "crossLine.stops"}, "空站表")


@scenario("S56 重复站号和站序错误分别定位")
def s56(c):
    for rel, stops in ((REL_A, ["ST4", "ST4"]), (REL_B, ["ST4", "ST9", "ST10"])):
        d = c.read_real(rel)
        d["crossLine"]["stops"] = stops
        c.write(rel, d)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "站表非法", {"文件": REL_A, "目标": "L3"}, "重复")
    expect_error(c, out, "站序不符", {"文件": REL_B, "目标": "L3"}, "错序")


@scenario("S57 无关备注与普通矩形不影响比较、坡口或行进顺序")
def s57(c):
    c.copy_real()
    d = c.read_real(REL_B)
    d["bridge"]["note"] = "仅改说明"
    d["crossLine"]["fare"] = 42
    d["decor"] = {"x0": 1820, "x1": 1880, "y0": -1990, "y1": -1710}
    next(row for row in d["checks"]["stopRows"] if row["id"] == "ST3")["cap"] = "旁站"
    c.write(REL_B, d)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    expect_warn(c, out, "缺少坡口实体", {"文件": REL_B, "目标": "PK1"}, "非坡口矩形")
    ok(c, 0 <= out.find("下行 X5：车道") < out.find("下行 X4：车道"), "下行先过 X5")


@scenario("S58 单份站台中心偏移")
def s58(c):
    c.copy_real()
    d = c.read_real(REL_B)
    next(row for row in d["checks"]["stopRows"] if row["id"] == "ST4")["plat"][0] += 1
    c.write(REL_B, d)
    code, out, err = c.run()
    eq(c, code, 1, "退出码")
    expect_error(c, out, "输入字段不一致",
                 {"文件": REL_B, "字段": "checks.stopRows[0].plat[0]"}, "站台中心")


@scenario("S59 同向可排两辆时不判成一辆")
def s59(c):
    for rel in (REL_A, REL_B):
        d = c.read_real(rel)
        next(p for p in d["crossBays"] if p["id"] == "PK2")["x1"] = 2700
        c.write(rel, d)
    code, out, err = c.run()
    eq(c, code, 0, "退出码")
    expect_warn(c, out, "容量与文档不一致", {"目标": "PK2"}, "纵向二辆")
    has(c, out, "可容 2 辆（纵向 2、横向 1）", "容量")


@scenario("S60 X3 必须引用 ST9，不可再实例化")
def s_alias(c):
    for rel in (REL_A, REL_B):
        data = c.read_real(rel)
        if rel == REL_A:
            data["far"]["crossingAliases"]["X3"] = "ST10.cross"
        else:
            data["far"]["crossings"].append({"id": "X3", "x0": -3400, "x1": -3100,
                                             "y0": -8500, "y1": -7900})
        c.write(rel, data)
    code, out, err = c.run()
    eq(c, code, 1, "错误引用与重复实体均拒绝")
    eq(c, err, "", "无异常")
    expect_error(c, out, "共享横道错误", {"目标": "X3"}, "引用和计数")
    eq(c, out.count("共享横道错误"), 2, "两份输入分别核对")


@scenario("S61 收尾：临时目录已清理且正式输入未变")
def s60(c):
    left = sorted(p.name for p in Path(tempfile.gettempdir()).iterdir()
                  if p.name.startswith(TMP_PREFIX))
    eq(c, left, [], "本次创建的临时目录已清理")
    for rel in (REL_A, REL_B):
        eq(c, sha256_of(REPO / rel), REAL_BEFORE.get(rel), "正式输入未变")
    ok(c, CHECKER.is_file(), "检查器存在")
    ok(c, Path(__file__).is_file(), "回归脚本存在")


s60.probe = True


def main():
    for rel in (REL_A, REL_B):
        REAL_BEFORE[rel] = sha256_of(REPO / rel)
    for name, fn in SCENARIOS:
        if getattr(fn, "probe", False):
            c = Probe(name)
        else:
            c = Case(name)
        try:
            with c:
                fn(c)
        except Exception:
            STATS["failures"] += 1
            FAILURES.append("%s | 场景异常 | %s"
                            % (name, traceback.format_exc().strip().splitlines()[-1]))
    print("M14 回归：场景 %d 组，断言 %d 项，失败 %d 项"
          % (STATS["scenarios"], STATS["assertions"], STATS["failures"]))
    for line in FAILURES:
        print("  失败：%s" % line)
    if STATS["failures"]:
        print("结论：失败")
        return 1
    print("结论：全部通过")
    return 0


if __name__ == "__main__":
    sys.exit(main())
