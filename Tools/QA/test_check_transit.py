#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M11 公交站表与步行距离校验器的自动回归。

所有改写只发生在 tempfile.mkdtemp 建立的临时副本里；两份正式输入只读，
运行前后核对并打印 SHA-256。临时副本由本程序自行清理，不触碰他人或历史临时文件。

场景分三类：
  1. 正式输入检查：当前工作区的最新正式数据应返回 0 且没有 ERROR。
  2. 干净对照：临时副本里把 checks.stopRows[ST4].cap 对齐到源站点后应返回 0。
  3. ST4 历史反例：既读 Git 里的历史基线，也在临时副本里明确构造源 8 人、行 6 人。

断言不只看退出码：逐项核对 ERROR 的种类、文件、目标与字段，并要求没有 Python 异常栈。

退出码：0 表示全部场景按预期（含检查器的预期失败）；非 0 表示有断言失败。
"""

import hashlib
import json
import re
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
BASELINE_COMMIT = "b8f6e64d387184e4bffa449c50ff9b792d7f8561"
CAP8 = "候车 8 人；车位 1 公交（北岸线 + 跨江线共用，错峰停靠）+ 1 三轮"
CAP6 = "候车 6 人；车位 1 公交 + 1 三轮"
ITEM_RE = re.compile(r"^\[(ERROR|WARN|说明)\] (.*?) \| 文件=(.*?) \| 目标=(.*?) \| 字段=(.*?)$")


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


def parse_items(out):
    items = []
    for line in out.splitlines():
        m = ITEM_RE.match(line.strip())
        if m:
            items.append(m.groups())
    return items


def items_of(out, level):
    return set((k, f, t, fld) for (lv, k, f, t, fld) in parse_items(out)
               if lv == level)


def error_set(out):
    return items_of(out, "ERROR")


def warn_set(out):
    return items_of(out, "WARN")


def git_path():
    return shutil.which("git") or r"C:\Program Files\Git\cmd\git.exe"


def git_show(rel):
    """读取历史基线里的正式输入；失败时返回 (None, 原因)。"""
    proc = subprocess.run([git_path(), "-C", str(REPO_ROOT), "show",
                           "%s:%s" % (BASELINE_COMMIT, rel)],
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if proc.returncode != 0:
        return None, proc.stderr.decode("utf-8", "replace").strip()
    return proc.stdout.decode("utf-8"), ""


class Fixture(object):
    def __init__(self, base, name, rels=BOTH, texts=None):
        self.root = Path(base) / name
        self.paths = {}
        self.data = {}
        for rel in rels:
            dst = self.root / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            if texts is not None and rel in texts:
                dst.write_text(texts[rel], encoding="utf-8")
            else:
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


def north_bld(d, bid):
    return next(b for b in d["buildings"] if b["id"] == bid)


def near_of(row, tid):
    return next(n for n in row["near"] if n.get("id") == tid)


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
            must_errors=(), must_not_errors=(), exact_errors=None,
            exact_warns=None, must_notes=(), must_kinds=()):
        root = fixture.root if fixture is not None else None
        code, out = run_checker(root)
        self.expect(case, "退出码 %d" % expect_code, code == expect_code,
                    "实际 %d" % code)
        self.expect(case, "无 Python 异常栈", "Traceback" not in out, "")
        for s in must:
            self.expect(case, "含输出 %s" % s, s in out, "")
        for s in must_not:
            self.expect(case, "不含输出 %s" % s, s not in out, "")
        errs = error_set(out)
        for it in must_errors:
            self.expect(case, "含错误 %s" % (it,), it in errs,
                        "实际 %d 项" % len(errs))
        for it in must_not_errors:
            self.expect(case, "不含错误 %s" % (it,), it not in errs, "")
        kinds = set(k for (k, f, t, fld) in errs)
        for k in must_kinds:
            self.expect(case, "含错误种类 %s" % k, k in kinds,
                        "实际种类 %s" % sorted(kinds))
        notes = items_of(out, "说明")
        for it in must_notes:
            self.expect(case, "含说明 %s" % (it,), it in notes,
                        "实际 %d 项" % len(notes))
        if exact_errors is not None:
            want = set(exact_errors)
            self.expect(case, "错误集合精确匹配 %d 项" % len(want), errs == want,
                        "多出 %s；缺少 %s" % (sorted(errs - want),
                                          sorted(want - errs)))
        if exact_warns is not None:
            got = warn_set(out)
            want = set(exact_warns)
            self.expect(case, "待裁定集合精确匹配 %d 项" % len(want), got == want,
                        "多出 %s；缺少 %s" % (sorted(got - want),
                                          sorted(want - got)))
        return code, out


def aligned(s, name):
    fx = Fixture(s.base, name)
    fx.align_st4_cap()
    fx.save()
    return fx


def mutate(fx, fn, rels=BOTH):
    """同一改写同时施加到指定输入（默认两份）。"""
    for rel in rels:
        fn(fx.data[rel])
    fx.save()


# ---------------------------------------------------------------- 正式输入与历史基线

def case_official_current(s):
    code1, out1 = s.run("正式输入/最新正式数据", None, 0,
                        must=("轴向总长（复算）= 65000 cm",
                              "本输入实算距离值 = 88 项",
                              "合法调头重复", "结论：通过",
                              "已确认落点显示名", "班距口径已确认"),
                        exact_errors=(), exact_warns=())
    code2, out2 = run_checker(None)
    s.expect("正式输入/最新正式数据", "两次运行输出完全一致", out1 == out2, "")


def case_history_baseline(s):
    texts = {}
    for rel in BOTH:
        text, err = git_show(rel)
        if text is None:
            s.expect("历史基线/Git 读取",
                     "读取 %s @ %s" % (rel, BASELINE_COMMIT[:7]), False, err)
            return
        texts[rel] = text
    fx = Fixture(s.base, "hist-git", texts=texts)
    s.run("历史基线/Git b8f6e64", fx, 1,
          must=("字段=checks.stopRows[ST4].cap",),
          exact_errors=(
              ("字段不符", REL_ORIGINAL, "ST4", "checks.stopRows[ST4].cap"),
              ("字段不符", REL_FULL, "ST4", "checks.stopRows[ST4].cap"),
          ))


def case_history_constructed(s):
    fx = Fixture(s.base, "hist-built")

    def fn(d):
        north_stop(d, "ST4")["cap"] = CAP8
        north_row(d, "ST4")["cap"] = CAP6

    mutate(fx, fn)
    s.run("历史反例/副本内构造源 8 人行 6 人", fx, 1,
          must=("字段=checks.stopRows[ST4].cap",),
          exact_errors=(
              ("字段不符", REL_ORIGINAL, "ST4", "checks.stopRows[ST4].cap"),
              ("字段不符", REL_FULL, "ST4", "checks.stopRows[ST4].cap"),
          ))

    fx2 = Fixture(s.base, "hist-built-aligned")

    def fn2(d):
        north_stop(d, "ST4")["cap"] = CAP8
        north_row(d, "ST4")["cap"] = CAP8

    mutate(fx2, fn2)
    s.run("历史反例/对齐后的正例", fx2, 0, must=("结论：通过",), exact_errors=())


# ---------------------------------------------------------------- 正例

def case_control(s):
    fx = aligned(s, "pos-control")
    s.run("干净对照/无错对照", fx, 0, must=("结论：通过",), exact_errors=())


def case_reformat(s):
    fx = aligned(s, "pos-reformat")
    fx.save_one(REL_ORIGINAL, indent=4, sort_keys=True, ensure_ascii=True)
    fx.save_one(REL_FULL, separators=(",", ":"), ensure_ascii=False)
    for rel in BOTH:
        with open(str(fx.paths[rel]), "a", encoding="utf-8") as fh:
            fh.write("\n\n   \n")
    s.run("正例/纯 JSON 排版变化", fx, 0, exact_errors=())


def case_tie_swap(s):
    fx = aligned(s, "pos-tie")

    def fn(d):
        near = north_row(d, "ST5")["near"]
        near[0], near[1] = near[1], near[0]

    mutate(fx, fn)
    s.run("正例/同分目标交换", fx, 0, exact_errors=())


def case_legal_turnaround(s):
    fx = aligned(s, "pos-turnaround")

    def fn(d):
        d["far"]["route"].insert(1, [0, -8350])

    mutate(fx, fn)
    code, out = s.run("正例/合法调头重复与冗余顶点", fx, 0,
                      must=("轴向总长（复算）= 65000 cm", "合法调头重复"),
                      exact_errors=())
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
    s.run("正例/源列表顺序打乱", fx, 0, exact_errors=())


def case_non_transit_field(s):
    fx = aligned(s, "pos-nontransit")

    def fn(d):
        d["checks"]["maxWin"] = 999
        d["farChecks"]["doorCheck"] = "非公交字段改动"

    mutate(fx, fn)
    s.run("正例/非公交字段变化", fx, 0, exact_errors=())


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
    s.run("线路/L3 误加 ST17", fx, 1, must=("L3 误增站", "L3 停靠点不可达"))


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


# ---------------------------------------------------------------- M11 返修项

def case_m11_version(s):
    fx = aligned(s, "m11-01a")
    mutate(fx, lambda d: d["meta"].__setitem__("version", "v2"))
    s.run("M11-01a/版本改 v2", fx, 1,
          exact_errors=(("版本不符", REL_ORIGINAL, "整份输入", "meta.version"),
                        ("版本不符", REL_FULL, "整份输入", "meta.version")))

    fx = aligned(s, "m11-01b")
    mutate(fx, lambda d: d["meta"].pop("version"))
    s.run("M11-01b/删除版本", fx, 1,
          exact_errors=(("输入字段缺失", REL_ORIGINAL, "整份输入",
                         "meta.version"),
                        ("输入字段缺失", REL_FULL, "整份输入", "meta.version")))


def case_m11_stop_count(s):
    fx = aligned(s, "m11-02a")
    mutate(fx, lambda d: d["checks"].pop("stops"))
    s.run("M11-02a/删除 checks.stops", fx, 1,
          exact_errors=(("输入字段缺失", REL_ORIGINAL, "北岸", "checks.stops"),
                        ("输入字段缺失", REL_FULL, "北岸", "checks.stops")))

    fx = aligned(s, "m11-02b")
    mutate(fx, lambda d: d["farChecks"].pop("stops"))
    s.run("M11-02b/删除 farChecks.stops", fx, 1,
          exact_errors=(("输入字段缺失", REL_ORIGINAL, "对岸", "farChecks.stops"),
                        ("输入字段缺失", REL_FULL, "对岸", "farChecks.stops")))


def case_m11_id_set(s):
    fx = aligned(s, "m11-03")

    def fn(d):
        north_stop(d, "ST0")["id"] = "ST99"
        north_row(d, "ST0")["id"] = "ST99"

    mutate(fx, fn)
    s.run("M11-03/北岸 ST0 改 ST99", fx, 1,
          must_errors=(
              ("站点编号缺失", REL_ORIGINAL, "ST0", "stops"),
              ("站点编号缺失", REL_ORIGINAL, "ST0", "checks.stopRows"),
              ("站点编号多余", REL_ORIGINAL, "ST99", "stops.id"),
              ("站点编号多余", REL_ORIGINAL, "ST99", "checks.stopRows.id"),
              ("站点编号缺失", REL_FULL, "ST0", "stops"),
              ("站点编号缺失", REL_FULL, "ST0", "checks.stopRows"),
              ("站点编号多余", REL_FULL, "ST99", "stops.id"),
              ("站点编号多余", REL_FULL, "ST99", "checks.stopRows.id"),
          ))


def case_m11_missing_fields(s):
    for key, tag in (("cap", "04a"), ("name", "04b"), ("tier", "04c")):
        fx = aligned(s, "m11-" + tag)

        def fn(d, key=key):
            north_stop(d, "ST0").pop(key)
            north_row(d, "ST0").pop(key)

        mutate(fx, fn)
        s.run("M11-%s/ST0 源与表同时删除 %s" % (tag, key), fx, 1,
              exact_errors=(
                  ("输入字段缺失", REL_ORIGINAL, "ST0", "stops[ST0]." + key),
                  ("输入字段缺失", REL_ORIGINAL, "ST0",
                   "checks.stopRows[ST0]." + key),
                  ("输入字段缺失", REL_FULL, "ST0", "stops[ST0]." + key),
                  ("输入字段缺失", REL_FULL, "ST0",
                   "checks.stopRows[ST0]." + key),
              ))


def case_m11_side(s):
    fx = aligned(s, "m11-05")

    def fn(d):
        far_stop(d, "ST9").pop("side")
        far_row(d, "ST9").pop("side")

    mutate(fx, fn)
    s.run("M11-05/对岸 ST9 源与表同时删除 side", fx, 1,
          exact_errors=(
              ("输入字段缺失", REL_ORIGINAL, "ST9", "far.stops[ST9].side"),
              ("输入字段缺失", REL_ORIGINAL, "ST9",
               "farChecks.stopRows[ST9].side"),
              ("输入字段缺失", REL_FULL, "ST9", "far.stops[ST9].side"),
              ("输入字段缺失", REL_FULL, "ST9", "farChecks.stopRows[ST9].side"),
          ))


def case_m11_rect_missing(s):
    fx = aligned(s, "m11-06a")
    mutate(fx, lambda d: north_stop(d, "ST0")["plat"].pop("x1"))
    s.run("M11-06a/删除 ST0 plat.x1", fx, 1,
          must_errors=(("矩形非法", REL_ORIGINAL, "ST0", "stops[ST0].plat.x1"),
                       ("矩形非法", REL_FULL, "ST0", "stops[ST0].plat.x1")),
          must_notes=(("派生结果受阻", REL_ORIGINAL, "ST0", "stops[ST0]"),
                      ("派生结果受阻", REL_FULL, "ST0", "stops[ST0]")),
          must_not=("中心不符",))

    fx = aligned(s, "m11-06b")
    mutate(fx, lambda d: north_stop(d, "ST0")["plat"].__setitem__("x1", None))
    s.run("M11-06b/ST0 plat.x1 设为 null", fx, 1,
          must_errors=(("矩形非法", REL_ORIGINAL, "ST0", "stops[ST0].plat.x1"),
                       ("矩形非法", REL_FULL, "ST0", "stops[ST0].plat.x1")),
          must_notes=(("派生结果受阻", REL_ORIGINAL, "ST0", "stops[ST0]"),
                      ("派生结果受阻", REL_FULL, "ST0", "stops[ST0]")),
          must_not=("中心不符",))


def case_m11_rect_type(s):
    fx = aligned(s, "m11-07")
    mutate(fx, lambda d: far_stop(d, "ST17")["plat"].__setitem__("x1", "x"))
    s.run("M11-07/ST17 plat.x1 改字符串", fx, 1,
          exact_errors=(
              ("矩形非法", REL_ORIGINAL, "ST17", "far.stops[ST17].plat.x1"),
              ("矩形非法", REL_ORIGINAL, "ST17", "far.stops[ST17].plat"),
              ("目标数不符", REL_ORIGINAL, "步行距离", "checks/farChecks.stopRows"),
              ("矩形非法", REL_FULL, "ST17", "far.stops[ST17].plat.x1"),
              ("矩形非法", REL_FULL, "ST17", "far.stops[ST17].plat"),
              ("目标数不符", REL_FULL, "步行距离", "checks/farChecks.stopRows"),
          ),
          must_notes=(("派生结果受阻", REL_ORIGINAL, "ST17", "far.stops[ST17]"),
                      ("派生结果受阻", REL_FULL, "ST17", "far.stops[ST17]")),
          must_not=("中心不符",))


def case_m11_buses(s):
    fx = aligned(s, "m11-08")
    mutate(fx, lambda d: d["farChecks"].__setitem__("buses", 0))
    s.run("M11-08/车辆数改 0", fx, 1,
          must=("轴向总长（复算）= 65000 cm",),
          exact_errors=(("车辆数非法", REL_ORIGINAL, "对岸线", "farChecks.buses"),
                        ("车辆数非法", REL_FULL, "对岸线", "farChecks.buses")),
          must_notes=(("派生结果受阻", REL_ORIGINAL, "对岸线", "farChecks.interval"),
                      ("派生结果受阻", REL_FULL, "对岸线", "farChecks.interval")),
          must_not=("班距估算不符",))


def case_m11_extra_candidate(s):
    fx = aligned(s, "m11-09")

    def fn(d):
        d["buildings"].append({"id": "B98", "name": "临时", "tier": 1,
                               "door": [-2910, 1798]})

    mutate(fx, fn)
    s.run("M11-09/追加同层非指定候选 B98", fx, 0,
          must=("结论：通过",), exact_errors=())


def case_m11_candidate_scope(s):
    fx = aligned(s, "m11-cand-missing")

    def fn(d):
        d["buildings"] = [b for b in d["buildings"] if b.get("id") != "B09"]

    mutate(fx, fn)
    s.run("M11-候选/指定候选 B09 缺失", fx, 1,
          must_errors=(("候选目标缺失", REL_ORIGINAL, "ST5", "buildings[B09]"),
                       ("候选目标缺失", REL_ORIGINAL, "ST6", "buildings[B09]"),
                       ("候选目标缺失", REL_FULL, "ST5", "buildings[B09]"),
                       ("候选目标缺失", REL_FULL, "ST6", "buildings[B09]")))

    fx = aligned(s, "m11-cand-door")

    def fn2(d):
        north_bld(d, "B10")["door"] = None

    mutate(fx, fn2)
    s.run("M11-候选/指定候选 B10 门点为 null", fx, 1,
          must_errors=(("候选门点缺失", REL_ORIGINAL, "ST5", "buildings[B10].door"),
                       ("候选门点缺失", REL_ORIGINAL, "ST6", "buildings[B10].door"),
                       ("候选门点缺失", REL_FULL, "ST5", "buildings[B10].door"),
                       ("候选门点缺失", REL_FULL, "ST6", "buildings[B10].door")))


def case_m11_single_input(s):
    fx = aligned(s, "m11-single-version")
    fx.data[REL_ORIGINAL]["meta"]["version"] = "v2"
    fx.save()
    s.run("M11-变体/只改底图版本", fx, 1,
          exact_errors=(
              ("版本不符", REL_ORIGINAL, "整份输入", "meta.version"),
              ("输入字段不一致", REL_FULL, "两份输入比较", ".meta.version"),
          ))

    fx = aligned(s, "m11-single-buses")
    fx.data[REL_FULL]["farChecks"]["buses"] = 0
    fx.save()
    s.run("M11-变体/只改完整版车辆数", fx, 1,
          exact_errors=(
              ("车辆数非法", REL_FULL, "对岸线", "farChecks.buses"),
              ("输入字段不一致", REL_FULL, "两份输入比较", ".farChecks.buses"),
          ))


def case_m11_single_input_more(s):
    """其余返修项各只改一份输入，必须同时保留本文件诊断与跨文件差异诊断。"""
    fx = aligned(s, "m11-single-id")

    def f03(d):
        north_stop(d, "ST0")["id"] = "ST99"
        north_row(d, "ST0")["id"] = "ST99"

    mutate(fx, f03, rels=(REL_ORIGINAL,))
    s.run("M11-变体/只改底图编号", fx, 1,
          must_errors=(("站点编号缺失", REL_ORIGINAL, "ST0", "stops"),
                       ("站点编号多余", REL_ORIGINAL, "ST99", "stops.id")),
          must_kinds=("输入字段不一致",))

    fx = aligned(s, "m11-single-cap")

    def f04(d):
        north_stop(d, "ST0").pop("cap")
        north_row(d, "ST0").pop("cap")

    mutate(fx, f04, rels=(REL_ORIGINAL,))
    s.run("M11-变体/只改底图 cap", fx, 1,
          must_errors=(("输入字段缺失", REL_ORIGINAL, "ST0", "stops[ST0].cap"),
                       ("输入字段缺失", REL_ORIGINAL, "ST0",
                        "checks.stopRows[ST0].cap")),
          must_kinds=("输入字段不一致",))

    fx = aligned(s, "m11-single-side")

    def f05(d):
        far_stop(d, "ST9").pop("side")
        far_row(d, "ST9").pop("side")

    mutate(fx, f05, rels=(REL_ORIGINAL,))
    s.run("M11-变体/只改底图 side", fx, 1,
          must_errors=(("输入字段缺失", REL_ORIGINAL, "ST9", "far.stops[ST9].side"),
                       ("输入字段缺失", REL_ORIGINAL, "ST9",
                        "farChecks.stopRows[ST9].side")),
          must_kinds=("输入字段不一致",))

    fx = aligned(s, "m11-single-rect")
    mutate(fx, lambda d: north_stop(d, "ST0")["plat"].pop("x1"),
           rels=(REL_ORIGINAL,))
    s.run("M11-变体/只改底图矩形", fx, 1,
          must_errors=(("矩形非法", REL_ORIGINAL, "ST0", "stops[ST0].plat.x1"),),
          must_kinds=("输入字段不一致",))

    fx = aligned(s, "m11-single-b98")
    mutate(fx, lambda d: d["buildings"].append(
        {"id": "B98", "name": "临时", "tier": 1, "door": [-2910, 1798]}),
        rels=(REL_ORIGINAL,))
    s.run("M11-变体/只改底图追加 B98", fx, 1,
          must_kinds=("输入字段不一致",),
          must_not=("漏选目标", "选错目标"))


def case_m11_combined_deletion(s):
    """两岸、源与表同时缺字段时仍须分别报出，不得互相抵消。"""
    fx = aligned(s, "m11-combined-stops")

    def fn(d):
        d["checks"].pop("stops")
        d["farChecks"].pop("stops")

    mutate(fx, fn)
    s.run("M11-合并/同时删除 checks.stops 与 farChecks.stops", fx, 1,
          exact_errors=(
              ("输入字段缺失", REL_ORIGINAL, "北岸", "checks.stops"),
              ("输入字段缺失", REL_ORIGINAL, "对岸", "farChecks.stops"),
              ("输入字段缺失", REL_FULL, "北岸", "checks.stops"),
              ("输入字段缺失", REL_FULL, "对岸", "farChecks.stops"),
          ))

    fx = aligned(s, "m11-combined-cap")

    def fn2(d):
        north_stop(d, "ST0").pop("cap")
        north_row(d, "ST0").pop("cap")
        far_stop(d, "ST9").pop("cap")
        far_row(d, "ST9").pop("cap")

    mutate(fx, fn2)
    s.run("M11-合并/两岸源与表同时删除 cap", fx, 1,
          exact_errors=(
              ("输入字段缺失", REL_ORIGINAL, "ST0", "stops[ST0].cap"),
              ("输入字段缺失", REL_ORIGINAL, "ST0", "checks.stopRows[ST0].cap"),
              ("输入字段缺失", REL_ORIGINAL, "ST9", "far.stops[ST9].cap"),
              ("输入字段缺失", REL_ORIGINAL, "ST9",
               "farChecks.stopRows[ST9].cap"),
              ("输入字段缺失", REL_FULL, "ST0", "stops[ST0].cap"),
              ("输入字段缺失", REL_FULL, "ST0", "checks.stopRows[ST0].cap"),
              ("输入字段缺失", REL_FULL, "ST9", "far.stops[ST9].cap"),
              ("输入字段缺失", REL_FULL, "ST9", "farChecks.stopRows[ST9].cap"),
          ))


def case_m11_two_errors(s):
    fx = aligned(s, "m11-two")

    def fn(d):
        d["meta"]["version"] = "v2"
        d["farChecks"]["buses"] = 0

    mutate(fx, fn)
    s.run("M11-并存/同一副本两项独立错误", fx, 1,
          exact_errors=(
              ("版本不符", REL_ORIGINAL, "整份输入", "meta.version"),
              ("车辆数非法", REL_ORIGINAL, "对岸线", "farChecks.buses"),
              ("版本不符", REL_FULL, "整份输入", "meta.version"),
              ("车辆数非法", REL_FULL, "对岸线", "farChecks.buses"),
          ))


def case_m11_confirmed_name(s):
    fx = aligned(s, "m11-name")

    def fn(d):
        near_of(north_row(d, "ST0"), "F02")["name"] = "无关名称"

    mutate(fx, fn)
    s.run("M11-显示名/已确认记录改为无关名称", fx, 1,
          exact_errors=(
              ("已确认显示名不符", REL_ORIGINAL, "ST0",
               "checks.stopRows[ST0].near[F02].name"),
              ("已确认显示名不符", REL_FULL, "ST0",
               "checks.stopRows[ST0].near[F02].name"),
          ))


# ---------------------------------------------------------------- 输入

def case_review_shapes(s):
    """错误隔离到相应文件和字段，保留另一份输入的有效诊断。"""
    fx = aligned(s, "review-root")
    fx.data[REL_ORIGINAL] = []
    fx.data[REL_FULL]["farChecks"]["buses"] = 0
    fx.save()
    s.run("复核/根节点非法且另一份车辆数错误", fx, 1,
          exact_errors=(("输入结构", REL_ORIGINAL, "整份输入", "<root>"),
                        ("车辆数非法", REL_FULL, "对岸线", "farChecks.buses"),
                        ("输入字段不一致", REL_FULL, "两份输入比较", "<root>")))

    fx = aligned(s, "review-buildings")
    for d in fx.data.values():
        d["buildings"] = d["far"]["buildings"] = 3
    fx.save()
    s.run("复核/两岸建筑数组类型错误", fx, 1, must_errors=[
        ("字段类型错误", rel, "建筑", field)
        for rel in BOTH for field in ("buildings", "far.buildings")])

    fx = aligned(s, "review-invalid-ids")
    for d in fx.data.values():
        d["far"]["stops"][0]["id"] = []
        far_row(d, "ST12")["near"][0]["id"] = {}
    fx.save()
    s.run("复核/站号与步行目标编号类型错误", fx, 1, must_errors=[
        ("输入字段缺失", rel, target, field) for rel in BOTH
        for target, field in (("对岸", "far.stops[0]"),
                              ("ST12", "farChecks.stopRows[ST12].near[0]"))])

    fx = aligned(s, "review-candidates")
    for d in fx.data.values():
        far = d["far"]
        far["buildings"][0]["id"] = {}
        far["pier"]["id"] = []
        far["fishing"]["id"] = None
        far["cableStation"]["id"] = 3
    fx.save()
    s.run("复核/候选编号不可用", fx, 1, must_errors=[
        ("候选编号非法", rel, target, "far." + source + ".id") for rel in BOTH
        for target, source in (("ST9", "buildings[0]"), ("ST9", "pier"),
                               ("ST9", "fishing"), ("ST11", "cableStation"))])

    fx = aligned(s, "review-types")
    for d in fx.data.values():
        for obj in (far_stop(d, "ST9"), far_row(d, "ST9")):
            obj.update(term=1, side=False, tier=0.5)
        north_stop(d, "ST0")["plat"]["x1"] = 10 ** 400
    fx.save()
    s.run("复核/类型、分数层级与超大整数", fx, 1, must_errors=[
        (kind, rel, "ST9", base + "[ST9]." + field)
        for rel in BOTH for base in ("far.stops", "farChecks.stopRows")
        for kind, field in (("字段类型错误", "term"), ("字段类型错误", "side"),
                            ("字段取值非法", "tier"))],
        must=("字段=stops[ST0].plat.x1",))

    fx = aligned(s, "review-rect")
    for d in fx.data.values():
        plat = far_stop(d, "ST10")["plat"]
        plat["x0"] = plat["x1"]
    fx.save()
    s.run("复核/零宽站台不得参与距离复算", fx, 1,
          must=("本输入实算距离值 = 80 项", "矩形非法"),
          must_not=("距离偏差", "中心不符"))


def case_review_comparison(s):
    for rel, missing, present in ((REL_ORIGINAL, "原图", "完整版"),
                                  (REL_FULL, "完整版", "原图")):
        fx = aligned(s, "review-direction-" + missing)
        d = fx.data[rel]
        del north_stop(d, "ST0")["cap"]
        d["buildings"].pop()
        d["far"]["route"].pop()
        fx.save()
        s.run("复核/缺项方向/" + missing, fx, 1,
              must=("期望: " + present + "存在该字段", "期望: " + present + "存在该元素",
                    "实际: " + missing + "缺失"),
              must_not=("实际: " + present + "缺失",),
              must_kinds=("输入字段不一致",))

    fx = aligned(s, "review-timing")
    mutate(fx, lambda d: d["farChecks"].update(
        timingNote="按 18 条有向记录计时，每次 7 秒，巡航 900 cm/s，4 车。"))
    s.run("复核/数字未变但计时口径改变", fx, 0, exact_errors=(),
          exact_warns=[("班距口径待复核", rel, "对岸线", "farChecks.timingNote")
                       for rel in BOTH])

    fx = aligned(s, "review-full-name")
    mutate(fx, lambda d: d["far"]["pier"].update(name="临时码头"))
    s.run("复核/落点显示名不掩盖场所改名", fx, 0, exact_errors=(),
          exact_warns=[("场所全名变化", rel, "ST9", "farChecks.stopRows[ST9].near[M03].name")
                       for rel in BOTH])

    fx = aligned(s, "review-gap")
    for d in fx.data.values():
        c5 = next(c for c in d["far"]["connectors"] if c["id"] == "C5")
        c5["y0"] += 1
    fx.save()
    s.run("复核/崖带不能填补连接道一厘米缺口", fx, 1,
          must=("未覆盖区间 [[-10200, -10199]]",),
          exact_errors=[("路段未覆盖", rel, "对岸线", field)
                        for rel in BOTH for field in ("far.route[3]", "far.route[13]")])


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
    case_official_current, case_history_baseline, case_history_constructed,
    case_control, case_reformat, case_tie_swap, case_legal_turnaround,
    case_shuffle, case_non_transit_field,
    case_dup_id, case_missing_row, case_plat_off, case_cross_shift,
    case_zero_width, case_wrong_bank, case_single_file,
    case_dist_off, case_swap_updown, case_door_moved, case_near_replaced,
    case_dup_target, case_near_short,
    case_order_swap, case_missing_return, case_st17_pk2, case_l3_st17,
    case_route_through_building, case_route_len,
    case_m11_version, case_m11_stop_count, case_m11_id_set,
    case_m11_missing_fields, case_m11_side, case_m11_rect_missing,
    case_m11_rect_type, case_m11_buses, case_m11_extra_candidate,
    case_m11_candidate_scope, case_m11_single_input,
    case_m11_single_input_more, case_m11_combined_deletion,
    case_m11_two_errors, case_m11_confirmed_name,
    case_review_shapes, case_review_comparison,
    case_missing_file, case_bad_json, case_unknown_arg, case_missing_root,
)


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8")
        sys.stderr.reconfigure(encoding="utf-8")
    except (AttributeError, ValueError, OSError):
        pass

    sys.stdout.write("==== M11 公交站表与步行距离校验器回归 ====\n")
    if not CHECKER.is_file():
        sys.stderr.write("找不到检查器：%s\n" % CHECKER)
        return 2
    for rel in BOTH:
        if not (REPO_ROOT / rel).is_file():
            sys.stderr.write("找不到正式输入：%s\n" % (REPO_ROOT / rel))
            return 2

    before = dict((rel, sha256_of(REPO_ROOT / rel)) for rel in BOTH)
    sys.stdout.write("正式输入 SHA-256（运行前）：\n")
    for rel in BOTH:
        sys.stdout.write("  %s  %s\n" % (before[rel], rel))

    tmp = tempfile.mkdtemp(prefix="m11-transit-test-")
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
    sys.stdout.write("正式输入 SHA-256（运行后）：%s\n"
                     % ("未变" if sha_ok else "已变"))
    for rel in BOTH:
        sys.stdout.write("  %s  %s\n" % (after[rel], rel))
    sys.stdout.write("结论：%s\n" % ("全部按预期" if s.failed == 0 else "有断言失败"))
    sys.stdout.write("退出码：%d\n" % (0 if s.failed == 0 else 1))
    return 0 if s.failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
