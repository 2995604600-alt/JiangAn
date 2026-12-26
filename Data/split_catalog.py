#!/usr/bin/env python3
"""把补丁 JSON 的 catalog 拆成 12 张独立数据表，并生成 schema。

用法：
    python3 split_catalog.py

输入：
    Docs/地图数据-20261226/地图摆放数据-布局修订补丁-20261226.json
输出：
    Data/*.json（12 张表）+ Data/schema.json
"""

import json
import os

REPO = "/home/z/my-project/share/projects/6b2ea76e67798a4fa30f5dd9/tmp/JiangAn"
SRC = os.path.join(REPO, "Docs/地图数据-20261226/地图摆放数据-布局修订补丁-20261226.json")
OUT = os.path.join(REPO, "Data")

# 商品五类的中文名，拍平成一张表时写进 kind 字段
KIND_CN = {
    "instant": "即用型",
    "carried": "携带型",
    "equipped": "装备型",
    "voucher": "凭证型",
    "material": "材料型",
}


def load_catalog():
    with open(SRC, encoding="utf-8") as f:
        return json.load(f)["catalog"]


def flatten_items(items):
    """把五类商品拍平成一行一条，带 kind 字段。"""
    rows = []
    for kind in ("instant", "carried", "equipped", "voucher", "material"):
        for it in items.get(kind, []):
            row = dict(it)
            row["kind"] = kind
            row["kindName"] = KIND_CN[kind]
            rows.append(row)
    return rows


def merge_interiors(cat):
    """residential + public + library 合成一张室内表。"""
    rows = []
    inter = cat.get("interiors", {})
    for r in inter.get("residential", []):
        row = dict(r)
        row["type"] = "residential"
        rows.append(row)
    for p in inter.get("public", []):
        row = dict(p)
        row["type"] = "public"
        rows.append(row)
    lib = cat.get("library")
    if lib and not any(r["id"] == lib["id"] for r in rows):
        row = dict(lib)
        row["type"] = "public"
        row["size"] = "350×300"
        row["func"] = "读书（精力上限成长）"
        rows.append(row)
    return rows


# 表名 -> (中文名, 生成函数, 主键, 期望条数)
TABLES = [
    ("items",       "商品",       lambda c: flatten_items(c["items"]),            "id",    100),
    ("furniture",   "家具",       lambda c: c["furniture"],                       "id",     20),
    ("houses",      "住宅",       lambda c: c["houses"],                          "id",      4),
    ("stall",       "摊位等级",   lambda c: c["stall"],                           "level",   4),
    ("cars",        "载具",       lambda c: c["cars"],                            "id",      9),
    ("pets",        "宠物",       lambda c: c["pets"],                            "id",     12),
    ("renovation",  "装修档位",   lambda c: c["renovation"],                      "level",   4),
    ("display",     "收藏陈列",   lambda c: c["display"]["items"],                "name",    7),
    ("visitor",     "客人评价",   lambda c: c["visitor"]["lines"],                "text",    5),
    ("caps",        "状态上限",   lambda c: c["caps"],                            "key",     4),
    ("gameplay",    "玩法线",     lambda c: c["gameplay"],                        "id",      5),
    ("interiors",   "室内",       merge_interiors,                                "id",      4),
]


def build_schema(cat):
    """从实际数据推出字段清单，人工补必填与范围。"""
    schema = {
        "version": 1,
        "note": "字段类型为推断值；required 与 range 为人工标注。改表结构必须同步改本文件。",
        "tables": {},
    }

    def fields_of(rows):
        keys = {}
        for r in rows:
            for k, v in r.items():
                t = type(v).__name__
                keys.setdefault(k, set()).add(t)
        return {k: sorted(v) for k, v in keys.items()}

    required = {
        "items": ["id", "name", "price", "kind"],
        "furniture": ["id", "name", "price", "group"],
        "houses": ["id", "name", "building", "downpay", "full", "room"],
        "stall": ["level", "name", "cost", "mult", "upkeep"],
        "cars": ["id", "name", "price"],
        "pets": ["id", "name", "price"],
        "renovation": ["level", "cumCost", "mood"],
        "display": ["name", "from", "needs", "mood"],
        "visitor": ["text", "cond", "effect"],
        "caps": ["key", "base", "max"],
        "gameplay": ["id", "name", "unlock"],
        "interiors": ["id", "name", "building", "type"],
    }

    ranges = {
        "items": {"price": [1, 8000]},
        "furniture": {"price": [40, 300]},
        "houses": {"downpay": [2500, 8000]},   # 一周目 2,500–3,000；二周目 EV4 8,000
        "stall": {"mult": [1.0, 2.5]},
        "cars": {"price": [200, 8000]},
        "pets": {"price": [80, 500]},
        "renovation": {"cumCost": [0, 4000], "mood": [0, 10]},
        "display": {"mood": [1, 5]},
        "caps": {"base": [100, 100], "max": [100, 150], "weeklyGain": [0, 6]},
        "gameplay": {},
        "interiors": {},
    }

    for name, cn, gen, pk, expect in TABLES:
        rows = gen(cat)
        if name == "caps":
            rows = [{"key": k, **v} for k, v in cat["caps"].items() if isinstance(v, dict)]
        schema["tables"][name] = {
            "name": cn,
            "primaryKey": pk,
            "expectedCount": expect,
            "fields": fields_of(rows),
            "required": required.get(name, []),
            "range": ranges.get(name, {}),
        }
    return schema


def main():
    cat = load_catalog()
    os.makedirs(OUT, exist_ok=True)

    for name, cn, gen, pk, expect in TABLES:
        rows = gen(cat)
        if name == "caps":
            rows = [{"key": k, **v} for k, v in cat["caps"].items() if isinstance(v, dict)]
        path = os.path.join(OUT, f"{name}.json")
        with open(path, "w", encoding="utf-8") as f:
            json.dump({"table": name, "name": cn, "count": len(rows), "rows": rows},
                      f, ensure_ascii=False, indent=2)
        flag = "OK " if len(rows) == expect else "!! "
        print(f"{flag}{name:12} {len(rows):3} 条（期望 {expect}）")

    schema = build_schema(cat)
    with open(os.path.join(OUT, "schema.json"), "w", encoding="utf-8") as f:
        json.dump(schema, f, ensure_ascii=False, indent=2)
    print(f"\nschema.json 已生成，共 {len(schema['tables'])} 张表")


if __name__ == "__main__":
    main()
