#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M13 跨江大桥 BR1 与跨江线 L3 分段复核的回归脚本。

每个场景在自建的临时目录里写两份输入，再用真实命令运行检查器：

    python -X utf8 check_bridge_route.py --root <临时目录>

随后断言退出码与实际诊断文本，不只断言进程是否失败。临时目录在场景结束时
自动清理，脚本收尾再核对一次本脚本自己创建的目录是否全部消失。仓库中的正式
输入只读不改。

基准夹具 minimal() 使用独立的桥宽、车道、坡度、分段与端点坐标。
L3 里程与调度、BR1 限速遵守定稿约束，验证几何结果确由输入推导。
"""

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
CHECKER = HERE / "check_bridge_route.py"
REPO = HERE.parents[1]
REL_A = "ArtPreviews/MapDesign/地图摆放数据.json"
REL_B = "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json"
TMP_PREFIX = "m13-qa-%d-" % os.getpid()

STATS = {"scenarios": 0, "assertions": 0, "failures": 0}
FAILURES = []
SCENARIOS = []

DIAG_RE = re.compile(
    r"^\[(ERROR|WARN|说明)\] .+ \| 文件=.+ \| 线路=.+ \| 方向=.+ \| 目标=.+ \| 字段=.+$")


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
        shutil.rmtree(str(self.tmp))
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

    def run(self):
        proc = subprocess.run(
            [sys.executable, "-X", "utf8", str(CHECKER), "--root", str(self.tmp)],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            encoding="utf-8", errors="replace")
        return proc.returncode, proc.stdout, proc.stderr


class Probe(object):
    """不建临时目录的收尾场景。"""

    def __init__(self, name):
        self.name = name
        STATS["scenarios"] += 1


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


def no_error(c, out, kind, label):
    ok(c, not has_diag(out, "ERROR", kind), label,
       "不应出现 ERROR：%s" % kind)


def station(sid, cx, bay_y, ret_y):
    return {
        "id": sid,
        "cx": cx,
        "bay": {"x0": cx - 50, "x1": cx + 50, "y0": bay_y[0], "y1": bay_y[1]},
        "ret": {"x0": cx - 50, "x1": cx + 50, "y0": ret_y[0], "y1": ret_y[1]},
    }


def minimal():
    """最小独立对照：全部由本脚本给出，几何与正式输入不同。

    桥 x 0…900（车行道 120…780 = 南行 120…500 + 北行 500…780，两侧人行道各
    120），y -6000…-1000；南引道 1000、主桥 3000、北引道 1000。
    主桥 8 段 × 375，每段抬升 30，中段 z 120，水面 z -100，净空 220，纵坡 8%。
    L3 两向各 13150 cm（桥区 5000、桥外 8150）；上行 x = 250 走南行车道，
    下行 x = 550 走北行车道；首尾间距 300 + 300 = 600；两端预留 800；
    loopSec 72、2 车、班距 36。
    """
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
            "speed": 500,
        },
        "crossLine": {
            "id": "L3", "name": "跨江线",
            "up": [[900, -500], [250, -500], [250, -6500], [-6250, -6500]],
            "down": [[-6250, -6800], [550, -6800], [550, -800], [900, -800]],
            "stops": ["NA", "FB"],
            "length": 27100, "loopSec": 72, "interval": 36, "buses": 2,
            "fare": 2, "hours": "06:00–23:00", "cargo": False,
        },
        "meta": {"water": {"z": -100}},
        "stops": [station("NA", 900, (-900, -700), (-500, -300))],
        "far": {"stops": [station("FB", -6250, (-6900, -6700), (-6500, -6300))]},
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


# ------------------------------------------------------------------ 正例

@scenario("S01 正式两份数据原样")
def s01():
    with Case("S01 正式两份数据原样") as c:
        c.copy_real()
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        eq(c, n_warns(out), 0, "WARN 数")
        eq(c, out.count("轴向总长 13150 cm"), 4, "两向两文件里程")
        eq(c, out.count("桥区 6200 cm（北引道 1400、主桥 3700、南引道 1100），"
                       "桥外 6950 cm"), 4, "桥区与桥外拆分")
        has(c, out, "主桥平面 3700 cm；按 8 段 × 每段抬升 50 cm 的斜长 = "
                    "3721.56 cm", "斜长")
        has(c, out, "斜长与平面长度相差 21.56 cm", "斜长差值")
        has(c, out, "双向平面长度 26300 cm：桥区 12400 cm、桥外 13900 cm",
            "双向平面长度")
        has(c, out, "12400 ÷ 500 + 13900 ÷ 900 = 40.2444 秒", "整段限速时间")
        hasnt(c, out, "仅主桥", "仅主桥限速不再参与验收")
        has(c, out, "合计 600 cm（两处直线间距，作下界）", "首尾间距下界")
        has(c, out, "= 800 cm（表内回转里程）", "表内回转里程")
        has(c, out, "距表内 loopSec 72 秒：整段 BR1 限速口径差 31.76 秒", "距 72 秒")
        for sid, cor, cx in (("ST4", "-1700…-1100", "2850"),
                             ("ST9", "-8500…-7900", "-3500"),
                             ("ST10", "-8500…-7900", "-1800")):
            eq(c, out.count("    站点 %s：走廊 y %s，cx %s，与桥区"
                            "y 范围仅触边（共享边界，不算重叠）"
                            % (sid, cor, cx)), 2, "站点 %s 触边" % sid)
        for idx in ("0", "1"):
            for dr in ("上行", "下行"):
                ok(c, has_diag(out, "说明", "路线穿过斑马线",
                               {"字段": "crossCrossings[%s]" % idx,
                                "方向": dr}),
                   "穿过斑马线 %s %s" % (idx, dr), "缺少说明")
        has(c, out, "ERROR 0 项，WARN 0 项，说明 72 项，未验证项 8 条", "汇总行")
        has(c, out, "退出码：0", "自报退出码")
        eq(c, out.count("X4、X5 共 4 次穿越"), 2, "逐图核对穿越次数")
        eq(c, out.count("减速及穿越比全速多 2.20 秒"), 2, "无人匀减速示例")
        hasnt(c, out, "74.2 秒", "不追加到计划周期")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S02 最小独立对照")
def s02():
    with Case("S02 最小独立对照") as c:
        fixture(c)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        eq(c, n_warns(out), 12, "WARN 数")
        eq(c, kinds(out, "WARN"), ["与初版不一致"] * 12, "WARN 种类")
        eq(c, out.count("轴向总长 13150 cm"), 4, "两向两文件里程")
        eq(c, out.count("桥区 5000 cm（北引道 1000、主桥 3000、南引道 1000），"
                       "桥外 8150 cm"), 4, "桥区与桥外拆分")
        has(c, out, "主桥平面 3000 cm；按 8 段 × 每段抬升 30 cm 的斜长 = "
                    "3009.58 cm", "斜长")
        has(c, out, "斜长与平面长度相差 9.58 cm", "斜长差值")
        has(c, out, "双向平面长度 26300 cm：桥区 10000 cm、桥外 16300 cm",
            "双向平面长度")
        has(c, out, "10000 ÷ 500 + 16300 ÷ 900 = 38.1111 秒", "整段限速时间")
        hasnt(c, out, "仅主桥", "无第二档")
        has(c, out, "合计 600 cm（两处直线间距，作下界）", "首尾间距下界")
        has(c, out, "= 800 cm（表内回转里程）", "表内回转里程")
        has(c, out, "距表内 loopSec 72 秒：整段 BR1 限速口径差 33.89 秒", "距 loopSec")
        has(c, out, "字段缺失或非法，斑马线关系未核", "斑马线条件缺失未核")
        has(c, out, "ERROR 0 项，WARN 12 项，说明 52 项，未验证项 8 条", "汇总行")
        hasnt(c, out, "40.2444 秒", "不套用正式模型时间")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S03 仅排版变化")
def s03():
    with Case("S03 仅排版变化") as c:
        a = minimal()
        b = minimal()
        c.write(REL_A, a, indent=2)
        c.write(REL_B, b, indent=4, sort_keys=True)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        eq(c, out.count("轴向总长 13150 cm"), 4, "里程不变")
        hasnt(c, out, "输入字段不一致", "不比较排版")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S04 与桥和线路无关的字段变化")
def s04():
    with Case("S04 与桥和线路无关的字段变化") as c:
        a = minimal()
        b = minimal()
        a["shops"] = [{"id": "S1", "name": "甲店"}]
        a["店主"] = "张三"
        b["shops"] = [{"id": "S2", "name": "乙店"}]
        b["室内功能"] = ["仓库"]
        c.write(REL_A, a)
        c.write(REL_B, b)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        hasnt(c, out, "输入字段不一致", "无关字段不参与比较")
        eq(c, out.count("轴向总长 13150 cm"), 4, "里程不变")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S05 合法共线拆段")
def s05():
    with Case("S05 合法共线拆段") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -500], [600, -500], [250, -500],
                                    [250, -3500], [250, -6500], [-6250, -6500]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        has(c, out, "L3 上行（南行）：6 个点，5 段，轴向总长 13150 cm",
            "拆段后里程不变")
        has(c, out, "桥区 5000 cm（北引道 1000、主桥 3000、南引道 1000），"
                    "桥外 8150 cm", "桥区不变")
        no_error(c, out, "同处折返", "共线拆段不算折返")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S06 分区边界拆段不漏计不重计")
def s06():
    with Case("S06 分区边界拆段不漏计不重计") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -500], [250, -500], [250, -2000],
                                    [250, -6500], [-6250, -6500]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        has(c, out, "L3 上行（南行）：5 个点，4 段，轴向总长 13150 cm",
            "里程不变")
        has(c, out, "桥区 5000 cm（北引道 1000、主桥 3000、南引道 1000），"
                    "桥外 8150 cm", "桥区不变")
        has(c, out, "累计 5150 cm", "交界点只计一次")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S07 桥端点拆段不误报触边")
def s07():
    with Case("S07 桥端点拆段不误报触边") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -500], [250, -500], [250, -1000],
                                    [250, -6500], [-6250, -6500]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        has(c, out, "桥区 5000 cm（北引道 1000、主桥 3000、南引道 1000），"
                    "桥外 8150 cm", "桥区不变")
        hasnt(c, out, "只触边未贯穿", "端点恰在桥端不算触边失败")
        hasnt(c, out, "桥区内横向段", "无横向段")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S08 横向段恰在桥边界线上不算进入桥区")
def s08():
    with Case("S08 横向段恰在桥边界线上不算进入桥区") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -1000], [250, -1000], [250, -7000],
                                    [-6250, -7000]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        has(c, out, "桥区 5000 cm（北引道 1000、主桥 3000、南引道 1000），"
                    "桥外 8150 cm", "桥区不变")
        hasnt(c, out, "桥区内横向段", "边界线上的横向段不进桥区")
        hasnt(c, out, "只触边未贯穿", "已完整过桥时不报触边")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S09 净空条件缺失时明确未核")
def s09():
    with Case("S09 净空条件缺失时明确未核") as c:
        def m(d):
            del d["meta"]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        has(c, out, "条件缺失未核", "记为未核")
        has(c, out, "水面高程缺失或非法，净空未核", "写明原因")
        has(c, out, "不推断模型实物净空", "不推断实物")
        hasnt(c, out, "净空自洽", "不再声称自洽")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S10 奇数段数只记待裁定")
def s10():
    with Case("S10 奇数段数只记待裁定") as c:
        def m(d):
            b = d["bridge"]
            b["southApproach"] = {"y0": -6000, "y1": -4600, "z": 0}
            b["main"] = {"y0": -4600, "y1": -1800, "zPeak": 120, "segs": 7,
                         "segLen": 400, "rise": 30, "slope": 7.5,
                         "clearance": 220}
            b["northApproach"] = {"y0": -1800, "y1": -1000, "z": 0}
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        ok(c, has_diag(out, "WARN", "抬升口径待裁定",
                       {"线路": "BR1", "字段": "bridge.main.segs"}),
           "奇数段数待裁定", "缺少待裁定诊断")
        has(c, out, "桥区 5000 cm（北引道 800、主桥 2800、南引道 1400），"
                    "桥外 8150 cm", "桥区随分区变化")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S11 站点走廊与桥区重叠但 cx 在桥外")
def s11():
    with Case("S11 站点走廊与桥区重叠但 cx 在桥外") as c:
        def m(d):
            d["stops"].append(station("OFF", -500, (-3000, -2800),
                                      (-2600, -2400)))
            d["crossLine"]["stops"] = ["NA", "OFF", "FB"]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        has(c, out, "y 范围正长度重叠，cx 不在桥面 x 范围", "如实描述")
        no_error(c, out, "桥区内停靠", "cx 在桥外不算桥上停靠")
        hasnt(c, out, "走廊不与桥区重叠", "不再给出不实描述")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S12 站表查不到站点时明确未核")
def s12():
    with Case("S12 站表查不到站点时明确未核") as c:
        def m(d):
            d["crossLine"]["stops"] = ["NA", "FB", "ZZ"]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        eq(c, n_errors(out), 2, "ERROR 数")
        expect_error(c, out, "站点引用缺失", {"字段": "crossLine.stops"}, "未核原因")
        has(c, out, "站表中查不到该站，桥区内是否停靠未核", "记为未核")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S13 x 恰在两条车道共享边界只记待裁定")
def s13():
    with Case("S13 x 恰在两条车道共享边界只记待裁定") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -500], [500, -500], [500, -6500],
                                    [-6250, -6500]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        eq(c, n_warns(out), 18, "WARN 数")
        ok(c, has_diag(out, "WARN", "车道待裁定",
                       {"线路": "L3", "方向": "上行"}), "中线待裁定",
           "缺少待裁定诊断")
        has(c, out, "轴向总长 13150 cm", "里程不变")
        hasnt(c, err, "Traceback", "无未处理异常")


# ------------------------------------------------------------------ 反例

@scenario("S14 两份同错：段长与主桥长不符")
def s14():
    with Case("S14 两份同错：段长与主桥长不符") as c:
        def m(d):
            d["bridge"]["main"]["segLen"] = 380
        fixture(c, m, both=True)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "段长不符", {"线路": "BR1", "字段": "bridge.main.segs/segLen"},
                     "段长不符")
        expect_error(c, out, "坡度不符", {"线路": "BR1", "字段": "bridge.main.slope"},
                     "坡度随之不符")
        eq(c, n_errors(out), 4, "ERROR 数")
        hasnt(c, out, "输入字段不一致", "两份同错不能靠互比兜底")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S15 单份偏移：完整版桥外框右移 1 cm")
def s15():
    with Case("S15 单份偏移：完整版桥外框右移 1 cm") as c:
        def m(d):
            d["bridge"]["x1"] = 901
        fixture(c, m, both=False, which="B")
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "缝隙",
                     {"文件": REL_B, "字段": "bridge.walkE.x1/bridge.x1"},
                     "完整版缝隙")
        expect_error(c, out, "宽度不符", {"文件": REL_B}, "完整版宽度不符")
        expect_error(c, out, "输入字段不一致", {"字段": "bridge.x1"}, "跨文件差异")
        eq(c, errors_for(out, REL_A), [], "原图无错")
        eq(c, n_errors(out), 3, "ERROR 数")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S16 同总长但错车道")
def s16():
    with Case("S16 同总长但错车道") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -500], [550, -500], [550, -6500],
                                    [-6250, -6500]]
            d["crossLine"]["down"] = [[-6250, -6800], [250, -6800], [250, -800],
                                      [900, -800]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "错车道",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up[1]"},
                     "上行错车道")
        expect_error(c, out, "错车道",
                     {"线路": "L3", "方向": "下行", "字段": "crossLine.down[1]"},
                     "下行错车道")
        eq(c, out.count("轴向总长 13150 cm"), 4, "总长不变")
        eq(c, n_errors(out), 12, "ERROR 数")
        hasnt(c, out, "逆行", "只换车道不换方向")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S17 逆行")
def s17():
    with Case("S17 逆行") as c:
        def m(d):
            d["crossLine"]["up"] = [[-6250, -6500], [250, -6500], [250, -500],
                                    [900, -500]]
            d["crossLine"]["down"] = [[900, -800], [550, -800], [550, -6800],
                                      [-6250, -6800]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "逆行",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up[1]"},
                     "上行逆行")
        expect_error(c, out, "逆行",
                     {"线路": "L3", "方向": "下行", "字段": "crossLine.down[1]"},
                     "下行逆行")
        eq(c, n_errors(out), 12, "ERROR 数")
        hasnt(c, out, "错车道", "车道仍正确")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S18 桥段缝隙")
def s18():
    with Case("S18 桥段缝隙") as c:
        def m(d):
            d["bridge"]["main"]["y0"] = -4900
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "缝隙",
                     {"线路": "BR1", "字段": "bridge.southApproach.y1/main.y0"},
                     "缝隙")
        expect_error(c, out, "长度不符", {"线路": "BR1"}, "三段之和不符")
        expect_error(c, out, "段长不符", {"线路": "BR1"}, "段长随之不符")
        eq(c, n_errors(out), 6, "ERROR 数")
        hasnt(c, out, "正面积重叠", "不误报重叠")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S19 桥段正面积重叠")
def s19():
    with Case("S19 桥段正面积重叠") as c:
        def m(d):
            d["bridge"]["main"]["y0"] = -5100
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "正面积重叠",
                     {"线路": "BR1", "字段": "bridge.southApproach.y1/main.y0"},
                     "重叠")
        expect_error(c, out, "长度不符", {"线路": "BR1"}, "三段之和不符")
        expect_error(c, out, "段长不符", {"线路": "BR1"}, "段长随之不符")
        eq(c, n_errors(out), 6, "ERROR 数")
        no_error(c, out, "缝隙", "不误报缝隙")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S20 纵向只触边未贯穿")
def s20():
    with Case("S20 纵向只触边未贯穿") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -500], [250, -500], [250, -1000]]
            d["crossLine"]["down"] = [[550, -6000], [550, -6800],
                                      [-6250, -6800]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "未过桥", {"线路": "L3", "方向": "上行"}, "上行未过桥")
        expect_error(c, out, "未过桥", {"线路": "L3", "方向": "下行"}, "下行未过桥")
        expect_error(c, out, "只触边未贯穿",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up[1]"},
                     "上行触边")
        expect_error(c, out, "只触边未贯穿",
                     {"线路": "L3", "方向": "下行", "字段": "crossLine.down[0]"},
                     "下行触边")
        eq(c, n_errors(out), 8, "ERROR 数")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S21 横向整段恰在桥边界线上且从未过桥")
def s21():
    with Case("S21 横向整段恰在桥边界线上且从未过桥") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -1000], [250, -1000], [-900, -1000]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "未过桥", {"线路": "L3", "方向": "上行"}, "上行未过桥")
        expect_error(c, out, "只触边未贯穿",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up[0]"},
                     "整段触边")
        eq(c, n_errors(out), 6, "ERROR 数")
        has(c, out, "折线整段恰在分区边界 y = -1000", "写明整段触边")
        hasnt(c, out, "桥区内横向段", "边界线上的横向段不进桥区")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S22 重复过桥")
def s22():
    with Case("S22 重复过桥") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -500], [250, -500], [250, -3000],
                                    [-200, -3000], [-200, -4500], [250, -4500],
                                    [250, -6500], [-6250, -6500]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "重复过桥",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up"},
                     "重复过桥")
        expect_error(c, out, "桥区内横向段",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up[2]"},
                     "桥区内横向段")
        eq(c, n_errors(out), 6, "ERROR 数")
        hasnt(c, out, "未完整过桥", "覆盖范围完整时不误报")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S23 引道掉头")
def s23():
    with Case("S23 引道掉头") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -500], [250, -500], [250, -1800],
                                    [250, -1200]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "同处折返",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up[2]"},
                     "引道掉头")
        eq(c, n_errors(out), 2, "ERROR 数")
        has(c, out, "折线含非法段，不列片段，不计算里程与过桥", "非法折线不推导")
        has(c, out, "派生结果受阻", "派生结果受阻")
        has(c, out, "L3 下行（北行）", "另一方向继续")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S24 车辆速度非法")
def s24():
    with Case("S24 车辆速度非法") as c:
        def m(d):
            d["bridge"]["speed"] = 0
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "参数非法",
                     {"线路": "BR1", "字段": "bridge.speed"}, "速度非法")
        eq(c, n_errors(out), 2, "ERROR 数")
        has(c, out, "派生结果受阻", "派生结果受阻")
        hasnt(c, out, "轴向总长 13150 cm", "无效输入不参与派生")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S25 坡度不符")
def s25():
    with Case("S25 坡度不符") as c:
        def m(d):
            d["bridge"]["main"]["slope"] = 12
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "坡度不符",
                     {"线路": "BR1", "字段": "bridge.main.slope"}, "坡度不符")
        eq(c, n_errors(out), 2, "ERROR 数")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S26 净空不符")
def s26():
    with Case("S26 净空不符") as c:
        def m(d):
            d["bridge"]["main"]["clearance"] = 250
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "净空不符",
                     {"线路": "BR1", "字段": "bridge.main.clearance"}, "净空不符")
        eq(c, n_errors(out), 2, "ERROR 数")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S27 缺字段")
def s27():
    with Case("S27 缺字段") as c:
        def m(d):
            del d["bridge"]["main"]["segs"]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入字段缺失",
                     {"线路": "BR1", "字段": "bridge.main.segs"}, "字段缺失")
        eq(c, n_errors(out), 2, "ERROR 数")
        hasnt(c, out, "字段类型错误", "缺失不报成类型错误")
        has(c, out, "派生结果受阻", "派生结果受阻")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S28 null 值")
def s28():
    with Case("S28 null 值") as c:
        def m(d):
            d["crossLine"]["up"] = None
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "字段类型错误",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up"},
                     "null 记为类型错误")
        eq(c, n_errors(out), 2, "ERROR 数")
        hasnt(c, out, "输入字段缺失", "null 不报成缺失")
        has(c, out, "L3 下行（北行）", "另一方向继续")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S29 字段缺失与 null 可区分")
def s29():
    with Case("S29 字段缺失与 null 可区分") as c:
        def m(d):
            del d["crossLine"]["up"]
            d["crossLine"]["down"] = None
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入字段缺失",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up"},
                     "缺失")
        expect_error(c, out, "字段类型错误",
                     {"线路": "L3", "方向": "下行", "字段": "crossLine.down"},
                     "null")
        eq(c, n_errors(out), 4, "ERROR 数")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S30 错误容器")
def s30():
    with Case("S30 错误容器") as c:
        def m(d):
            d["crossLine"]["up"] = {"a": 1}
            d["bridge"]["lanes"] = ["south", "north"]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "字段类型错误",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up"},
                     "折线容器错误")
        expect_error(c, out, "字段类型错误",
                     {"线路": "BR1", "字段": "bridge.lanes"}, "车道容器错误")
        hasnt(c, out, "输入字段缺失", "类型错误不报成缺失")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S31 布尔冒充数字")
def s31():
    with Case("S31 布尔冒充数字") as c:
        def m(d):
            d["bridge"]["x0"] = True
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "字段类型错误",
                     {"线路": "BR1", "字段": "bridge.x0"}, "布尔被拒绝")
        eq(c, n_errors(out), 2, "ERROR 数")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S32 超大整数")
def s32():
    with Case("S32 超大整数") as c:
        def m(d):
            d["bridge"]["main"]["segLen"] = 10 ** 400
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "坐标非法",
                     {"线路": "BR1", "字段": "bridge.main.segLen"},
                     "超大整数被拒绝")
        eq(c, n_errors(out), 2, "ERROR 数")
        hasnt(c, out, "OverflowError", "无溢出异常")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S33 极端有限值")
def s33():
    with Case("S33 极端有限值") as c:
        def m(d):
            d["bridge"]["x1"] = 1e308
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "缝隙",
                     {"线路": "BR1", "字段": "bridge.walkE.x1/bridge.x1"},
                     "缝隙")
        expect_error(c, out, "宽度不符", {"线路": "BR1"}, "宽度不符")
        eq(c, n_errors(out), 4, "ERROR 数")
        has(c, out, "1e+308", "超大值不打印成 309 位整数")
        hasnt(c, out, "OverflowError", "无溢出异常")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S34 坏 JSON")
def s34():
    with Case("S34 坏 JSON") as c:
        fixture(c)
        c.write_raw(REL_B, '{"bridge": [')
        code, out, err = c.run()
        eq(c, code, 2, "退出码")
        has(c, out, "JSON 解析失败", "报出解析失败")
        has(c, out, "---- 输入：" + REL_A + " ----", "原图继续检查")
        hasnt(c, out, "---- 输入：" + REL_B + " ----", "不检查解析失败的完整版")
        has(c, out, "至少一份输入未能读取或不是 JSON 对象，跨文件比较未执行。",
            "跨文件比较未执行")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S35 缺文件且另一份仍有数据错误")
def s35():
    with Case("S35 缺文件且另一份仍有数据错误") as c:
        b = minimal()
        b["crossLine"]["buses"] = 0
        c.write(REL_B, b)
        code, out, err = c.run()
        eq(c, code, 2, "读取失败优先")
        expect_error(c, out, "读取失败", {"文件": REL_A}, "原图读取失败")
        expect_error(c, out, "车辆数非法",
                     {"文件": REL_B, "字段": "crossLine.buses"}, "完整版仍检查")
        has(c, out, "---- 输入：" + REL_B + " ----", "完整版段落")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S36 参数错误")
def s36():
    c = Probe("S36 参数错误")
    proc = subprocess.run(
        [sys.executable, "-X", "utf8", str(CHECKER), "--root"],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        encoding="utf-8", errors="replace")
    eq(c, proc.returncode, 2, "退出码")
    has(c, proc.stderr, "usage", "报出用法")


@scenario("S37 多错并存")
def s37():
    with Case("S37 多错并存") as c:
        a = minimal()
        b = minimal()
        a["bridge"]["main"]["slope"] = 12
        a["bridge"]["main"]["clearance"] = 250
        a["crossLine"]["loopSec"] = 61
        b["bridge"]["x1"] = 901
        b["crossLine"]["buses"] = 0
        c.write(REL_A, a)
        c.write(REL_B, b)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "坡度不符", {"文件": REL_A}, "原图坡度")
        expect_error(c, out, "净空不符", {"文件": REL_A}, "原图净空")
        expect_error(c, out, "班距不符", {"文件": REL_A}, "原图班距")
        expect_error(c, out, "缝隙", {"文件": REL_B}, "完整版缝隙")
        expect_error(c, out, "宽度不符", {"文件": REL_B}, "完整版宽度")
        expect_error(c, out, "车辆数非法", {"文件": REL_B}, "完整版车辆数")
        expect_error(c, out, "输入字段不一致",
                     {"字段": "crossLine.buses"}, "跨文件差异")
        eq(c, n_errors(out), 12, "ERROR 数")
        ok(c, len(set(kinds(out, "ERROR"))) >= 6, "多类可区分",
           "实际种类：%r" % sorted(set(kinds(out, "ERROR"))))
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S38 桥对象缺失不遮蔽 L3 字段错误")
def s38():
    with Case("S38 桥对象缺失不遮蔽 L3 字段错误") as c:
        a = minimal()
        b = minimal()
        del a["bridge"]
        del a["crossLine"]["loopSec"]
        c.write(REL_A, a)
        c.write(REL_B, b)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入字段缺失",
                     {"文件": REL_A, "字段": "bridge"}, "桥对象缺失")
        expect_error(c, out, "输入字段缺失",
                     {"文件": REL_A, "字段": "crossLine.loopSec"},
                     "L3 字段错误仍报出")
        own_b = [ln for ln in errors_for(out, REL_B)
                 if "输入字段不一致" not in ln]
        eq(c, own_b, [], "完整版自身无错")
        eq(c, n_errors(out), 4, "ERROR 数")
        has(c, out, "派生结果受阻", "派生结果受阻")
        has(c, out, "桥对象缺失或非法；L3 的独立字段继续检查，派生检查未核",
            "写明桥缺失")
        eq(c, out.count("轴向总长 13150 cm"), 2, "只有完整版复算里程")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S39 根节点是数组")
def s39():
    with Case("S39 根节点是数组") as c:
        c.write(REL_A, [])
        c.write(REL_B, minimal())
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入结构", {"文件": REL_A, "字段": "<root>"},
                     "原图结构错误")
        eq(c, n_errors(out), 1, "ERROR 数")
        has(c, out, "---- 输入：" + REL_B + " ----", "完整版仍检查")
        has(c, out, "至少一份输入未能读取或不是 JSON 对象，跨文件比较未执行。",
            "跨文件比较未执行")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S40 桥区内停靠")
def s40():
    with Case("S40 桥区内停靠") as c:
        def m(d):
            d["stops"].append(station("ON", 250, (-3000, -2800),
                                      (-2600, -2400)))
            d["crossLine"]["stops"] = ["NA", "ON", "FB"]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "桥区内停靠",
                     {"线路": "L3", "字段": "crossLine.stops"}, "桥上停靠")
        eq(c, n_errors(out), 2, "ERROR 数")
        has(c, out, "y 范围正长度重叠，cx 在桥面 x 范围", "写明重叠形态")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S41 越界：x 落在人行道上")
def s41():
    with Case("S41 越界：x 落在人行道上") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, -500], [60, -500], [60, -6500],
                                    [-6250, -6500]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "越界",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up[1]"},
                     "越界")
        eq(c, n_errors(out), 6, "ERROR 数")
        has(c, out, "轴向总长 13150 cm", "总长不变")
        hasnt(c, out, "错车道", "越界不重复报错车道")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S42 车道缺失：x 在车行道但不在任何车道")
def s42():
    with Case("S42 车道缺失：x 在车行道但不在任何车道") as c:
        def m(d):
            d["bridge"]["road"]["x0"] = 100
            d["crossLine"]["up"] = [[900, -500], [110, -500], [110, -6500],
                                    [-6250, -6500]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "车道缺失",
                     {"线路": "L3", "方向": "上行", "字段": "crossLine.up[1]"},
                     "车道缺失")
        expect_error(c, out, "正面积重叠",
                     {"线路": "BR1", "字段": "bridge.walkW.x1/road.x0"},
                     "人行道与车行道重叠")
        expect_error(c, out, "缝隙",
                     {"线路": "BR1", "字段": "bridge.road.x0/lanes.south.x0"},
                     "车行道与车道缝隙")
        expect_error(c, out, "宽度不符", {"线路": "BR1"}, "宽度不符")
        eq(c, n_errors(out), 14, "ERROR 数")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S43 路线与桥区内斑马线的静态关系")
def s43():
    with Case("S43 路线与桥区内斑马线的静态关系") as c:
        def m(d):
            d["crossCrossings"] = [
                {"id": "X4", "x0": 0, "x1": 900, "y0": -1900, "y1": -1500},
                {"id": "X9", "x0": 0, "x1": 900, "y0": -300, "y1": -200},
            ]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        for dr in ("上行", "下行"):
            ok(c, has_diag(out, "说明", "路线穿过斑马线",
                           {"字段": "crossCrossings[0]", "方向": dr}),
               "穿过 X4 %s" % dr, "缺少说明")
        ok(c, has_diag(out, "说明", "路线不穿过斑马线",
                       {"字段": "crossCrossings[1]"}), "不穿过 X9",
           "缺少说明")
        has(c, out, "X4 上行 在 x = 250 穿过 y -1900…-1500", "写明穿过位置")
        hasnt(c, err, "Traceback", "无未处理异常")


def real_case(name, mutate, errors=(), blocked=None, only_b=False, counts=()):
    """两份正式输入的隔离副本。验证具体诊断、定位和无效时应停止的推算。"""
    @scenario(name)
    def verify():
        with Case(name) as c:
            for rel in (REL_A, REL_B):
                data = c.read_real(rel)
                if not only_b or rel == REL_B:
                    mutate(data)
                c.write(rel, data)
            code, out, err = c.run()
            eq(c, code, 1 if errors else 0, "退出码")
            hasnt(c, err, "Traceback", "无未处理异常")
            for kind, field in errors:
                for rel in ((REL_B,) if only_b else (REL_A, REL_B)):
                    expect_error(c, out, kind, {"字段": field, "文件": rel}, field)
            if blocked:
                hasnt(c, out, blocked, "不使用非法输入推算")
            for needle, count in counts:
                eq(c, out.count(needle), count, needle)


def wrong_lane(data):
    up = data["crossLine"]["up"]
    up[1][0] = up[2][0] = 1650


def move_endpoints(data, shift):
    down = data["crossLine"]["down"]
    down[0][0] += shift
    down[-1][0] += shift
    # 保持 ST9 在两向折线上，独立检验两端直线距离的下界。
    station = next(st for st in data["far"]["stops"] if st["id"] == "ST9")
    station["cx"] += shift
    for name in ("bay", "ret", "plat", "cross"):
        for key in ("x0", "x1"):
            station[name][key] += shift


real_case("S45 两份引道均异常", lambda d: d["bridge"]["southApproach"].update(z=50),
          [("引道高程不符", "bridge.southApproach.z")], "斜长 =")
real_case("S46 同时将整圈和班距清零", lambda d: d["crossLine"].update(loopSec=0, interval=0),
          [("参数非法", "crossLine.loopSec"), ("参数非法", "crossLine.interval")])
real_case("S47 错道不继续计时", wrong_lane, [("错车道", "crossLine.up[1]")], "整段 BR1 按")
real_case("S48 主桥与引道重叠不计时", lambda d: d["bridge"]["main"].update(y1=-3090),
          [("正面积重叠", "bridge.main.y1/northApproach.y0")], "整段 BR1 按")
real_case("S49 桥墩清空", lambda d: d["bridge"].update(piers=[]),
          [("桥墩列表非法", "bridge.piers")])
real_case("S50 桥编号变更", lambda d: d["bridge"].update(id="other"),
          [("编号不符", "bridge.id")])
real_case("S51 空站表", lambda d: d["crossLine"].update(stops=[]),
          [("站表非法", "crossLine.stops")])
real_case("S52 缺 ST10", lambda d: d["crossLine"]["stops"].remove("ST10"),
          [("站表不符", "crossLine.stops")])
real_case("S53 单份斑马线变化", lambda d: d["crossCrossings"][0].update(y1=-1990),
          [("输入字段不一致", "crossCrossings[0].y1")], only_b=True)
real_case("S54 单份站位变化", lambda d: next(
    st for st in d["stops"] if st["id"] == "ST4").update(cx=1234),
    [("输入字段不一致", "stops.ST4.cx")], only_b=True)
real_case("S55 极小速度", lambda d: d["bridge"].update(speed=5e-324),
          [("全桥限速不符", "bridge.speed")], "整段 BR1 按")
real_case("S56 里程溢出", lambda d: d["crossLine"].update(up=[[-1e308, 0], [1e308, 0]]),
          [("里程溢出", "crossLine.up[0]")], "整段 BR1 按")
real_case("S57 布尔水面高程", lambda d: d["meta"]["water"].update(z=False),
          [("字段类型错误", "meta.water.z")])
real_case("S58 坡度不符合一位小数", lambda d: d["bridge"]["main"].update(slope=10.85),
          [("坡度不符", "bridge.main.slope")], "斜长 =")
real_case("S59 分段乘积溢出", lambda d: d["bridge"]["main"].update(segLen=1e308),
          [("竖向计算溢出", "bridge.main")], "斜长 =")
real_case("S60 端点斜向偏移取直线距离", lambda d: move_endpoints(d, 200),
          counts=[("合计 721.1103 cm", 2)])
real_case("S61 斑马线内共线拆点", lambda d: d["crossLine"]["up"].insert(2, [1350, -2150]),
          counts=[("X4 上行 在 x = 1350 穿过 y -2300…-2000", 2),
                  ("轴向总长 13150 cm", 4)])


def shorten_trip(data):
    data["crossLine"]["down"][0][0] += 200
    data["crossLine"]["length"] -= 200


real_case("S62 班距与周期成比例改错",
          lambda d: d["crossLine"].update(loopSec=80, interval=40),
          [("调度定值不符", "crossLine.loopSec"), ("调度定值不符", "crossLine.interval")])
real_case("S63 班距与车数成比例改错",
          lambda d: d["crossLine"].update(buses=3, interval=24),
          [("调度定值不符", "crossLine.buses"), ("调度定值不符", "crossLine.interval")])
real_case("S64 改成直线下界 600", lambda d: d["crossLine"].update(length=26900),
          [("整圈里程不符", "crossLine.length"), ("回转预留不符", "crossLine.length")])
real_case("S65 桥速误用玩家引道限速", lambda d: d["bridge"].update(speed=300),
          [("全桥限速不符", "bridge.speed")], "整段 BR1 按")
real_case("S66 单份桥速偏移", lambda d: d["bridge"].update(speed=501),
          [("全桥限速不符", "bridge.speed"), ("输入字段不一致", "bridge.speed")],
          only_b=True)
real_case("S67 改动折线和总长但仍预留 800", shorten_trip,
          [("分向里程不符", "crossLine.down"), ("整圈里程不符", "crossLine.length")])
real_case("S68 预留正确但直线下界超额", lambda d: move_endpoints(d, 400),
          [("回转里程不足", "crossLine.length")])
real_case("S69 重复计入两端直线距离", lambda d: d["crossLine"].update(length=27700),
          [("整圈里程不符", "crossLine.length"), ("回转预留不符", "crossLine.length")])


@scenario("S44 本脚本创建的临时目录已全部清理")
def s44():
    c = Probe("S44 本脚本创建的临时目录已全部清理")
    left = sorted(p.name for p in Path(tempfile.gettempdir()).glob(TMP_PREFIX + "*"))
    eq(c, left, [], "无残留临时目录")


def main():
    for name, fn in SCENARIOS:
        try:
            fn()
        except Exception:
            STATS["failures"] += 1
            FAILURES.append("%s | 场景异常 | %s"
                            % (name, traceback.format_exc().strip().splitlines()[-1]))
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stdout.write("M13 回归：场景 %d 组，断言 %d 项，失败 %d 项\n"
                     % (STATS["scenarios"], STATS["assertions"],
                        STATS["failures"]))
    for line in FAILURES:
        sys.stdout.write("  失败：%s\n" % line)
    return 0 if STATS["failures"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
