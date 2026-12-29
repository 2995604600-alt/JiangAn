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
        "springRain": 40, "summerRain": 30, "autumnRain": 25, "winterRain": 0,
        "skillCap": 7, "secondSkillCap": 10, "skillRate": 0.03,
        "reputationRate": 0.02, "lowEnergyThreshold": 30, "lowEnergyMultiplier": 0.9,
        "dailyCommission": 62, "stallFee": 600, "starterTools": 180, "starterParts": 60,
        "lowFocusThreshold": 40, "lowMoodThreshold": 30, "warningRatio": 0.3,
        "hungerThreshold": 20, "hungryRecovery": 0.5, "lowMoodCommission": 0.9,
        "physicalThreshold": 20, "sickAfterDays": 3, "sickDays": 2, "sickMultiplier": 0.5,
        "workHoursBase": 8, "workHoursTrained": 10, "workHoursMax": 12,
        "overworkEnergy": 12, "overworkMood": 6, "overworkMultiplier": 0.9,
        "reputationCap": 5, "decayDays": 30, "commissionReputation": 1,
        "openSkill": 3, "canopySkill": 3, "cabinetSkill": 5, "doubleStallSkill": 6,
        "supplyRate": 0.35,
        "basicMeal": 12, "regularMeal": 16, "premiumMeal": 24,
        "innPrice": 20, "monthlyRent": 600, "utilities": 40, "rentDays": 30,
        "contractSkill": 6, "contractPay": 90, "contractFine": 60,
        "investmentSkill": 9, "investmentCost": 8000, "dividend": 40,
        "baseCargo": 2, "extraBoxPay": 5, "carRepair": 20, "deliveryHalfHours": 8,
        "petTrustMid": 50, "petTrustHigh": 80, "petMoodLow": 1, "petMoodMid": 5,
        "petMoodHigh": 8, "orangeExtra": 1, "petMeal": 30, "petPats": 3,
        "petPatTrust": 2, "petPlayMood": 3, "petNeglectDays": 3, "petLostDays": 7,
        "petTrustLoss": 20, "petHungerLimit": 20, "petHungerLoss": 5, "hostMeal": 40,
        "hostFriendship": 2, "shelfSlots": 6,
    }
    for key, value in expected.items():
        if type(rules.get(key)) is not type(value) or rules[key] != value:
            errors.append(f"rules.{key} 期望 {value}，实际 {rules.get(key)}")
    if os.path.exists(os.path.join(HERE, "stall.json")):
        stalls = {row["level"]: (row.get("cost"), row.get("mult"), row.get("upkeep"))
                  for row in load("stall")["rows"] if "level" in row}
        if stalls != {1: (840, 1, 15), 2: (1000, 1.35, 22), 3: (1800, 1.75, 32), 4: (3000, 2.3, 55)}:
            errors.append("stall 的价格、乘数或日维护费与 25 的四级摊位不符")

    if os.path.exists(os.path.join(HERE, "gameplay.json")) and os.path.exists(os.path.join(HERE, "items.json")):
        items = {r["id"]: r for r in load("items")["rows"]}
        lines = {r["id"]: r for r in load("gameplay")["rows"]}
        for key, count, half, stamina in [("G-COOK",8,1,2), ("G-FARM",5,1,1), ("G-FISH",4,2,0),
                                          ("G-GATHER",8,4,8), ("G-FIX",8,2,6)]:
            row = lines.get(key, {})
            if key == "G-FISH" and row.get("fishery") != {"chance": 57, "bookBonus": 10, "rareChance": 10, "respect": 2, "ticket": 2, "deposit": 10, "rental": 3, "pack": 1, "uses": 3, "buyback": [4, 9, 0, 14, 26]}:
                errors.append("G-FISH 钓率、东翼收费或收购价与定稿不符")
            actions = row.get("actions")
            if (row.get("halfHours"), row.get("stamina")) != (half, stamina):
                errors.append(f"{key} 用时或体力与 29 不符")
            if not isinstance(actions, list) or len(actions) != count:
                errors.append(f"{key} 需要 {count} 个选项")
                continue
            for i, action in enumerate(actions, 1):
                if not isinstance(action, dict) or not action.get("name"):
                    errors.append(f"{key} 第 {i} 项缺名称")
                    continue
                refs = action.get("inputs", [])
                if not isinstance(refs, list):
                    errors.append(f"{key} 第 {i} 项配方格式错误")
                    continue
                for ref in refs + [action.get("purchase"), action.get("tool"), row.get("permit")]:
                    if ref is not None and (not isinstance(ref,str) or ref not in items):
                        errors.append(f"{key} 未知商品 {ref}")
                if key == "G-COOK" and (not refs or action.get("output") != f"dish.{i}" or action.get("fee")):
                    errors.append(f"菜谱 {i} 必须只消耗食材且保留成品编号")
                if key == "G-FISH" and (not action.get("catchIds") or not set(action["catchIds"]) <= {21,22,23,24}):
                    errors.append(f"鱼饵 {i} 对应的鱼不在四格图鉴内")
        if sum(items.get(k, {}).get("price", 0) for k in ("M03","M08","M10")) != 23:
            errors.append("红烧肉材料合计应为 23 元")

    try:
        contacts = load("relations")
        people = contacts["people"]
        policy = contacts["story"]
        expected = {
            "affiliate": 300,
            "affiliateFriend": 2,
            "keepPercent": 70,
            "postage": 300,
            "shopSkill": 8,
            "shopFriend": 5,
            "homeFriend": 3,
            "hillFriend": 2,
            "crossings": 3,
            "community": 5,
            "chapterCash": 3000,
            "chapterRep": 3,
            "secondCash": 300,
            "skillKeep": 50,
            "trainingKeep": 30,
            "repLoss": 1,
            "remindDay": 90,
            "remindInterval": 30,
            "cableFare": 4,
            "cableClose": 21,
            "cableTime": 1,
            "busFare": 2,
            "marketSkill": 2,
            "marketOpen": 17,
            "marketClose": 23,
            "batch": 36,
            "units": 8,
            "price": 6,
            "warmHour": 11,
            "hotHour": 15,
            "warmLoss": 6,
            "hotLoss": 12,
            "rainLoss": 4,
            "netOpen": 8,
            "bathOpen": 10,
            "cafeOpen": 8,
            "loan": 100,
            "friendCap": 5,
            "axisCap": 100,
            "workRespect": 2,
            "chatFocus": 2,
            "chatMood": 5,
            "goodMood": 50,
            "chatGain": 2,
            "helpEnergy": 5,
            "helpTime": 2,
            "helpDebt": 2,
            "helpMood": 8,
            "heartStart": 20,
            "lover": 70,
            "engage": 90,
            "dateTime": 6,
            "dateEnergy": 10,
            "dateFocus": 5,
            "dateMood": 15,
            "dateGain": 8,
            "weeklyDates": 2,
            "questBase": 30,
            "questStep": 10,
            "questMood": 8,
            "sortCost": 13,
            "sortFood": 12,
            "sortWage": 36,
            "sortHours": 2,
            "sortClose": 21,
            "fixCost": 18,
            "fixFood": 15,
            "fixWage": 25,
            "fixHours": 3,
            "fixClose": 19,
            "fixMood": 4,
            "minMood": 10
        }
        expected.update({'marketRep': 3, 'sellerClose': 40, 'hiddenDay': 20, 'hiddenGain': 5, 'toolCap': 3, 'gatherGoal': 10, 'parkMood': 5, 'axisWeight': 3, 'albumSize': 47, 'earlyEnd': 10, 'eveningStart': 17, 'eveningEnd': 20, 'nightStart': 18, 'coastStart': 17, 'friendGain': 1, 'lookTime': 1, 'lookMood': 6, 'lookRain': 8})
        if policy != expected or any(type(v) is not int for v in policy.values()):
            errors.append("章节、交情或二周目配置与定稿不一致")
        goods = contacts["goods"]
        if len(goods) != 12 or len(set(goods)) != 12 or not set(goods) <= {x["id"] for x in load("items")["rows"]}:
            errors.append("物产图鉴须映射到 12 种不同商品")
        if len(contacts["hidden"]) != 15 or any(not (0 <= x["stop"] < 8 and 0 <= x["axis"] <= 3 and x["text"]) for x in contacts["hidden"]):
            errors.append("二周目隐藏剧情配置错误")
        if len(people) != 25 or len({p["id"] for p in people}) != 25:
            errors.append("人物编号或人数不符")
        if {r["id"] for r in contacts["romance"]} != {"man", "hang", "tang", "snow"}:
            errors.append("恋心角色与 17 不符")
        for i, person in enumerate(people):
            if len(person["lines"]) != (20 if i < 10 else 12) or [e["minimum"] for e in person["events"]] != [60,60,60,60,80]:
                errors.append(f"{person['name']} 台词或支线门槛错误")
            if any(not 0 <= person[k] <= 100 for k in ("respect", "close", "debt")):
                errors.append(f"{person['name']} 三轴初值越界")
    except (OSError, ValueError, KeyError, TypeError) as exc:
        errors.append(f"relations.json 配置错误 {exc}")

    # 汇总
    print(f"检查了 {checked} 张表、rules.json 和 relations.json")
    if errors:
        print(f"\n发现 {len(errors)} 处问题：")
        for e in errors:
            print("  ✗", e)
        return 1

    print("全部通过：条数、必填、主键、范围、跨表引用均正常")
    return 0


if __name__ == "__main__":
    sys.exit(main())
