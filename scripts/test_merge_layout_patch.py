#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""M9 回归测试：合并脚本纠错与回归。

用法（仓库根目录一条命令）：
    python -X utf8 scripts/test_merge_layout_patch.py

约定：
    * 每个用例各自建独立临时副本，只复制脚本和两个 JSON 输入，不预置两份产物；
      会写文件的合并命令只在副本里运行，正式文件只读。
    * 全部用例结束后核对正式文件 SHA-256 未变。
    * 「应失败的输入确实失败」时本程序返回 0；出现任何未预期结果返回 1。
    * 使用 Python 标准库和本地 Git 历史（需包含 M8 审定提交），不联网，不依赖特定用户目录。
"""

import functools
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA_DIR = os.path.join("Docs", "地图数据-20261226")
SCRIPT_REL = os.path.join(DATA_DIR, "merge_layout_patch.py")
BASE_REL = os.path.join("ArtPreviews", "MapDesign", "地图摆放数据.json")
PATCH_REL = os.path.join(DATA_DIR, "地图摆放数据-布局修订补丁-20261226.json")
FULL_REL = os.path.join(DATA_DIR, "地图摆放数据-修订后完整版-20261226.json")
REPORT_REL = os.path.join(DATA_DIR, "地图摆放数据-校验报告-20261226.json")
MODEL_REL = os.path.join("ArtPreviews", "模型清单.json")
OFFICIAL = (SCRIPT_REL, BASE_REL, PATCH_REL, FULL_REL, REPORT_REL, MODEL_REL)
PENDING = []

def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest().upper()

def official_hashes():
    return dict((rel, sha256_of(os.path.join(ROOT, rel))) for rel in OFFICIAL)

def read_json(path):
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)

def write_text(path, text):
    with open(path, "w", encoding="utf-8", newline="") as handle:
        handle.write(text)

def dump_json(data, indent=1, line_end="\n"):
    return json.dumps(data, ensure_ascii=False, indent=indent).replace("\n", line_end)

@functools.lru_cache(maxsize=4)
def m8_fixture(rel):
    """保留整改前的真实反例，避免用当前正确布局去断言旧错误。"""
    rev = "d39e50563e783ff951c0d0ceb41c0227b145dc3c"
    blob = subprocess.check_output(["git", "show", rev + ":" + rel.replace(os.sep, "/")], cwd=ROOT)
    return blob.decode("utf-8").replace("\n", os.linesep)


class Copy(object):
    """独立临时副本：只放脚本和两个 JSON 输入，不预置两份产物。"""

    def __init__(self, tag, legacy=False):
        self.tag = tag
        self.root = tempfile.mkdtemp(prefix="m9-test-" + tag + "-")
        PENDING.append(self)
        for rel in (SCRIPT_REL, BASE_REL, PATCH_REL):
            src = os.path.join(ROOT, rel)
            dst = os.path.join(self.root, rel)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            if legacy and rel != SCRIPT_REL:
                write_text(dst, m8_fixture(rel))
            else:
                shutil.copyfile(src, dst)
        self.script = os.path.join(self.root, SCRIPT_REL)
        self.base = os.path.join(self.root, BASE_REL)
        self.patch = os.path.join(self.root, PATCH_REL)
        self.full = os.path.join(self.root, FULL_REL)
        self.report = os.path.join(self.root, REPORT_REL)
        if self.has_products():
            raise RuntimeError("临时副本不应预先生成产物：" + self.root)

    def run(self, args=()):
        proc = subprocess.run([sys.executable, "-X", "utf8", self.script] + list(args),
                              cwd=self.root, capture_output=True, text=True,
                              encoding="utf-8", errors="replace")
        return proc.returncode, (proc.stdout or "") + (proc.stderr or "")

    def load_base(self):
        return read_json(self.base)

    def save_base(self, data):
        write_text(self.base, dump_json(data))

    def load_patch(self):
        return read_json(self.patch)

    def save_patch(self, data):
        write_text(self.patch, dump_json(data))

    def has_products(self):
        return os.path.exists(self.full) or os.path.exists(self.report)

    def cleanup(self):
        shutil.rmtree(self.root, ignore_errors=True)
        return self.root if os.path.isdir(self.root) else None

class Checker(object):
    def __init__(self):
        self.total = 0
        self.failed = 0

    def start(self, name):
        print("[用例] " + name)

    def check(self, ok, label, detail=""):
        self.total += 1
        if ok:
            print("  [通过] " + label)
        else:
            self.failed += 1
            print("  [失败] " + label + ("；" + detail if detail else ""))
        return bool(ok)

    def eq(self, actual, expected, label):
        return self.check(actual == expected, label,
                          "期望=" + repr(expected) + " 实际=" + repr(actual))

    def has(self, text, needle, label):
        return self.check(needle in text, label, "输出缺少：" + needle)

    def lacks(self, text, needle, label):
        return self.check(needle not in text, label, "输出不应出现：" + needle)

def clean_sample_base():
    """正确的最小样例原图：默认与严格模式都应返回 0，且不产生风险。"""
    north_sites = ("plazas", "trikeBays", "vanBays", "extraCrossings", "crossCrossings",
                   "cliffWalks", "park", "pier", "cable", "deck", "angler", "bikeBay")
    far_sites = ("crossings", "trikeBays", "vanBays", "deck", "lane", "street",
                 "cliffDeck", "cableStation", "bikeBay")
    base = {
        "meta": {
            "map": {"x0": -4800, "x1": 4800, "y0": -3100, "y1": 5100},
            "mapFar": {"x0": -4800, "x1": 9000, "y0": -15100, "y1": -6800},
            "water": {"z": -120},
        },
        "tiers": [{"id": "T0", "z": 0}, {"id": "T1", "z": 400}, {"id": "T2", "z": 800}],
        "buildings": [
            {"id": "B01", "name": "样例商铺", "kind": "街铺", "band": 0, "tier": 0, "h": 600,
             "x0": -2000, "x1": -1200, "y0": -200, "y1": 400, "face": "南"},
            {"id": "B11", "name": "样例书局", "kind": "书局", "band": 1, "tier": 1, "h": 600,
             "x0": -2000, "x1": -1200, "y0": 2500, "y1": 3100, "face": "南"},
            {"id": "H1", "name": "样例吊脚楼", "kind": "吊脚楼", "band": 1, "h": 720,
             "x0": 2000, "x1": 2800, "y0": 2500, "y1": 3100, "face": "南", "floors": "2"},
        ],
        "ramps": [
            {"id": "R1", "name": "样例坡道 R1", "x0": 900, "x1": 3600, "y0": -200, "y1": 400,
             "zLow": 0, "zHigh": 400, "dir": "向西上行", "slope": 14.8},
        ],
        "stairs": [
            {"id": "S1", "name": "样例梯坎 S1", "x0": -3050, "x1": -2770, "y0": -200, "y1": 400,
             "zA": 0, "zB": 400},
            {"id": "S3", "name": "样例梯坎 S3", "x0": -760, "x1": -480, "y0": 2500, "y1": 3100,
             "zA": 400, "zB": 800},
        ],
        "stops": [
            {"id": "ST0", "name": "样例总站", "tier": 0, "cx": -4500, "cap": "候车 8 人",
             "plat": {"x0": -4700, "x1": -4300, "y0": -2000, "y1": -1880},
             "bay": {"x0": -4700, "x1": -4280, "y0": -1880, "y1": -1700},
             "ret": {"x0": -4700, "x1": -4300, "y0": -1100, "y1": -900},
             "cross": {"x0": -4280, "x1": -3980, "y0": -1700, "y1": -1100}},
        ],
        "crossBays": [
            {"id": "PK1", "name": "玩家车位·北桥头", "x0": 1900, "x1": 2500, "y0": -2000, "y1": -1700},
            {"id": "PK2", "name": "玩家车位·南桥头", "x0": 1900, "x1": 2500, "y0": -8800, "y1": -8500},
        ],
        "bridge": {"id": "BR1", "main": {"clearance": 320}},
        "trees": [],
        "far": {
            "map": {"x0": -4800, "x1": 9000, "y0": -15100, "y1": -6800},
            "tiers": [{"id": "ES0", "z": 0}, {"id": "ES1", "z": 400}],
            "buildings": [
                {"id": "D02", "name": "样例货栈", "kind": "货栈", "band": "plaza", "tier": 0, "h": 500,
                 "x0": 2400, "x1": 3200, "y0": -7600, "y1": -7300},
                {"id": "N04", "name": "样例餐厅", "kind": "街铺", "band": "build", "tier": 1, "h": 560,
                 "x0": 5300, "x1": 6000, "y0": -13900, "y1": -13000},
            ],
            "stalls": [
                {"id": "EK1", "name": "样例摊位", "x0": 6000, "x1": 6400, "y0": -9000, "y1": -8600},
            ],
            "stops": [
                {"id": "ST9", "name": "样例对岸站", "tier": 0, "cx": 5000, "side": "S",
                 "roadN": -7900, "roadS": -8500, "cap": "候车 6 人",
                 "bay": {"x0": 4800, "x1": 5220, "y0": -8680, "y1": -8500},
                 "plat": {"x0": 4800, "x1": 5200, "y0": -8800, "y1": -8680},
                 "ret": {"x0": 4800, "x1": 5200, "y0": -7900, "y1": -7700},
                 "cross": {"x0": 5220, "x1": 5520, "y0": -8500, "y1": -7900}},
            ],
            "ramp": {"id": "R3", "name": "样例坡道 R3", "x0": 1200, "x1": 3900,
                     "y0": -10800, "y1": -10200, "zLow": 0, "zHigh": 400,
                     "dir": "向西上行", "slope": 14.8},
            "rampEast": {"id": "R4", "name": "样例坡道 R4", "x0": 5700, "x1": 8400,
                         "y0": -10800, "y1": -10200, "zLow": 0, "zHigh": 400,
                         "dir": "向西上行", "slope": 14.8},
            "green": [
                {"id": "G1", "name": "样例绿地", "x0": -4800, "x1": -3600, "y0": -13900, "y1": -13000},
            ],
            "plazas": [
                {"id": "Z6", "name": "样例广场", "x0": 1000, "x1": 2100, "y0": -13900, "y1": -13000},
            ],
            "pier": {"id": "M03", "name": "样例栈桥", "x0": 2000, "x1": 4800, "y0": -7700, "y1": -7100},
            "trees": [],
        },
    }
    for key in north_sites:
        base[key] = []
    for key in far_sites:
        base["far"][key] = []
    return base

def clean_sample_patch():
    """最小样例补丁：声明与实测一致，资产预算为 0，不新增站点。"""
    return {
        "patch": {"assetBudget": {"newModelFiles": 0, "newSkeletons": 0, "newUVSets": 0}},
        "ops": {
            "set": [{"coll": "buildings", "id": "B01", "fields": {"host": "样例店主"}}],
            "add": [{"coll": "props", "id": "PR-1", "asset": "seat", "op": "instantiate",
                     "x": 100, "y": 100, "z": 0}],
            "del": [],
        },
        "verify": {
            "clearance": [{"pair": "B11 ↔ H1", "gap": 3200, "ok": True}],
            "verticalBenchmarks": {"waterZ": -120, "bridgeClearance": 320, "tierRise": 400,
                                   "stairAngle": 33.7, "rampSlope": 14.8, "changed": False},
            "assetInventory": {"newModelFiles": 0, "newInstantiations": 1, "materialSwaps": 0,
                               "translated": 0, "scaled": 0, "hostReassigned": 1},
        },
    }

def clean_copy(tag):
    cp = Copy(tag)
    cp.save_base(clean_sample_base())
    cp.save_patch(clean_sample_patch())
    return cp

def case_baseline(ck):
    ck.start("01 真实基线复现（副本合并）")
    cp = Copy("baseline", legacy=True)
    committed_full = json.loads(m8_fixture(FULL_REL))
    committed_report = json.loads(m8_fixture(REPORT_REL))
    code, out = cp.run()
    ck.eq(code, 0, "无参合并退出码 0")
    ck.has(out, "set 应用 11 条，add 应用 31 条", "应用 11 条 set、31 条 add")
    ck.has(out, "错误 0 条", "错误 0 条")
    ck.has(out, "风险 4 组", "风险 4 组")
    ck.has(out, "未验证 10 项", "未验证 10 项")
    ck.has(out, "不代表地图整体验收通过", "默认模式声明不代表整体验收通过")
    if not ck.check(cp.has_products(), "两份产物已写出"):
        return
    full = read_json(cp.full)
    report = read_json(cp.report)
    ck.check(full == committed_full, "完整版与已入库版本 JSON 深比较一致")
    ck.eq(list(full.keys()), list(committed_full.keys()), "完整版顶层键顺序一致")
    ck.eq(sha256_of(cp.full), hashlib.sha256(m8_fixture(FULL_REL).encode("utf-8")).hexdigest().upper(), "完整版字节与已入库版本一致")
    for key in ("errors", "applied_set", "applied_add", "clearance", "assets"):
        ck.check(report.get(key) == committed_report.get(key), "报告旧字段一致：" + key)
    old_d = committed_report["density"]
    new_d = report["density"]
    ck.eq(list(new_d.keys())[:len(old_d)], list(old_d.keys()), "density 旧键顺序保留")
    ck.check(all(new_d.get(k) == v for k, v in old_d.items()), "density 旧键取值一致")
    ck.eq(sorted(set(new_d) - set(old_d)), ["basis", "excluded", "status"],
          "density 仅新增 basis/excluded/status")
    ck.eq(new_d["footprint"], 4323000, "S1 基底 4,323,000 cm²")
    ck.eq(new_d["bandArea"], 12420000, "S1 带面积 12,420,000 cm²")
    ck.eq(new_d["ratio"], 34.81, "S1 占比 34.81%")
    ck.eq([e["id"] for e in new_d["excluded"]], ["D07"], "面积阈值排除对象为 D07")
    old_v = committed_report["vertical"]
    new_v = report["vertical"]
    ck.eq(new_v["expected"], old_v["expected"], "vertical.expected 一致")
    ck.check(all(new_v["got"].get(k) == v for k, v in old_v["got"].items()), "vertical.got 旧键一致")
    ck.eq(sorted(set(new_v["got"]) - set(old_v["got"])), ["bridgeClearance", "stairAngle"],
          "vertical.got 仅补 bridgeClearance 与 stairAngle")
    ck.eq(new_v["ok"], True, "vertical.ok 为真")
    ck.eq(sorted(set(report) - set(committed_report)),
          ["diagnostics", "errorDetails", "inputs", "mode", "recomputed", "risks",
           "unverified", "warningDetails", "warnings"], "报告仅新增诊断类顶层键")
    ck.eq(report["mode"], {"checkOnly": False, "strict": False}, "mode 记录合并写入、非严格")
    ck.eq(len(report["warnings"]), 8, "警告 8 条")
    ck.eq(len(report["risks"]), 4, "风险 4 组")
    ck.eq(len(report["unverified"]), 10, "未验证 10 项")
    ck.eq(sorted(set(w.split("]")[0] + "]" for w in report["warnings"])),
          ["[W-ASSET-DECL]", "[W-D3-EXCEPTION]", "[W-EVIDENCE]", "[W-ROOM-PENDING]",
           "[W-SITE-RELATION]", "[W-SITE-UNASSIGNED]", "[W-SUMMARY-SNAPSHOT]", "[W-SUMMARY-STALE]"],
          "警告编号集合")
    rec = report["recomputed"]
    north = dict((r["id"], r) for r in rec["nearest_north"])
    far = dict((r["id"], r) for r in rec["nearest_far"])
    ck.eq((north["B12"]["nearest"], north["B12"]["gap"], north["B12"]["tableNearest"],
           north["B12"]["tableGap"]), ("H4", 114, "B11", 620), "复算 B12 最近邻 H4/114（表内 B11/620）")
    ck.eq(north["B12"]["tableStatus"], "结果过时（补丁改变了最近邻）", "B12 表内结果标记为过时")
    ck.eq((north["H4"]["nearest"], north["H4"]["gap"]), ("B12", 114), "复算 H4 最近邻 B12/114")
    ck.eq(north["H4"]["tableStatus"], "结果过时（补丁改变了最近邻）", "H4 表内结果标记为过时")
    ck.eq((north["B03"]["nearest"], north["B03"]["gap"], north["B03"]["tableStatus"]),
          ("H3", 0, "基线既有差异（补丁未改变）"), "B03 与 H3 属基线既有差异")
    ck.eq((north["H3"]["nearest"], north["H3"]["gap"], north["H3"]["tableStatus"]),
          ("B03", 0, "基线既有差异（补丁未改变）"), "H3 与 B03 属基线既有差异")
    ck.eq((far["EV2"]["nearest"], far["EV2"]["gap"], far["EV2"]["tableGap"]),
          ("D08", 790, 700), "复算 EV2 最近邻 D08/790（表内 700）")
    ck.eq((far["N04"]["nearest"], far["N04"]["gap"], far["N04"]["tableGap"]),
          ("N05", 500, 550), "复算 N04 最近邻 N05/500（表内 N07/550）")
    ck.eq((far["N05"]["nearest"], far["N05"]["gap"], far["N05"]["tableGap"]),
          ("N04", 500, 550), "复算 N05 最近邻 N04/500（表内 N07/550）")
    stairs = dict((r["id"], r) for r in rec["stairClear"])
    ck.eq((stairs["S3"]["min"], stairs["S3"]["who"], stairs["S3"]["tableMin"], stairs["S3"]["tableWho"]),
          (284, "B11", 139, "B12"), "复算 S3 梯坎净距 284/B11（表内 139/B12）")
    ck.eq((stairs["S4"]["min"], stairs["S4"]["who"], stairs["S4"]["tableMin"], stairs["S4"]["tableWho"]),
          (145, "B12", 450, "H4"), "复算 S4 梯坎净距 145/B12（表内 450/H4）")
    dens = rec["farDensityAll"]
    ck.eq((dens["footprint"], dens["ratio"], dens["tableFootprint"], dens["tableRatio"]),
          (11213000, 24.62, 11150000, 24.48),
          "复算对岸总密度 11,213,000 / 24.62%（表内 11,150,000 / 24.48%）")
    ck.eq((dens["terraceRatio"], dens["tableTerraceRatio"]), (12.9, 12.82),
          "复算台地占地率 12.90%（表内 12.82%）")
    stalls = rec["stalls"]
    ck.eq((stalls["byCollection"]["count"], stalls["byCollection"]["footprint"]), (12, 448000),
          "摊位按集合 12 个 / 448,000")
    ck.eq((stalls["byGeography"]["far"]["count"], stalls["byGeography"]["far"]["footprint"]),
          (10, 376000), "摊位按地理对岸 10 个 / 376,000")
    ck.eq(stalls["byGeography"]["north"]["ids"], ["EK11", "EK12"], "北岸摊位为 EK11 与 EK12")
    ck.eq((stalls["table"]["count"], stalls["table"]["footprint"]), (10, 376000), "表内摊位 10 个 / 376,000")
    ck.eq((rec["stops_far"]["count"], rec["stops_far"]["tableCount"]), (9, 8), "对岸站点 9 条（表内 8）")
    ck.eq(rec["stops_far"]["missingInTableRows"], ["ST15", "ST16", "ST17"],
          "farChecks.stopRows 缺 ST15、ST16、ST17")
    ck.eq(rec["stops_north"]["missingInTableRows"], [], "北岸 stopRows 不缺行")
    d7 = report["diagnostics"]["d7"]
    ck.eq(d7["merged"]["north"]["noPavilion"]["peak"], 4, "D7 北岸峰值 4")
    ck.eq(d7["merged"]["far"]["noPavilion"]["peak"], 5, "D7 对岸峰值 5")
    ck.eq(d7["base"]["north"]["noPavilion"]["peak"], 4, "D7 原图北岸峰值 4")
    ck.eq(d7["base"]["far"]["noPavilion"]["peak"], 5, "D7 原图对岸峰值 5")
    ck.eq([w["ids"] for w in d7["merged"]["far"]["noPavilion"]["windows"]],
          [["D02", "D03", "D04", "D05", "D06"], ["N04", "N05", "N06", "N07", "N08"]],
          "对岸两组命中窗口")
    assets = report["diagnostics"]["assetsDetail"]
    ck.eq(assets["originalScope"]["count"], 19, "原口径 19 个模型")
    ck.eq(assets["fullScope"]["count"], 20, "完整口径 20 个模型")
    ck.eq(assets["newNames"], ["busStop"], "完整口径新增引用名为 busStop")
    ck.eq((assets["instanceCount"], assets["materialRefCount"]), (31, 9), "实例 31、材质次数 9")
    ck.eq(assets["library"]["rows"], None, "副本不含模型清单，资产库行数为空")
    ck.eq(assets["declaredVsMeasured"][0]["status"], "声明与实测不一致",
          "newInstantiations 声明 16 与实测 31 不一致")

def case_check_only(ck):
    ck.start("02 --check-only 只读复验")
    cp = Copy("checkonly")
    script_dir = os.path.dirname(cp.script)
    before = sorted(os.listdir(script_dir))
    code1, out1 = cp.run(["--check-only"])
    code2, out2 = cp.run(["--check-only"])
    ck.eq(code1, 0, "副本只读复验退出码 0")
    ck.check(not cp.has_products(), "副本未创建也未替换产物")
    ck.eq(sorted(os.listdir(script_dir)), before, "脚本目录文件清单未变")
    ck.eq((code2, out2), (code1, out1), "重复运行退出码与输出完全一致")
    ck.has(out1, "只读复验：未创建也未替换任何产物", "输出写明未写产物")
    ck.has(out1, "不代表地图整体验收通过", "默认模式声明不代表整体验收通过")
    ck.lacks(out1, cp.root, "输出不含临时目录绝对路径")
    ck.lacks(out1, ROOT, "输出不含仓库绝对路径")
    repo_dir = os.path.join(ROOT, DATA_DIR)
    dir_before = sorted(os.listdir(repo_dir))
    hashes_before = official_hashes()
    proc = subprocess.run([sys.executable, "-X", "utf8", SCRIPT_REL, "--check-only"],
                          cwd=ROOT, capture_output=True, text=True,
                          encoding="utf-8", errors="replace")
    out_repo = (proc.stdout or "") + (proc.stderr or "")
    ck.eq(proc.returncode, 0, "仓库根目录只读复验退出码 0")
    ck.eq(official_hashes(), hashes_before, "仓库根目录运行后正式文件哈希未变")
    ck.eq(sorted(os.listdir(repo_dir)), dir_before, "仓库脚本目录文件清单未变")
    ck.eq(out_repo, out1, "仓库根目录与副本输出完全一致")

def case_strict(ck):
    ck.start("03 严格模式阻断四组风险")
    cp = Copy("strict", legacy=True)
    code_d, out_d = cp.run(["--check-only"])
    code_s, out_s = cp.run(["--check-only", "--strict"])
    ck.eq(code_d, 0, "默认模式退出码 0")
    ck.eq(code_s, 1, "严格模式退出码 1")
    ck.has(out_d, "错误 0 条", "默认模式错误 0 条")
    ck.has(out_d, "风险 4 组", "默认模式展示四组风险")
    ck.has(out_d, "未验证 10 项", "默认模式展示未验证项")
    ck.has(out_s, "错误 5 条", "严格模式共 5 条错误行")
    for code, needle in (("R-D2-GAP", "B12 ↔ H4"), ("R-SITE-OVERLAP", "N06 × G7"),
                         ("R-STOP-FIELDS", "ST17"), ("R-D7-WINDOW", "D02/D03/D04/D05/D06"),
                         ("R-D7-WINDOW", "N04/N05/N06/N07/N08")):
        ck.has(out_d, "[" + code + "]", "默认模式列出 " + code)
        ck.has(out_s, "[" + code + "] 集合=风险", "严格模式把 " + code + " 追加为错误")
        ck.has(out_s, needle, "严格模式错误含编号 " + needle)
    ck.has(out_s, "期望=>= 400 实际=114", "严格模式错误含期望与实际值")
    ck.has(out_s, "实际=100×900 cm", "严格模式错误含重叠尺寸")
    ck.check(not cp.has_products(), "只读复验未写产物")

def case_clean_sample(ck):
    ck.start("04 最小干净样例（默认与严格都应通过）")
    cp = clean_copy("clean")
    code, out = cp.run()
    ck.eq(code, 0, "干净样例：合并退出码 0")
    ck.has(out, "不代表地图整体验收通过", "干净样例：默认模式仍声明不代表整体验收")
    if not ck.check(cp.has_products(), "干净样例：写出两份产物"):
        return
    report = read_json(cp.report)
    ck.eq(report["errors"], [], "干净样例：错误 0 条")
    ck.eq(report["risks"], [], "干净样例：风险 0 组")
    ck.eq(report["density"]["footprint"], 630000, "干净样例：S1 基底 630,000")
    ck.eq(report["density"]["excluded"], [], "干净样例：没有排除对象")
    rows = report["diagnostics"]["siteRelations"]["rows"]
    hit = [r for r in rows if r["building"] == "far.buildings/D02" and r["site"] == "far.pier/M03"]
    ck.eq(len(hit), 1, "干净样例：登记了 D02 与 M03 的关系")
    if hit:
        ck.check(hit[0]["status"].startswith("包含"), "干净样例：码头内建筑按包含登记，不判错")
    code, out = cp.run(["--check-only", "--strict"])
    ck.eq(code, 0, "干净样例：严格模式退出码 0")
    ck.has(out, "错误 0 条", "干净样例：严格模式错误 0 条")
    ck.has(out, "风险 0 组", "干净样例：严格模式风险 0 组")

def mut_dup_add(cp):
    patch = cp.load_patch()
    patch["ops"]["add"].append(dict(patch["ops"]["add"][0]))
    cp.save_patch(patch)

def mut_set_target(cp):
    patch = cp.load_patch()
    patch["ops"]["set"].append({"coll": "buildings", "id": "B99", "fields": {"h": 100}})
    cp.save_patch(patch)

def mut_unknown_coll(cp):
    patch = cp.load_patch()
    patch["ops"]["set"].append({"coll": "far.unknown", "id": "X1", "fields": {"h": 1}})
    cp.save_patch(patch)

def mut_del_nonempty(cp):
    patch = cp.load_patch()
    patch["ops"]["del"] = [{"coll": "buildings", "id": "B01"}]
    cp.save_patch(patch)

def mut_bad_json(cp):
    write_text(cp.patch, "{")

def mut_bridge_319(cp):
    base = cp.load_base()
    base["bridge"]["main"]["clearance"] = 319
    cp.save_base(base)

def mut_stair(cp):
    base = cp.load_base()
    stair = base["stairs"][0]
    stair["zB"] = stair["zA"] + 500
    cp.save_base(base)

def mut_ramp_declared(cp):
    base = cp.load_base()
    base["far"]["rampEast"]["slope"] = 15.0
    cp.save_base(base)

def mut_ramp_geometry(cp):
    base = cp.load_base()
    base["far"]["rampEast"]["zHigh"] = 470
    cp.save_base(base)

def mut_budget(cp):
    patch = cp.load_patch()
    patch["patch"]["assetBudget"]["newModelFiles"] = 1
    cp.save_patch(patch)

def mut_clear_decl(cp):
    patch = cp.load_patch()
    patch["verify"]["clearance"][0]["gap"] = 999
    cp.save_patch(patch)

def case_faults(ck):
    ck.start("05 故障注入：应失败的输入确实失败")
    faults = [
        ("重复 add", "dupadd", mut_dup_add, 1,
         ["错误 1 条", "[E-ADD-DUP]", "集合=props", "编号=PR-T1-01"], []),
        ("set 缺目标", "settarget", mut_set_target, 1,
         ["错误 1 条", "[E-SET-TARGET]", "编号=B99"], []),
        ("未知集合", "unknowncoll", mut_unknown_coll, 1,
         ["错误 1 条", "[E-UNKNOWN-COLL]", "far.unknown", "编号=X1"], []),
        ("非空 del", "delnonempty", mut_del_nonempty, 1,
         ["错误 1 条", "[E-DEL-NONEMPTY]", "ops.del"], []),
        ("无效 JSON", "badjson", mut_bad_json, 2, ["JSON 解析失败"], []),
        ("净空 319", "clearance319", mut_bridge_319, 1,
         ["错误 1 条", "[E-VERTICAL]", "字段=bridge.main.clearance", "期望=320", "实际=319"], []),
        ("单个梯坎高差偏差", "stair", mut_stair, 1,
         ["错误 1 条", "[E-VERTICAL]", "编号=S1", "期望=33.7", "实际=39.8", "未用宽度 280"], []),
        ("非首条坡道声明偏差", "rampslope", mut_ramp_declared, 1,
         ["错误 1 条", "[E-VERTICAL]", "编号=R4", "期望=14.8", "实际=15.0"], ["编号=R1"]),
        ("非首条坡道几何偏差", "rampgeom", mut_ramp_geometry, 1,
         ["错误 1 条", "[E-VERTICAL]", "编号=R4", "期望=14.8", "实际=17.4"], ["编号=R1"]),
        ("新增模型预算 1", "budget", mut_budget, 1,
         ["错误 1 条", "[E-ASSET-BUDGET]", "字段=patch.assetBudget.newModelFiles", "期望=0", "实际=1"], []),
        ("净距声明不符", "cleardecl", mut_clear_decl, 1,
         ["错误 1 条", "[E-CLEAR-DECL]", "编号=B11 ↔ B12", "期望=999", "实际=2220"], []),
    ]
    for name, tag, mutate, expect_code, needles, absent in faults:
        cp = Copy(tag, legacy=True)
        mutate(cp)
        code, out = cp.run()
        ck.eq(code, expect_code, name + "：退出码")
        for needle in needles:
            ck.has(out, needle, name + "：诊断含 " + needle)
        for needle in absent:
            ck.lacks(out, needle, name + "：不应出现 " + needle)
        ck.check(not cp.has_products(), name + "：出错时不写产物")

    cp = Copy("stopfields", legacy=True)
    patch = cp.load_patch()
    patch["ops"]["add"].append({"coll": "far.stops", "id": "ST99", "name": "样例站",
                                "tier": 0, "cx": 0, "side": "S"})
    cp.save_patch(patch)
    code, out = cp.run(["--check-only"])
    ck.eq(code, 0, "漏填站台字段：默认模式退出码 0")
    ck.has(out, "错误 0 条", "漏填站台字段：默认模式错误 0 条")
    ck.has(out, "[R-STOP-FIELDS]", "漏填站台字段：默认模式列出风险③")
    ck.has(out, "far.stops/ST99", "漏填站台字段：风险项含编号")
    ck.has(out, "缺 bay/cap/cross/plat/ret/roadN/roadS", "漏填站台字段：列出缺失字段")
    code, out = cp.run(["--check-only", "--strict"])
    ck.eq(code, 1, "漏填站台字段：严格模式退出码 1")
    ck.has(out, "[R-STOP-FIELDS] 集合=风险", "漏填站台字段：严格模式追加为错误")
    ck.has(out, "编号=far.stops/ST99", "漏填站台字段：严格模式错误含编号")
    ck.check(not cp.has_products(), "漏填站台字段：未写产物")

    ref = Copy("formatref")
    code_ref, out_ref = ref.run()
    ck.eq(code_ref, 0, "纯格式变化：未改格式的对照运行退出码 0")
    if ck.check(ref.has_products(), "纯格式变化：对照运行写出产物"):
        ref_full = read_json(ref.full)
        ref_report = read_json(ref.report)
        cp = Copy("format")
        original = cp.load_patch()
        original_hash = sha256_of(cp.patch)
        write_text(cp.patch, dump_json(original, indent=4, line_end="\r\n"))
        ck.check(sha256_of(cp.patch) != original_hash, "纯格式变化：补丁文件字节确实改变")
        ck.check(read_json(cp.patch) == original, "纯格式变化：补丁 JSON 语义未变")
        code, out = cp.run()
        ck.eq(code, 0, "纯格式变化：退出码 0")
        ck.has(out, "错误 0 条", "纯格式变化：错误 0 条")
        ck.check(read_json(cp.full) == ref_full, "纯格式变化：完整版 JSON 语义与对照一致")
        new_report = read_json(cp.report)
        for key in ("errors", "applied_set", "applied_add", "density", "clearance",
                    "vertical", "assets"):
            ck.check(new_report.get(key) == ref_report.get(key), "纯格式变化：报告字段一致 " + key)

    cp = Copy("missinginput")
    os.remove(cp.base)
    code, out = cp.run()
    ck.eq(code, 2, "读取异常：缺输入文件退出码 2")
    ck.has(out, "找不到输入文件", "读取异常：给出可读原因")
    ck.check(not cp.has_products(), "读取异常：未写产物")

    cp = Copy("usage")
    code, out = cp.run(["--no-such-flag"])
    ck.eq(code, 2, "用法异常：未知参数退出码 2")
    ck.check("unrecognized" in out or "usage" in out.lower(), "用法异常：给出用法提示")
    ck.check(not cp.has_products(), "用法异常：未写产物")

def case_input_driven(ck):
    ck.start("06 输入驱动检测：改动输入才出现对应风险")

    cp = clean_copy("d7")
    base = cp.load_base()
    for i in range(5):
        x0 = 3000 + i * 300
        base["buildings"].append({"id": "X%d" % (i + 1), "name": "样例加建 %d" % (i + 1),
                                  "kind": "街铺", "band": 0, "tier": 0, "h": 400,
                                  "x0": x0, "x1": x0 + 200, "y0": 0, "y1": 300})
    cp.save_base(base)
    code, out = cp.run(["--check-only"])
    ck.eq(code, 0, "D7 注入：默认模式退出码 0")
    ck.has(out, "[R-D7-WINDOW]", "D7 注入：默认模式列出风险④")
    ck.has(out, "north X1/X2/X3/X4/X5", "D7 注入：命中窗口为注入的 5 栋")
    ck.lacks(out, "[E-OVERLAP]", "D7 注入：没有引入重叠错误")
    code, out = cp.run(["--check-only", "--strict"])
    ck.eq(code, 1, "D7 注入：严格模式退出码 1")
    ck.has(out, "[R-D7-WINDOW] 集合=风险", "D7 注入：严格模式追加为错误")

    cp = clean_copy("site")
    base = cp.load_base()
    green = base["far"]["green"][0]
    green["x0"] = 5100
    green["x1"] = 5500
    cp.save_base(base)
    code, out = cp.run(["--check-only"])
    ck.eq(code, 0, "场地重叠：默认模式退出码 0")
    ck.has(out, "[R-SITE-OVERLAP]", "场地重叠：默认模式列出风险②")
    ck.has(out, "N04 × G1", "场地重叠：风险项含建筑与场地编号")
    ck.has(out, "200×900 cm", "场地重叠：给出重叠尺寸")
    code, out = cp.run(["--check-only", "--strict"])
    ck.eq(code, 1, "场地重叠：严格模式退出码 1")

    cp = clean_copy("d2gap")
    base = cp.load_base()
    h1 = next(b for b in base["buildings"] if b["id"] == "H1")
    h1["x0"] = -2000
    h1["x1"] = -1900
    h1["y0"] = 3100
    h1["y1"] = 3700
    cp.save_base(base)
    patch = cp.load_patch()
    patch["verify"]["clearance"][0]["gap"] = 0
    cp.save_patch(patch)
    code, out = cp.run(["--check-only"])
    ck.eq(code, 0, "0 净距但 x 重叠 100：默认模式退出码 0")
    ck.has(out, "[R-D2-GAP]", "0 净距但 x 重叠 100：默认模式列出风险①")
    ck.has(out, "B11 ↔ H1", "0 净距但 x 重叠 100：风险项含编号")
    ck.has(out, "实际=0", "0 净距但 x 重叠 100：实际净距为 0")
    ck.lacks(out, "[E-CLEAR-DECL]", "0 净距但 x 重叠 100：声明已同步，不报声明不符")
    ck.lacks(out, "[W-D3-EXCEPTION]", "0 净距但 x 重叠 100：不满足 D3 例外")
    code, out = cp.run(["--check-only", "--strict"])
    ck.eq(code, 1, "0 净距但 x 重叠 100：严格模式退出码 1")

    cp = clean_copy("d3ok")
    base = cp.load_base()
    h1 = next(b for b in base["buildings"] if b["id"] == "H1")
    # 沿 y 向贴靠 B11（y1=3100），x 向重叠 400，高出屋檐 124，上层出入口在上一台地
    h1["x0"] = -1800
    h1["x1"] = -1400
    h1["y0"] = 3100
    h1["y1"] = 3700
    h1["h"] = 724
    h1["face"] = "上层出入口在上一台地"
    cp.save_base(base)
    patch = cp.load_patch()
    patch["verify"]["clearance"][0]["gap"] = 0
    cp.save_patch(patch)
    code, out = cp.run(["--check-only", "--strict"])
    ck.eq(code, 0, "D3 贴靠例外：严格模式退出码 0")
    ck.has(out, "D3 贴靠例外成立", "D3 贴靠例外：给出成立结论")
    ck.has(out, "[W-D3-EXCEPTION]", "D3 贴靠例外：登记为告警")
    ck.has(out, "x 向重叠 400、高出屋檐 124", "D3 贴靠例外：给出判定依据的实测值")
    ck.lacks(out, "[R-D2-GAP]", "D3 贴靠例外：不计入风险①")

def case_st17(ck):
    ck.start("07 ST17 推导样例（只在副本内构造，不写回补丁）")
    cp = Copy("st17", legacy=True)
    patch_hash = sha256_of(cp.patch)
    base = cp.load_base()
    patch = cp.load_patch()
    st10 = next(x for x in base["far"]["stops"] if x["id"] == "ST10")
    pk2 = next(x for x in base["crossBays"] if x["id"] == "PK2")
    added = [op for op in patch["ops"]["add"] if op.get("id") == "ST17"]
    ck.eq(len(added), 1, "补丁里恰有一条 ST17 的 add")
    if not added:
        return
    st17 = added[0]
    ck.check(not any(k in st17 for k in ("plat", "bay", "ret", "cross")), "补丁的 ST17 没有矩形字段")
    ck.eq(st17.get("cx"), st10["cx"] + 4300, "ST17 的 cx 等于 ST10 平移 +4300")
    for shift, expect in ((4300, {"bay": (200, 180), "plat": (200, 120)}), (4700, {})):
        hits = {}
        for key in ("bay", "plat", "ret", "cross"):
            r = st10[key]
            w = min(r["x1"] + shift, pk2["x1"]) - max(r["x0"] + shift, pk2["x0"])
            h = min(r["y1"], pk2["y1"]) - max(r["y0"], pk2["y0"])
            if w > 0 and h > 0:
                hits[key] = (w, h)
        ck.eq(hits, expect, "平移 +%d 与 PK2 的正面积重叠" % shift)
    code, out = cp.run(["--check-only"])
    ck.eq(code, 0, "副本只读复验退出码 0")
    ck.has(out, "[R-STOP-FIELDS]", "ST17 缺字段由脚本按输入检出")
    ck.has(out, "far.stops/ST17", "风险项含 ST17")
    ck.check(not cp.has_products(), "只读复验未写出产物")
    ck.eq(sha256_of(cp.patch), patch_hash, "补丁文件哈希未变（推导样例不写回）")

def case_density(ck):
    ck.start("08 S1 面积阈值反例（一大一小）")
    cp = Copy("densitybig", legacy=True)
    base = cp.load_base()
    rect = {"x0": 3700, "x1": 4100, "y0": -13800, "y1": -13500}
    clash = [b["id"] for b in base["far"]["buildings"]
             if min(b["x1"], rect["x1"]) - max(b["x0"], rect["x0"]) > 0
             and min(b["y1"], rect["y1"]) - max(b["y0"], rect["y0"]) > 0]
    ck.eq(clash, [], "大反例位置与既有对岸建筑无正面积重叠")
    patch = cp.load_patch()
    patch["ops"]["add"].append({"coll": "far.buildings", "id": "D99", "name": "样例亭",
                                "kind": "设施", "band": "build", "tier": 1, "h": 300,
                                "x0": rect["x0"], "x1": rect["x1"],
                                "y0": rect["y0"], "y1": rect["y1"]})
    cp.save_patch(patch)
    code, out = cp.run(["--check-only"])
    ck.eq(code, 1, "大反例：退出码 1（密度超上限）")
    ck.has(out, "[E-DENSITY]", "大反例：报出密度超限错误")
    ck.has(out, "实际=35.77", "大反例：给出超限的实际占比")
    ck.has(out, "基底 4443000", "大反例：400×300 的亭按面积阈值计入，基底 4,443,000")
    ck.has(out, "排除 1 条", "大反例：排除对象仍只有 D07")
    ck.lacks(out, "[E-OVERLAP]", "大反例：没有引入建筑重叠错误")
    ck.check(not cp.has_products(), "大反例：出错时不写产物")

    cp = Copy("densitysmall", legacy=True)
    patch = cp.load_patch()
    patch["ops"]["set"].append({"coll": "far.buildings", "id": "N04",
                                "fields": {"x0": 5300, "x1": 5600, "y0": -13900, "y1": -13600}})
    cp.save_patch(patch)
    code, out = cp.run(["--check-only"])
    ck.eq(code, 0, "小反例：退出码 0")
    ck.has(out, "基底 3693000", "小反例：缩到 300×300 的 N04 被面积阈值排除，基底 3,693,000")
    ck.has(out, "排除 2 条", "小反例：排除对象变为 D07 与 N04")
    ck.lacks(out, "[E-DENSITY]", "小反例：不触发密度错误")

def case_current(ck):
    ck.start("10 当前底图与配套补丁严格合并")
    cp = Copy("current")
    shutil.copyfile(os.path.join(ROOT, MODEL_REL), os.path.join(cp.root, MODEL_REL))
    code, out = cp.run(["--strict"])
    ck.eq(code, 0, "当前地图严格合并成功")
    if code:
        print(out)
        return
    data, report = read_json(cp.full), read_json(cp.report)
    ck.check(data == read_json(os.path.join(ROOT, FULL_REL)), "当前完整版可复现")
    expected = read_json(os.path.join(ROOT, REPORT_REL))
    # Windows 与 Linux 检出时换行不同，输入字节哈希按本机副本另验。
    for label, path in (("base", cp.base), ("patch", cp.patch)):
        ck.eq(report["inputs"][label]["sha256"], sha256_of(path), label + " 输入哈希")
    for obj in (expected, report):
        obj.pop("inputs")
    ck.check(report == expected, "当前严格报告可复现")
    ck.eq(report["risks"], [], "无剩余风险组")
    ck.eq(report["density"]["footprint"], 4260000, "S1 占地")
    assets = report["diagnostics"]["assetsDetail"]["fullScope"]
    ck.eq((assets["count"], assets["instances"], assets["materialRefs"]), (20, 31, 9), "跨集合资产口径")
    ck.eq(report["diagnostics"]["evidence"]["rows"], [], "树与摆件无命中")
    ck.eq(report["diagnostics"]["evidence"]["roomDuplicates"], {}, "室内编号无重复")
    ck.eq(report["recomputed"]["stalls"]["byGeography"]["north"]["ids"], ["NK1", "NK2"], "北岸摊位归属")
    ck.eq(len(data["farChecks"]["stopRows"]), 9, "对岸站表齐全")
    st = next(x for x in data["far"]["stops"] if x["id"] == "ST17")
    pk = next(x for x in data["crossBays"] if x["id"] == "PK2")
    ck.eq(min(st[k]["x0"] for k in ("plat", "bay")) - pk["x1"], 200, "ST17 退让 PK2")
    base = cp.load_base()
    for key, field in (("maxWin", "n"), ("nearest", "gap"), ("dens", "footprint")):
        altered = cp.load_base()
        table = altered["farChecks"][key]
        row = table["bands"][2] if key == "dens" else table[0] if key == "nearest" else table
        row[field] += 10
        cp.save_base(altered)
        code, out = cp.run(["--check-only"])
        ck.eq(code, 1, key + " 过时汇总阻断")
        ck.has(out, "[E-SUMMARY]", key + " 定位汇总错误")
        cp.save_base(base)
    base["farChecks"]["stopRows"].pop()
    cp.save_base(base)
    code, out = cp.run(["--strict", "--check-only"])
    ck.eq(code, 1, "缺少站表行阻断")
    ck.has(out, "[E-SUMMARY]", "给出汇总错误")
    patch = cp.load_patch()
    shutil.copyfile(os.path.join(ROOT, BASE_REL), cp.base)
    patch["patch"]["baseVersion"] = "v2"
    cp.save_patch(patch)
    code, out = cp.run(["--check-only"])
    ck.eq(code, 1, "混用不同版底图和补丁阻断")
    ck.has(out, "[E-BASE-VERSION]", "给出版本错误")


def main():
    print("== M9 回归测试 ==")
    before = official_hashes()
    print("[哈希] 运行前正式文件 SHA-256")
    for rel in OFFICIAL:
        print("  " + rel + " " + before[rel])
    ck = Checker()
    cases = (case_baseline, case_check_only, case_strict, case_clean_sample,
             case_faults, case_input_driven, case_st17, case_density, case_current)
    for fn in cases:
        try:
            fn(ck)
        except Exception as exc:
            ck.check(False, "用例执行异常：" + fn.__name__, type(exc).__name__ + "：" + str(exc))
    after = official_hashes()
    print("[哈希] 运行后正式文件 SHA-256")
    for rel in OFFICIAL:
        print("  " + rel + " " + after[rel])
    ck.start("09 正式文件未被改动")
    for rel in OFFICIAL:
        ck.eq(after[rel], before[rel], "哈希未变：" + rel)
    left = []
    for cp in PENDING:
        residue = cp.cleanup()
        if residue:
            left.append(residue)
    print("临时副本 " + str(len(PENDING)) + " 个，已清理 " + str(len(PENDING) - len(left)) + " 个")
    for path in left:
        print("  残留（需手动删除）：" + path)
    print("断言 " + str(ck.total) + " 项，失败 " + str(ck.failed) + " 项")
    print("退出码 " + ("1" if ck.failed else "0"))
    return 1 if ck.failed else 0

if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main())
