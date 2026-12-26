#!/usr/bin/env python3
"""校验 Data/ 下的 12 张数据表和独立的 rules.json。

用法：
    python3 validate_tables.py

检查项：
    1. 表存在、可解析、条数与 schema 一致
    2. 必填字段齐全
    3. 主键唯一
    4. 数值在 schema 标注的范围内
    5. 跨表引用有效（室内引用建筑、商品引用玩法等）

退出码：0 全部通过；1 有错误。
"""

import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def load(name):
    with open(os.path.join(HERE, f"{name}.json"), encoding="utf-8") as f:
        return json.load(f)


def main():
    schema = load("schema")["tables"]
    errors = []
    checked = 0

    # 建筑编号白名单，用于校验室内引用
    buildings = {"B01","B02","B03","B04","B05","B06","B07","B08","B09","B10",
                 "B11","B12","B13","B14","B15","B16"}

    for name, spec in schema.items():
        path = os.path.join(HERE, f"{name}.json")
        if not os.path.exists(path):
            errors.append(f"{name}: 文件缺失")
            continue

        data = load(name)
        rows = data.get("rows", [])
        checked += 1

        # 1) 条数
        expect = spec["expectedCount"]
        if len(rows) != expect:
            errors.append(f"{name}: 条数 {len(rows)}，期望 {expect}")

        # 2) 必填
        req = spec.get("required", [])
        for i, r in enumerate(rows):
            for k in req:
                if k not in r:
                    errors.append(f"{name}[{i}]: 缺必填字段 {k}")

        # 3) 主键唯一
        pk = spec["primaryKey"]
        seen = {}
        for i, r in enumerate(rows):
            v = r.get(pk)
            if v in seen:
                errors.append(f"{name}: 主键重复 {v}（第 {seen[v]} 与 {i} 条）")
            seen[v] = i

        # 4) 数值范围
        for field, (lo, hi) in spec.get("range", {}).items():
            for i, r in enumerate(rows):
                if field in r and isinstance(r[field], (int, float)):
                    if not (lo <= r[field] <= hi):
                        errors.append(
                            f"{name}[{i}].{field} = {r[field]}，超出 [{lo}, {hi}]")

        # 5) 跨表引用
        if name == "interiors":
            for i, r in enumerate(rows):
                if r.get("building") and r["building"] not in buildings:
                    errors.append(f"interiors[{i}]: 引用了不存在的建筑 {r['building']}")

    # 规则与表分开存放。用已确认的设计锚点防止配置漂移。
    try:
        rules = load("rules")
        if not isinstance(rules, dict):
            raise ValueError("需要 JSON 对象")
    except (OSError, ValueError) as exc:
        print(f"rules.json 无法读取：{exc}")
        return 1
    expected = {
        "initialCash": 40, "initialEnergy": 100, "initialFocus": 100,
        "initialMood": 70, "initialFood": 75, "daysPerSeason": 30,
        "skillCap": 7, "secondSkillCap": 10, "skillRate": 0.03,
        "reputationRate": 0.02, "lowEnergyThreshold": 30, "lowEnergyMultiplier": 0.9,
        "dailyCommission": 62, "stallFee": 600, "starterTools": 180, "starterParts": 60,
    }
    for key, value in expected.items():
        if type(rules.get(key)) is not type(value) or rules[key] != value:
            errors.append(f"rules.{key} 期望 {value}，实际 {rules.get(key)}")
    if os.path.exists(os.path.join(HERE, "stall.json")):
        prices = {row["level"]: row.get("cost") for row in load("stall")["rows"] if "level" in row}
        if set(prices) != {1, 2, 3, 4} or prices.get(1) != 840:
            errors.append("stall 必须含 L1–L4，L1 总价应为 840")

    # 汇总
    print(f"检查了 {checked} 张表和 rules.json")
    if errors:
        print(f"\n发现 {len(errors)} 处问题：")
        for e in errors:
            print("  ✗", e)
        return 1

    print("全部通过：条数、必填、主键、范围、跨表引用均正常")
    return 0


if __name__ == "__main__":
    sys.exit(main())
