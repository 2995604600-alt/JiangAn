#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M12 线路计时检查器的回归脚本。

每个场景在自建的临时目录里写两份输入，再用真实命令运行检查器：

    python -X utf8 check_route_timing.py --root <临时目录>

随后断言退出码与实际诊断文本，不只断言进程是否失败。临时目录在场景结束时
自动清理，只清理本脚本自己创建的目录。仓库中的正式输入只读不改。
"""

import json
import re
import shutil
import subprocess
import sys
import tempfile
import traceback
from pathlib import Path

HERE = Path(__file__).resolve().parent
CHECKER = HERE / "check_route_timing.py"
REPO = HERE.parents[1]
REL_A = "ArtPreviews/MapDesign/地图摆放数据.json"
REL_B = "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json"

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
        self.tmp = Path(tempfile.mkdtemp(prefix="m12-qa-"))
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


def station(sid, cx, bay_y, ret_y):
    return {
        "id": sid,
        "cx": cx,
        "bay": {"x0": cx - 50, "x1": cx + 50, "y0": bay_y[0], "y1": bay_y[1]},
        "ret": {"x0": cx - 50, "x1": cx + 50, "y0": ret_y[0], "y1": ret_y[1]},
    }


def minimal():
    """最小干净对照：与仓库正式输入无关，全部由本脚本给出。

    北岸三站走廊 y 100..200，上行 y=120 靠港湾侧，下行 y=180 靠下车点侧；
    对岸两站走廊 y -1880..-1820，L3 上行 y=-1840 靠下车点侧，
    下行 y=-1860 靠港湾侧。两端直线间距之和约 104.72 cm，低于预留 800 cm。
    """
    north = [station("NA", 0, (0, 100), (200, 300)),
             station("NB", 1000, (0, 100), (200, 300)),
             station("NC", 2000, (0, 100), (200, 300))]
    far = [station("FA", -9830, (-1900, -1880), (-1820, -1800)),
           station("FB", 500, (-1900, -1880), (-1820, -1800))]
    return {
        "bridge": {"speed": 500},
        "stops": north,
        "far": {"stops": far},
        "routeUp": [[-500, 120], [2500, 120]],
        "routeDown": [[2500, 180], [-500, 180]],
        "checks": {"timing": {"routeLen": 3000, "routeDown": 3000,
                              "cruise": 900, "dwell": 4, "oneWay": 11,
                              "loop": 22, "buses": 2, "headway": 11}},
        "crossLine": {
            "id": "L3", "name": "跨江线", "fare": 2, "buses": 2,
            "hours": "06:00–23:00", "cargo": False,
            "up": [[900, 180], [1100, 180], [1100, -1840], [-9830, -1840]],
            "down": [[-9870, -1860], [1100, -1860], [1100, 120], [900, 120]],
            "stops": ["NB", "FB", "FA"],
            "note": "去程停北侧下车点带，返程停南侧港湾站台",
            "length": 27100, "loopSec": 72, "interval": 36,
        },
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


# ---------------------------------------------------------------- 变更函数

def m_up_longer(d):
    d["routeUp"] = [[-500, 120], [2600, 120]]


def m_routelen(d):
    d["checks"]["timing"]["routeLen"] = 3001


def m_down_reverse(d):
    d["routeDown"] = [[-500, 180], [2500, 180]]


def m_skip_station(d):
    d["routeUp"] = [[-500, 120], [1500, 120]]
    d["checks"]["timing"]["routeLen"] = 2000


def m_move_station(d):
    d["stops"][0]["cx"] = 3000


def m_foldback(d):
    d["routeUp"] = [[-500, 120], [1000, 120], [500, 120]]


def m_degenerate(d):
    d["routeUp"] = [[-500, 120], [-500, 120], [2500, 120]]


def m_slant(d):
    d["routeUp"] = [[-500, 120], [2500, 300]]


def m_l3_missing_stop(d):
    d["far"]["stops"] = [s for s in d["far"]["stops"] if s["id"] != "FB"]


def m_l3_extra_station(d):
    d["far"]["stops"].append(station("FC", 900, (-1900, -1880), (-1820, -1800)))


def m_l3_reverse(d):
    d["crossLine"]["stops"] = ["NB", "FA", "FB"]


def m_l3_st17(d):
    d["crossLine"]["stops"] = ["NB", "FB", "FA", "ST17"]


def m_l3_short_turnaround(d):
    d["crossLine"]["length"] = 26300


def m_l3_double_turnaround(d):
    d["crossLine"]["length"] = 27900


def m_l3_length_below(d):
    d["crossLine"]["length"] = 26200


def m_l3_loopsec(d):
    d["crossLine"]["loopSec"] = 73


def m_l3_interval(d):
    d["crossLine"]["interval"] = 40


def m_north_loop(d):
    d["checks"]["timing"]["loop"] = 23


def m_north_headway(d):
    d["checks"]["timing"]["headway"] = 12


def m_buses_zero(d):
    d["checks"]["timing"]["buses"] = 0


def m_buses_frac(d):
    d["checks"]["timing"]["buses"] = 2.5


def m_missing_headway(d):
    del d["checks"]["timing"]["headway"]


def m_missing_interval(d):
    del d["crossLine"]["interval"]


def m_wrong_container(d):
    d["routeUp"] = {"a": 1}


def m_stops_container(d):
    d["stops"] = {"a": 1}


def m_huge_int(d):
    d["routeUp"] = [[-500, 120], [10 ** 400, 120]]


def m_bool_coord(d):
    d["routeUp"] = [[-500, 120], [True, 120]]


def m_nan_coord(d):
    d["routeUp"] = [[-500, 120], [float("nan"), 120]]


def m_str_coord(d):
    d["routeUp"] = [[-500, 120], ["2500", 120]]


def m_rect_bad(d):
    d["stops"][1]["bay"]["x1"] = d["stops"][1]["bay"]["x0"]


def m_missing_cx(d):
    del d["stops"][1]["cx"]


def m_no_far(d):
    del d["far"]


def m_no_crossline(d):
    del d["crossLine"]


def m_two_errors(d):
    d["routeUp"] = [[-500, 120], [2600, 120]]
    d["checks"]["timing"]["buses"] = 0


# ---------------------------------------------------------------- 正例

@scenario("S01 正式两份数据原样")
def s01():
    with Case("S01 正式两份数据原样") as c:
        c.copy_real()
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        eq(c, n_warns(out), 0, "WARN 数")
        eq(c, out.count("轴向总长 31100 cm"), 4, "北岸里程出现次数")
        has(c, out, '北岸线上行 推导停靠序列 = ["ST0", "ST1", "ST2", "ST3", "ST4", '
                    '"ST6", "ST5", "ST7", "ST8"]', "上行停靠序列")
        has(c, out, '北岸线下行 推导停靠序列 = ["ST8", "ST7", "ST5", "ST6", "ST4", '
                    '"ST3", "ST2", "ST1", "ST0"]', "下行停靠序列")
        has(c, out, 'L3 上行 推导停靠序列 = ["ST4", "ST10", "ST9"]', "L3 上行序列")
        has(c, out, 'L3 下行 推导停靠序列 = ["ST9", "ST10", "ST4"]', "L3 下行序列")
        has(c, out, "退出码：0", "自报退出码")
        eq(c, out.count("计划 72 秒 / 2 车 = 36 秒一班"), 2, "按 ST4 调度")
        hasnt(c, out, "假设全程不限速", "不再按全程 900 计时")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S02 最小干净对照")
def s02():
    with Case("S02 最小干净对照") as c:
        fixture(c)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        eq(c, n_warns(out), 8, "WARN 数")
        eq(c, kinds(out, "WARN"), ["与初版不一致"] * 8, "WARN 种类")
        has(c, out, "北岸线 上行：2 个点，1 段，合并后 1 条路段，轴向总长 3000 cm",
            "北岸上行分段")
        has(c, out, "L3 上行：4 个点，3 段，合并后 3 条路段，轴向总长 13150 cm",
            "L3 上行分段")
        has(c, out, '北岸线上行 推导停靠序列 = ["NA", "NB", "NC"]', "上行序列")
        has(c, out, '北岸线下行 推导停靠序列 = ["NC", "NB", "NA"]', "下行序列")
        has(c, out, 'L3 上行 推导停靠序列 = ["NB", "FB", "FA"]', "L3 上行序列")
        has(c, out, 'L3 下行 推导停靠序列 = ["FA", "FB", "NB"]', "L3 下行序列")
        has(c, out, "端点：上行首站 NA、下行末站 NA；上行末站 NC、下行首站 NC",
            "端点")
        has(c, out, "L3 里程：上行 13150 + 下行 13150 = 26300 cm；表内 length = 27100 cm；"
                    "差额（回转）= 800 cm", "L3 里程")
        has(c, out, "合计 104.7213595499958 cm（折线不含回转）", "首尾间距")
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
        has(c, out, "轴向总长 3000 cm", "里程不变")
        has(c, out, '北岸线上行 推导停靠序列 = ["NA", "NB", "NC"]', "停靠不变")
        hasnt(c, out, "输入字段不一致", "不比较排版")


@scenario("S04 与公交无关的字段变化")
def s04():
    with Case("S04 与公交无关的字段变化") as c:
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
        has(c, out, "轴向总长 3000 cm", "里程不变")


@scenario("S05 在合法路段插入共线点")
def s05():
    with Case("S05 在合法路段插入共线点") as c:
        def m(d):
            d["routeUp"] = [[-500, 120], [1000, 120], [2500, 120]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        has(c, out, "北岸线 上行：3 个点，2 段，合并后 1 条路段，轴向总长 3000 cm",
            "合并后里程不变")
        has(c, out, '北岸线上行 推导停靠序列 = ["NA", "NB", "NC"]', "停靠顺序不变")


@scenario("S06 在 L3 合法路段插入共线点")
def s06():
    with Case("S06 在 L3 合法路段插入共线点") as c:
        def m(d):
            d["crossLine"]["up"] = [[900, 180], [1000, 180], [1100, 180],
                                    [1100, -1840], [-9830, -1840]]
        fixture(c, m)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        has(c, out, "L3 上行：5 个点，4 段，合并后 3 条路段，轴向总长 13150 cm",
            "L3 里程不变")
        has(c, out, 'L3 上行 推导停靠序列 = ["NB", "FB", "FA"]', "L3 停靠不变")


@scenario("S07 两份输入仅排版不同")
def s07():
    with Case("S07 两份输入仅排版不同") as c:
        a = minimal()
        b = minimal()
        c.write(REL_A, a, indent=2)
        c.write(REL_B, b, indent=None, separators=(",", ":"), sort_keys=True)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        hasnt(c, out, "输入字段不一致", "不比较排版")


# ---------------------------------------------------------------- 反例

def expect_error(c, out, kind, fields, label):
    ok(c, has_diag(out, "ERROR", kind, fields), label,
       "缺少诊断：%s %s" % (kind, fields))


@scenario("S08 北岸单方向改长")
def s08():
    with Case("S08 北岸单方向改长") as c:
        fixture(c, m_up_longer)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "里程不符",
                     {"线路": "北岸线", "方向": "上行",
                      "字段": "checks.timing.routeLen"}, "上行里程不符")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S09 北岸总里程声明改错")
def s09():
    with Case("S09 北岸总里程声明改错") as c:
        fixture(c, m_routelen)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "里程不符",
                     {"文件": "ArtPreviews/MapDesign/地图摆放数据.json",
                      "线路": "北岸线", "方向": "上行"}, "原图里程不符")
        expect_error(c, out, "里程不符",
                     {"文件": "Docs/地图数据-20261226/"
                               "地图摆放数据-修订后完整版-20261226.json",
                      "线路": "北岸线", "方向": "上行"}, "完整版里程不符")
        ok(c, any(DIAG_RE.match(ln) for ln in diag_lines(out, "ERROR")),
           "诊断带齐六项", "格式不完整")
        has(c, out, "        期望: ", "带期望")
        has(c, out, "        实际: ", "带实际")


@scenario("S10 北岸下行错序")
def s10():
    with Case("S10 北岸下行错序") as c:
        fixture(c, m_down_reverse)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "端点不一致",
                     {"线路": "北岸线", "方向": "双向",
                      "字段": "routeUp/routeDown"}, "端点不一致")
        eq(c, n_errors(out), 4, "ERROR 数")


@scenario("S11 北岸跳站")
def s11():
    with Case("S11 北岸跳站") as c:
        fixture(c, m_skip_station)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "漏停",
                     {"线路": "北岸线", "方向": "上行", "目标": "NC"}, "上行漏停")
        expect_error(c, out, "端点不一致", {"线路": "北岸线"}, "端点不一致")
        eq(c, n_errors(out), 4, "ERROR 数")


@scenario("S12 站点被移出线路")
def s12():
    with Case("S12 站点被移出线路") as c:
        fixture(c, m_move_station)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "漏停",
                     {"线路": "北岸线", "方向": "上行", "目标": "NA"}, "上行漏停")
        expect_error(c, out, "漏停",
                     {"线路": "北岸线", "方向": "下行", "目标": "NA"}, "下行漏停")
        eq(c, n_errors(out), 4, "ERROR 数")


@scenario("S13 同处折返")
def s13():
    with Case("S13 同处折返") as c:
        fixture(c, m_foldback)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "同处折返",
                     {"线路": "北岸线", "方向": "上行", "字段": "routeUp[1]"},
                     "同处折返")
        has(c, out, "派生结果受阻", "派生结果受阻")
        hasnt(c, out, "重复停靠", "非法折线不推导停靠")
        hasnt(c, out, "里程不符", "非法折线不比对里程")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S14 退化段")
def s14():
    with Case("S14 退化段") as c:
        fixture(c, m_degenerate)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "退化段",
                     {"线路": "北岸线", "方向": "上行", "字段": "routeUp[0]"},
                     "退化段")
        has(c, out, "派生结果受阻", "派生结果受阻")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S15 斜段")
def s15():
    with Case("S15 斜段") as c:
        fixture(c, m_slant)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "斜段",
                     {"线路": "北岸线", "方向": "上行", "字段": "routeUp[0]"},
                     "斜段")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S16 L3 漏站")
def s16():
    with Case("S16 L3 漏站") as c:
        fixture(c, m_l3_missing_stop)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "漏站",
                     {"线路": "L3", "方向": "上行", "目标": "FB"}, "上行漏站")
        expect_error(c, out, "漏站",
                     {"线路": "L3", "方向": "下行", "目标": "FB"}, "下行漏站")
        expect_error(c, out, "停靠顺序不符", {"线路": "L3"}, "顺序不符")
        eq(c, n_errors(out), 8, "ERROR 数")


@scenario("S17 L3 逆序")
def s17():
    with Case("S17 L3 逆序") as c:
        fixture(c, m_l3_reverse)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "停靠顺序不符",
                     {"线路": "L3", "方向": "上行"}, "上行顺序不符")
        expect_error(c, out, "停靠顺序不符",
                     {"线路": "L3", "方向": "下行"}, "下行顺序不符")
        eq(c, n_errors(out), 4, "ERROR 数")


@scenario("S18 L3 误增 ST17")
def s18():
    with Case("S18 L3 误增 ST17") as c:
        fixture(c, m_l3_st17)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "误增站",
                     {"线路": "L3", "目标": "L3", "字段": "crossLine.stops"},
                     "误增站")
        expect_error(c, out, "漏站", {"线路": "L3", "目标": "ST17"}, "漏站")


@scenario("S19 L3 少计回转")
def s19():
    with Case("S19 L3 少计回转") as c:
        fixture(c, m_l3_short_turnaround)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "回转里程不足",
                     {"线路": "L3", "字段": "crossLine.length"}, "回转不足")
        eq(c, n_errors(out), 6, "ERROR 数")


@scenario("S20 L3 重复计回转")
def s20():
    with Case("S20 L3 重复计回转") as c:
        fixture(c, m_l3_double_turnaround)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        eq(c, n_errors(out), 4, "ERROR 数")
        expect_error(c, out, "回转预留不符", {"线路": "L3", "字段": "crossLine.length"},
                     "重复计入回转")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S21 L3 总里程小于两向之和")
def s21():
    with Case("S21 L3 总里程小于两向之和") as c:
        fixture(c, m_l3_length_below)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "回转里程非法",
                     {"线路": "L3", "字段": "crossLine.length"}, "回转非法")
        eq(c, n_errors(out), 4, "ERROR 数")


@scenario("S22 L3 整圈改错")
def s22():
    with Case("S22 L3 整圈改错") as c:
        fixture(c, m_l3_loopsec)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "班距不符",
                     {"线路": "L3", "字段": "crossLine.interval"}, "班距不符")
        eq(c, n_errors(out), 4, "ERROR 数")


@scenario("S23 L3 班距改错")
def s23():
    with Case("S23 L3 班距改错") as c:
        fixture(c, m_l3_interval)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "班距不符",
                     {"线路": "L3", "字段": "crossLine.interval"}, "班距不符")
        eq(c, n_errors(out), 4, "ERROR 数")


@scenario("S24 北岸整圈改错")
def s24():
    with Case("S24 北岸整圈改错") as c:
        fixture(c, m_north_loop)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "整圈不符",
                     {"线路": "北岸线", "字段": "checks.timing.loop"}, "整圈不符")
        expect_error(c, out, "班距不符",
                     {"线路": "北岸线", "字段": "checks.timing.headway"},
                     "班距随之不符")
        eq(c, n_errors(out), 4, "ERROR 数")


@scenario("S25 北岸班距改错")
def s25():
    with Case("S25 北岸班距改错") as c:
        fixture(c, m_north_headway)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "班距不符",
                     {"线路": "北岸线", "字段": "checks.timing.headway"},
                     "班距不符")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S26 车辆数非正")
def s26():
    with Case("S26 车辆数非正") as c:
        fixture(c, m_buses_zero)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "车辆数非法",
                     {"线路": "北岸线", "字段": "checks.timing.buses"},
                     "车辆数非法")
        has(c, out, "派生结果受阻", "班距不硬算")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S27 车辆数非整")
def s27():
    with Case("S27 车辆数非整") as c:
        fixture(c, m_buses_frac)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "车辆数非法",
                     {"线路": "北岸线", "字段": "checks.timing.buses"},
                     "车辆数非法")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S28 缺少字段")
def s28():
    with Case("S28 缺少字段") as c:
        fixture(c, m_missing_headway)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入字段缺失",
                     {"线路": "北岸线", "字段": "checks.timing.headway"},
                     "字段缺失")
        hasnt(c, out, "字段类型错误", "缺失不报成类型错误")


@scenario("S29 L3 缺少字段")
def s29():
    with Case("S29 L3 缺少字段") as c:
        fixture(c, m_missing_interval)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入字段缺失",
                     {"线路": "L3", "字段": "crossLine.interval"}, "字段缺失")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S30 错误容器")
def s30():
    with Case("S30 错误容器") as c:
        fixture(c, m_wrong_container)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "字段类型错误",
                     {"线路": "北岸线", "方向": "上行", "字段": "routeUp"},
                     "类型错误")
        hasnt(c, out, "输入字段缺失", "类型错误不报成缺失")
        has(c, out, "派生结果受阻", "派生结果受阻")


@scenario("S31 站点容器错误")
def s31():
    with Case("S31 站点容器错误") as c:
        fixture(c, m_stops_container)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "字段类型错误",
                     {"线路": "北岸线", "字段": "stops"}, "类型错误")
        has(c, out, "派生结果受阻", "停靠推导受阻")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S32 超大整数坐标")
def s32():
    with Case("S32 超大整数坐标") as c:
        fixture(c, m_huge_int)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "坐标非法",
                     {"线路": "北岸线", "方向": "上行", "字段": "routeUp[1]"},
                     "超大整数被拒绝")
        hasnt(c, err, "Traceback", "无未处理异常")
        hasnt(c, out, "OverflowError", "无溢出异常")


@scenario("S33 布尔冒充数字")
def s33():
    with Case("S33 布尔冒充数字") as c:
        fixture(c, m_bool_coord)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "坐标非法",
                     {"线路": "北岸线", "字段": "routeUp[1]"}, "布尔被拒绝")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S34 非有限坐标")
def s34():
    with Case("S34 非有限坐标") as c:
        fixture(c, m_nan_coord)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "坐标非法",
                     {"线路": "北岸线", "字段": "routeUp[1]"}, "NaN 被拒绝")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S35 字符串坐标")
def s35():
    with Case("S35 字符串坐标") as c:
        fixture(c, m_str_coord)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "坐标非法",
                     {"线路": "北岸线", "字段": "routeUp[1]"}, "字符串被拒绝")


@scenario("S36 站点矩形非法")
def s36():
    with Case("S36 站点矩形非法") as c:
        fixture(c, m_rect_bad)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "矩形非法",
                     {"线路": "北岸线", "目标": "NB"}, "矩形非法")
        has(c, out, "派生结果受阻", "停靠推导受阻")


@scenario("S37 站点缺少 cx")
def s37():
    with Case("S37 站点缺少 cx") as c:
        fixture(c, m_missing_cx)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入字段缺失",
                     {"线路": "北岸线", "目标": "NB"}, "cx 缺失")
        has(c, out, "派生结果受阻", "停靠推导受阻")


@scenario("S38 缺少对岸容器")
def s38():
    with Case("S38 缺少对岸容器") as c:
        fixture(c, m_no_far)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入字段缺失",
                     {"线路": "对岸", "字段": "far"}, "far 缺失")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S39 缺少 crossLine")
def s39():
    with Case("S39 缺少 crossLine") as c:
        fixture(c, m_no_crossline)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入字段缺失",
                     {"线路": "L3", "字段": "crossLine"}, "crossLine 缺失")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S40 两份同时改错")
def s40():
    with Case("S40 两份同时改错") as c:
        fixture(c, m_routelen, both=True)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        eq(c, n_errors(out), 2, "ERROR 数")
        hasnt(c, out, "输入字段不一致", "两份一致时无跨文件差异")


@scenario("S41 仅一份改错")
def s41():
    with Case("S41 仅一份改错") as c:
        fixture(c, m_routelen, both=False, which="B")
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "里程不符",
                     {"文件": "Docs/地图数据-20261226/"
                               "地图摆放数据-修订后完整版-20261226.json"},
                     "完整版里程不符")
        expect_error(c, out, "输入字段不一致",
                     {"目标": "两份输入比较",
                      "字段": "checks.timing.routeLen"}, "跨文件差异")
        eq(c, n_errors(out), 2, "ERROR 数")


@scenario("S42 同一副本两项错误并存")
def s42():
    with Case("S42 同一副本两项错误并存") as c:
        fixture(c, m_two_errors, both=False, which="B")
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "里程不符", {"线路": "北岸线"}, "里程不符")
        expect_error(c, out, "车辆数非法", {"线路": "北岸线"}, "车辆数非法")
        expect_error(c, out, "输入字段不一致", {"目标": "两份输入比较"},
                     "跨文件差异")


@scenario("S43 三类问题可区分")
def s43():
    with Case("S43 三类问题可区分") as c:
        def m(d):
            del d["checks"]["timing"]["headway"]
            d["routeDown"] = {"a": 1}
        fixture(c, m, both=False, which="B")
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "输入字段缺失", {"字段": "checks.timing.headway"},
                     "缺失")
        expect_error(c, out, "字段类型错误", {"字段": "routeDown"}, "类型错误")
        expect_error(c, out, "输入字段不一致", {"目标": "两份输入比较"}, "两端不同")
        ks = set(kinds(out, "ERROR"))
        ok(c, len(ks) >= 3, "三类可区分", "实际种类：%r" % sorted(ks))


@scenario("S44 非法输入不阻断其他线路")
def s44():
    with Case("S44 非法输入不阻断其他线路") as c:
        fixture(c, m_degenerate)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        has(c, out, "L3 上行 推导停靠序列", "L3 仍被检查")
        has(c, out, "L3 里程：上行 13150", "L3 里程仍被复算")
        has(c, out, "派生结果受阻", "北岸派生受阻")


@scenario("S45 非法输入不阻断另一份文件")
def s45():
    with Case("S45 非法输入不阻断另一份文件") as c:
        fixture(c, m_degenerate, both=False, which="A")
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        has(c, out, "---- 输入：Docs/地图数据-20261226/"
                    "地图摆放数据-修订后完整版-20261226.json ----", "完整版仍被检查")
        has(c, out, '北岸线上行 推导停靠序列 = ["NA", "NB", "NC"]', "完整版停靠仍推导")
        expect_error(c, out, "退化段",
                     {"文件": "ArtPreviews/MapDesign/地图摆放数据.json"},
                     "原图退化段")


@scenario("S46 坏 JSON")
def s46():
    with Case("S46 坏 JSON") as c:
        fixture(c)
        c.write_raw(REL_B, '{"stops": [')
        code, out, err = c.run()
        eq(c, code, 2, "退出码")
        has(c, err, "JSON 解析失败", "报出解析失败")
        has(c, out, "---- 输入：" + REL_A, "原图继续检查")
        hasnt(c, out, "---- 输入：" + REL_B, "不检查解析失败的完整版")
        has(c, err, REL_B.split("/")[-1], "定位解析失败文件")


@scenario("S47 缺文件")
def s47():
    with Case("S47 缺文件") as c:
        a = minimal()
        c.write(REL_A, a)
        code, out, err = c.run()
        eq(c, code, 2, "退出码")
        has(c, err, "读取失败", "报出读取失败")


@scenario("S48 缺另一份文件")
def s48():
    with Case("S48 缺另一份文件") as c:
        b = minimal()
        c.write(REL_B, b)
        code, out, err = c.run()
        eq(c, code, 2, "退出码")
        has(c, err, "读取失败", "报出读取失败")


@scenario("S49 参数错误")
def s49():
    with Case("S49 参数错误") as c:
        proc = subprocess.run(
            [sys.executable, "-X", "utf8", str(CHECKER), "--root"],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            encoding="utf-8", errors="replace")
        eq(c, proc.returncode, 2, "退出码")
        has(c, proc.stderr, "usage", "报出用法")


@scenario("S50 L3 误经未列入 stops 的站点")
def s50():
    with Case("S50 L3 误经未列入 stops 的站点") as c:
        fixture(c, m_l3_extra_station)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        expect_error(c, out, "误经站点",
                     {"线路": "L3", "方向": "上行", "目标": "FC"}, "上行误经")
        expect_error(c, out, "误经站点",
                     {"线路": "L3", "方向": "下行", "目标": "FC"}, "下行误经")
        eq(c, n_errors(out), 8, "ERROR 数")


# 正式地图副本：双份同错不能靠互比兜底，单份变化应定位到具体站点。
def real_case(name, mutate, errors, only_b=False, blocked=None):
    @scenario(name)
    def run_case():
        with Case(name) as c:
            for rel in (REL_A, REL_B):
                data = c.read_real(rel)
                if not only_b or rel == REL_B:
                    mutate(data)
                c.write(rel, data)
            code, out, err = c.run()
            eq(c, code, 1, "退出码")
            hasnt(c, err, "Traceback", "无未处理异常")
            for kind, field in errors:
                for rel in ((REL_B,) if only_b else (REL_A, REL_B)):
                    expect_error(c, out, kind, {"文件": rel, "字段": field}, field)
            if blocked:
                hasnt(c, out, blocked, "不得使用无效输入复算")


def drop_station(d):
    d["stops"] = [r for r in d["stops"] if r["id"] != "ST5"]


def swap_stations(d):
    for r in d["stops"]:
        r["id"] = {"ST5": "ST6", "ST6": "ST5"}.get(r["id"], r["id"])


def swap_routes(d):
    d["routeUp"], d["routeDown"] = d["routeDown"], d["routeUp"]


def broken_far(d):
    d["far"]["stops"] = []
    swap_stations(d)


def broken_directions(d):
    d["crossLine"]["up"] = None
    d["crossLine"]["down"].reverse()


def drop_shared(d):
    d["far"]["stops"] = [r for r in d["far"]["stops"] if r["id"] != "ST10"]
    d["crossLine"]["stops"].remove("ST10")


def shift_station(d):
    next(s for s in d["stops"] if s["id"] == "ST2")["cx"] += 1


real_case("S51 空北岸站表", lambda d: d.update(stops=[]), [("空站表", "stops")])
real_case("S52 同删 ST5", drop_station, [("站点清单不符", "stops")],
          blocked="北岸计时：")
real_case("S53 对调中途站", swap_stations,
          [("停靠顺序不符", "routeUp"), ("停靠顺序不符", "routeDown")],
          blocked="北岸计时：")
real_case("S54 两份均调换上下行", swap_routes,
          [("停靠顺序不符", "routeUp"), ("停靠侧别不符", "routeDown")])
real_case("S55 空 L3 站表", lambda d: d["crossLine"].update(stops=[]),
          [("空站表", "crossLine.stops")])
real_case("S56 仅完整版站位偏移", shift_station,
          [("输入字段不一致", "stops.ST2.cx")], only_b=True)
real_case("S57 对岸错误不遮蔽北岸错序", broken_far,
          [("空站表", "far.stops"), ("停靠顺序不符", "routeUp")])
real_case("S58 L3 上行为 null 仍核对下行", broken_directions,
          [("字段类型错误", "crossLine.up"), ("停靠顺序不符", "crossLine.stops（下行）")])
real_case("S59 同删 ST10 与对应停靠", drop_shared,
          [("站点清单不符", "far.stops"), ("线路站表不符", "crossLine.stops")])
real_case("S60 过小巡航速度", lambda d: d["checks"]["timing"].update(cruise=5e-324),
          [("计时溢出", "checks.timing.cruise")], blocked="北岸计时：")
real_case("S61 有限坐标相减溢出", lambda d: d.update(routeUp=[[-1e308, 0], [1e308, 0]]),
          [("里程溢出", "routeUp[0]")], blocked="北岸计时：")
real_case("S62 里程声明不符不推导单程", lambda d: d["checks"]["timing"].update(routeLen=31099),
          [("里程不符", "checks.timing.routeLen")], blocked="北岸计时：")
real_case("S63 缺失票价", lambda d: d["crossLine"].pop("fare"),
          [("输入字段缺失", "crossLine.fare")])


@scenario("S64 原图根节点是数组，完整版仍检查")
def s64():
    with Case("S64") as c:
        c.write(REL_A, [])
        data = c.read_real(REL_B)
        data["crossLine"]["buses"] = False
        c.write(REL_B, data)
        code, out, err = c.run()
        eq(c, code, 1, "退出码")
        hasnt(c, err, "Traceback", "无未处理异常")
        expect_error(c, out, "输入结构", {"文件": REL_A, "字段": "<root>"}, "原图")
        expect_error(c, out, "字段类型错误",
                     {"文件": REL_B, "字段": "crossLine.buses"}, "完整版")


@scenario("S65 站表重排不改变几何停靠")
def s65():
    with Case("S65") as c:
        c.copy_real()
        data = c.read_real(REL_B)
        data["stops"].reverse()
        data["far"]["stops"].reverse()
        c.write(REL_B, data)
        code, out, err = c.run()
        eq(c, code, 0, "退出码")
        eq(c, n_errors(out), 0, "ERROR 数")
        eq(c, n_warns(out), 0, "WARN 数")
        hasnt(c, err, "Traceback", "无未处理异常")


@scenario("S66 原图读取失败不遮蔽完整版数据错误")
def s66():
    with Case("S66") as c:
        data = c.read_real(REL_B)
        data["crossLine"]["buses"] = 0
        c.write(REL_B, data)
        code, out, err = c.run()
        eq(c, code, 2, "文件失败优先")
        has(c, err, REL_A.split("/")[-1], "定位缺失原图")
        expect_error(c, out, "车辆数非法",
                     {"文件": REL_B, "字段": "crossLine.buses"}, "完整版仍检查")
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


def shorten_trip(data):
    data["crossLine"]["down"][0][0] += 200
    data["crossLine"]["length"] -= 200


real_case("S67 班距与周期成比例改错",
          lambda d: d["crossLine"].update(loopSec=80, interval=40),
          [("调度定值不符", "crossLine.loopSec"), ("调度定值不符", "crossLine.interval")])
real_case("S68 班距与车数成比例改错",
          lambda d: d["crossLine"].update(buses=3, interval=24),
          [("调度定值不符", "crossLine.buses"), ("调度定值不符", "crossLine.interval")])
real_case("S69 改成直线下界 600", lambda d: d["crossLine"].update(length=26900),
          [("整圈里程不符", "crossLine.length"), ("回转预留不符", "crossLine.length")])
real_case("S70 桥速误用玩家引道限速", lambda d: d["bridge"].update(speed=300),
          [("全桥限速不符", "bridge.speed")])
real_case("S71 单份桥速偏移", lambda d: d["bridge"].update(speed=501),
          [("全桥限速不符", "bridge.speed"), ("输入字段不一致", "bridge.speed")],
          only_b=True)
real_case("S72 改动折线和总长但仍预留 800", shorten_trip,
          [("分向里程不符", "crossLine.down"), ("整圈里程不符", "crossLine.length")])
real_case("S73 预留正确但直线下界超额", lambda d: move_endpoints(d, 400),
          [("回转里程不足", "crossLine.length")])
real_case("S74 斜向下界小于预留", lambda d: move_endpoints(d, 200),
          counts=[("轴向总长 13150 cm", 4)])


def main():
    for name, fn in SCENARIOS:
        try:
            fn()
        except Exception:
            STATS["failures"] += 1
            FAILURES.append("%s | 场景异常 | %s"
                            % (name, traceback.format_exc().strip().splitlines()[-1]))
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stdout.write("M12 回归：场景 %d 组，断言 %d 项，失败 %d 项\n"
                     % (STATS["scenarios"], STATS["assertions"],
                        STATS["failures"]))
    for line in FAILURES:
        sys.stdout.write("  失败：%s\n" % line)
    return 0 if STATS["failures"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
