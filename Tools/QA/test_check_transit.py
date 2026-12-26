#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M10 公交站表与步行距离校验器的自动回归。

所有改写只发生在 tempfile.mkdtemp 建立的临时副本里；两份正式输入只读，
运行前后核对 SHA-256 不变。临时副本由本程序自行清理，不触碰他人或历史临时文件。

正例对照说明：交接基线里 checks.stopRows[ST4].cap 与 stops[ST4].cap 不一致，
检查器按规则判为 ERROR。为了让正例场景有可判定的无错对照，本程序在临时副本里
把该行 cap 对齐到源站点（只改临时副本，正式输入不动），并另行断言正式基线本身
仍以这一条差异失败。

退出码：0 表示全部场景按预期（含检查器的预期失败）；非 0 表示有断言失败。
"""

import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
CHECKER = HERE / "check_transit.py"
REPO_ROOT = HERE.parents[1]
REL_ORIGINAL = "ArtPreviews/MapDesign/地图摆放数据.json"
REL_FULL = "Docs/地图数据-20261226/地图摆放数据-修订后完整版-20261226.json"
BOTH = (REL_ORIGINAL, REL_FULL)


def sha256_of(path):
    h = hashlib.sha256()
    with open(str(path), "rb") as fh:
        while True:
            chunk = fh.read(1 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def run_checker(root=None, extra=()):
    cmd = [sys.executable, "-X", "utf8", str(CHECKER)]
    if root is not None:
        cmd += ["--root", str(root)]
    cmd += list(extra)
    proc = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    return proc.returncode, proc.stdout.decode("utf-8", "replace")


class Fixture(object):
    def __init__(self, base, name, rels=BOTH):
        self.root = Path(base) / name
        self.paths = {}
        self.data = {}
        for rel in rels:
            dst = self.root / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(str(REPO_ROOT / rel), str(dst))
            self.paths[rel] = dst
            self.data[rel] = json.loads(dst.read_text(encoding="utf-8"))

    def align_st4_cap(self):
        for rel in self.data:
            src = next(s for s in self.data[rel]["stops"] if s["id"] == "ST4")
            row = next(r for r in self.data[rel]["checks"]["stopRows"]
                       if r["id"] == "ST4")
            row["cap"] = src["cap"]

    def _dump(self, obj, kw):
        opts = {"ensure_ascii": False}
        opts.update(kw)
        return json.dumps(obj, **opts)

    def save(self, **kw):
        for rel in self.data:
            self.paths[rel].write_text(self._dump(self.data[rel], kw),
                                       encoding="utf-8")

    def save_one(self, rel, **kw):
        self.paths[rel].write_text(self._dump(self.data[rel], kw),
                                   encoding="utf-8")

    def write_raw(self, rel, text):
        self.paths[rel].write_text(text, encoding="utf-8")


def far_stop(d, sid):
    return next(s for s in d["far"]["stops"] if s["id"] == sid)


def far_row(d, sid):
    return next(r for r in d["farChecks"]["stopRows"] if r["id"] == sid)


def north_stop(d, sid):
    return next(s for s in d["stops"] if s["id"] == sid)


def north_row(d, sid):
    return next(r for r in d["checks"]["stopRows"] if r["id"] == sid)


def far_bld(d, bid):
    return next(b for b in d["far"]["buildings"] if b["id"] == bid)


class Suite(object):
    def __init__(self, base):
        self.base = base
        self.records = []
        self.failed = 0
        self.cases = []

    def expect(self, case, label, cond, detail=""):
        if not cond:
            self.failed += 1
        if case not in self.cases:
            self.cases.append(case)
        self.records.append((case, label, bool(cond), detail))

    def run(self, case, fixture, expect_code, must=(), must_not=(),
            count_error=None):
        root = fixture.root if fixture is not None else None
        code, out = run_checker(root)
        self.expect(case, "退出码 %d" % expect_code, code == expect_code,
                    "实际 %d" % code)
        for s in must:
            self.expect(case, "含诊断 %s" % s, s in out, "")
        for s in must_not:
            self.expect(case, "不含诊断 %s" % s, s not in out, "")
        if count_error is not None:
            n = out.count("[ERROR]")
            self.expect(case, "ERROR 条数 %d" % count_error, n == count_error,
                        "实际 %d" % n)
        return code, out


def aligned(s, name):
    fx = Fixture(s.base, name)
    fx.align_st4_cap()
    fx.save()
    return fx


def mutate(fx, fn):
    """同一改写同时施加到两份输入。"""
    for rel in BOTH:
        fn(fx.data[rel])
    fx.save()


# ---------------------------------------------------------------- 正例

def case_baseline_repeat(s):
    code1, out1 = s.run("正例/真实基线重复运行(1)", None, 1,
                        must=("字段=checks.stopRows[ST4].cap",
                              "轴向总长（复算）= 65000 cm",
                              "本输入实算距离值 = 88 项",
                              "合法调头重复",
                              "y=-8350", "（沿 x 行进）"),
                        count_error=2)
    code2, out2 = s.run("正例/真实基线重复运行(2)", None, 1,
                        must=("字段=checks.stopRows[ST4].cap",), count_error=2)
    s.expect("正例/真实基线重复运行", "两次运行输出完全一致", out1 == out2, "")


def case_copy_and_control(s):
    fx = Fixture(s.base, "pos-copy-unaligned")
    s.run("正例/副本根目录未对齐", fx, 1,
          must=("字段=checks.stopRows[ST4].cap",), count_error=2)
    fx2 = aligned(s, "pos-control")
    s.run("正例/无错对照", fx2, 0, must=("ERROR 0 项", "结论：通过"),
          count_error=0)


def case_reformat(s):
    fx = aligned(s, "pos-reformat")
    fx.save_one(REL_ORIGINAL, indent=4, sort_keys=True, ensure_ascii=True)
    fx.save_one(REL_FULL, separators=(",", ":"), ensure_ascii=False)
    for rel in BOTH:
        with open(str(fx.paths[rel]), "a", encoding="utf-8") as fh:
            fh.write("\n\n   \n")
    s.run("正例/纯 JSON 排版变化", fx, 0, must=("ERROR 0 项",), count_error=0)


def case_tie_swap(s):
    fx = aligned(s, "pos-tie")

    def fn(d):
        near = north_row(d, "ST5")["near"]
        near[0], near[1] = near[1], near[0]

    mutate(fx, fn)
    s.run("正例/同分目标交换", fx, 0, must=("ERROR 0 项",), count_error=0)


def case_legal_turnaround(s):
    fx = aligned(s, "pos-turnaround")

    def fn(d):
        d["far"]["route"].insert(1, [0, -8350])

    mutate(fx, fn)
    code, out = s.run("正例/合法调头重复与冗余顶点", fx, 0,
                      must=("ERROR 0 项", "轴向总长（复算）= 65000 cm",
                            "合法调头重复"),
                      count_error=0)
    s.expect("正例/合法调头重复与冗余顶点", "三处合法调头",
             ("ST15(E->W)" in out and "ST12(W->E)" in out
              and "ST16(E->W)" in out), "")


def case_shuffle(s):
    fx = aligned(s, "pos-shuffle")

    def fn(d):
        d["far"]["stops"].reverse()
        d["farChecks"]["stopRows"].reverse()
        d["stops"].reverse()
        d["checks"]["stopRows"].reverse()

    mutate(fx, fn)
    s.run("正例/源列表顺序打乱", fx, 0, must=("ERROR 0 项",), count_error=0)


# ---------------------------------------------------------------- 站表

def case_dup_id(s):
    fx = aligned(s, "st-dup")

    def fn(d):
        d["far"]["stops"].append(dict(far_stop(d, "ST10")))

    mutate(fx, fn)
    s.run("站表/重复编号", fx, 1, must=("重复编号", "字段=far.stops.id"))


def case_missing_row(s):
    fx = aligned(s, "st-missing")

    def fn(d):
        d["farChecks"]["stopRows"] = [r for r in d["farChecks"]["stopRows"]
                                      if r["id"] != "ST12"]

    mutate(fx, fn)
    s.run("站表/缺一行", fx, 1, must=("缺行", "目标=ST12"))


def case_plat_off(s):
    fx = aligned(s, "st-plat")

    def fn(d):
        far_row(d, "ST10")["plat"][0] = -1801

    mutate(fx, fn)
    s.run("站表/站台中心偏 1 cm", fx, 1,
          must=("中心不符", "字段=farChecks.stopRows[ST10].plat"))


def case_cross_shift(s):
    fx = aligned(s, "st-cross")

    def fn(d):
        far_row(d, "ST10")["cross"] = [-1580, -1270, -8500, -7900]

    mutate(fx, fn)
    s.run("站表/斑马线边界偏移", fx, 1,
          must=("矩形不符", "字段=farChecks.stopRows[ST10].cross"))


def case_zero_width(s):
    fx = aligned(s, "st-zero")

    def fn(d):
        b = far_stop(d, "ST10")["bay"]
        b["x1"] = b["x0"]

    mutate(fx, fn)
    s.run("站表/矩形宽度为零", fx, 1,
          must=("矩形非法", "字段=far.stops[ST10].bay"))


def case_wrong_bank(s):
    fx = aligned(s, "st-bank")

    def fn(d):
        d["checks"]["stopRows"].append(dict(far_row(d, "ST10")))

    mutate(fx, fn)
    s.run("站表/错岸", fx, 1, must=("错岸", "目标=ST10"))


def case_single_file(s):
    fx = aligned(s, "st-single")
    north_stop(fx.data[REL_ORIGINAL], "ST1")["name"] = "码头站（只改原图）"
    fx.save()
    s.run("站表/只改一份输入", fx, 1,
          must=("字段不符", "输入字段不一致", "字段=checks.stopRows[ST1].name"))


# ---------------------------------------------------------------- 步行

def case_dist_off(s):
    fx = aligned(s, "wk-dist")

    def fn(d):
        far_row(d, "ST9")["near"][0]["up"] = 2121

    mutate(fx, fn)
    s.run("步行/只改一个距离 1 cm", fx, 1,
          must=("距离偏差", "字段=farChecks.stopRows[ST9].near[M03].up"))


def case_swap_updown(s):
    fx = aligned(s, "wk-swap")

    def fn(d):
        n = far_row(d, "ST9")["near"][0]
        n["up"], n["down"] = n["down"], n["up"]

    mutate(fx, fn)
    s.run("步行/交换不同的 up/down", fx, 1,
          must=("方向颠倒", "字段=farChecks.stopRows[ST9].near[M03]"))


def case_door_moved(s):
    fx = aligned(s, "wk-door")

    def fn(d):
        far_bld(d, "D01")["door"] = [-3950, -7000]

    mutate(fx, fn)
    s.run("步行/门点移动未刷新", fx, 1,
          must=("距离偏差", "字段=farChecks.stopRows[ST9].near[D01].up"))


def case_near_replaced(s):
    fx = aligned(s, "wk-replace")

    def fn(d):
        far_row(d, "ST9")["near"][2] = {"id": "D04", "name": "江湾泵房",
                                        "up": 2510, "down": 3450}

    mutate(fx, fn)
    s.run("步行/遗漏近目标换远目标", fx, 1,
          must=("选错目标", "漏选目标", "字段=farChecks.stopRows[ST9].near[D04]"))


def case_dup_target(s):
    fx = aligned(s, "wk-duptarget")

    def fn(d):
        near = far_row(d, "ST9")["near"]
        near[1] = dict(near[0])

    mutate(fx, fn)
    s.run("步行/重复目标", fx, 1,
          must=("重复目标", "字段=farChecks.stopRows[ST9].near[M03]"))


def case_near_short(s):
    fx = aligned(s, "wk-short")

    def fn(d):
        r = far_row(d, "ST9")
        r["near"] = r["near"][:3]

    mutate(fx, fn)
    s.run("步行/漏项", fx, 1, must=("目标数不符", "漏选目标"))


# ---------------------------------------------------------------- 线路

def case_order_swap(s):
    fx = aligned(s, "rt-swap")

    def fn(d):
        o = d["far"]["stopOrder"]
        o[5], o[6] = o[6], o[5]

    mutate(fx, fn)
    s.run("线路/停靠次数不变但交换两个不同站", fx, 1,
          must=("错序", "字段=far.stopOrder[5]"))


def case_missing_return(s):
    fx = aligned(s, "rt-noreturn")

    def fn(d):
        d["far"]["stopOrder"] = d["far"]["stopOrder"][:15]

    mutate(fx, fn)
    s.run("线路/漏掉回程", fx, 1, must=("漏停", "目标=ST9"))


def case_st17_pk2(s):
    fx = aligned(s, "rt-pk2")

    def fn(d):
        far_stop(d, "ST17")["bay"]["x0"] = 2400
        far_row(d, "ST17")["bay"][0] = 2400

    mutate(fx, fn)
    s.run("线路/ST17 侵入 PK2", fx, 1,
          must=("PK2 侵入", "字段=far.stops[ST17].bay"))


def case_l3_st17(s):
    fx = aligned(s, "rt-l3")

    def fn(d):
        d["crossLine"]["stops"].append("ST17")

    mutate(fx, fn)
    s.run("线路/L3 误加 ST17", fx, 1,
          must=("L3 误增站", "L3 停靠点不可达"))


def case_route_through_building(s):
    fx = aligned(s, "rt-building")

    def fn(d):
        far_bld(d, "D05")["y1"] = -8000

    mutate(fx, fn)
    s.run("线路/路线穿过建筑占地", fx, 1,
          must=("路线穿过建筑", "目标=对岸线"))


def case_route_len(s):
    fx = aligned(s, "rt-len")

    def fn(d):
        d["far"]["route"][1] = [8300, -8350]

    mutate(fx, fn)
    s.run("线路/路线总长改动", fx, 1, must=("路线总长不符", "字段=far.route"))


# ---------------------------------------------------------------- 输入

def case_missing_file(s):
    fx = Fixture(s.base, "in-missing", rels=(REL_ORIGINAL,))
    s.run("输入/缺文件", fx, 2)


def case_bad_json(s):
    fx = aligned(s, "in-badjson")
    fx.write_raw(REL_ORIGINAL, "{ 这不是 JSON")
    s.run("输入/非法 JSON", fx, 2)


def case_unknown_arg(s):
    code, out = run_checker(None, extra=("--bogus",))
    s.expect("输入/未知参数", "退出码 2", code == 2, "实际 %d" % code)


def case_missing_root(s):
    code, out = run_checker(Path(s.base) / "no-such-root")
    s.expect("输入/根目录不存在", "退出码 2", code == 2, "实际 %d" % code)


CASES = (
    case_baseline_repeat, case_copy_and_control, case_reformat, case_tie_swap,
    case_legal_turnaround, case_shuffle,
    case_dup_id, case_missing_row, case_plat_off, case_cross_shift,
    case_zero_width, case_wrong_bank, case_single_file,
    case_dist_off, case_swap_updown, case_door_moved, case_near_replaced,
    case_dup_target, case_near_short,
    case_order_swap, case_missing_return, case_st17_pk2, case_l3_st17, case_route_through_building,
    case_route_len,
    case_missing_file, case_bad_json, case_unknown_arg, case_missing_root,
)


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8")
        sys.stderr.reconfigure(encoding="utf-8")
    except Exception:
        pass

    sys.stdout.write("==== M10 公交站表与步行距离校验器回归 ====\n")
    if not CHECKER.is_file():
        sys.stderr.write("找不到检查器：%s\n" % CHECKER)
        return 2
    for rel in BOTH:
        if not (REPO_ROOT / rel).is_file():
            sys.stderr.write("找不到正式输入：%s\n" % (REPO_ROOT / rel))
            return 2

    before = dict((rel, sha256_of(REPO_ROOT / rel)) for rel in BOTH)
    tmp = tempfile.mkdtemp(prefix="m10-transit-test-")
    s = Suite(tmp)
    cleanup = "未执行"
    try:
        for fn in CASES:
            fn(s)
        after = dict((rel, sha256_of(REPO_ROOT / rel)) for rel in BOTH)
        for rel in BOTH:
            s.expect("正式输入", "%s SHA-256 不变" % rel, before[rel] == after[rel],
                     "%s -> %s" % (before[rel], after[rel]))
    finally:
        try:
            shutil.rmtree(tmp)
            cleanup = "已清理 %s" % tmp
        except OSError as exc:
            cleanup = "清理失败 %s（%s）" % (tmp, exc)

    for (case, label, ok, detail) in s.records:
        sys.stdout.write("[%s] %s | %s%s\n"
                         % ("OK" if ok else "FAIL", case, label,
                            (" | " + detail) if detail else ""))

    sys.stdout.write("==== 汇总 ====\n")
    sys.stdout.write("场景 %d 组，断言 %d 项，失败 %d 项\n"
                     % (len(s.cases), len(s.records), s.failed))
    sys.stdout.write("临时副本：%s\n" % cleanup)
    sha_ok = all(ok for (case, label, ok, detail) in s.records
                if case == "正式输入")
    sys.stdout.write("正式输入 SHA-256：%s\n"
                     % ("未变" if sha_ok else "已变"))
    sys.stdout.write("结论：%s\n" % ("全部按预期" if s.failed == 0 else "有断言失败"))
    sys.stdout.write("退出码：%d\n" % (0 if s.failed == 0 else 1))
    return 0 if s.failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
