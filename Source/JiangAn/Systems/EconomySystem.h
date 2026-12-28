#pragma once

#include "../Core/EventBus.h"
#include "../Core/SaveSystem.h"

namespace JiangAn
{
enum class EBank { North, East };
enum class ECommission { None, Regular, Physical };

// 调用方提供当日工单合计。资产只接受已核算的收入，不在这里操作产权。
struct FWorkDay
{
    int32 BaseWage = 0, Hours = 0;
    EBank Bank = EBank::North;
    ECommission Commission = ECommission::None;
    bool AtStall = false;
    int32 AssetIncome = 0, Supplies = 0;
    int32 EfficiencyPercent = 0; // Work-specific gear, before final wage rounding.
};

struct FDailyBill
{
    int32 Wage = 0, Commission = 0, Assets = 0, Upkeep = 0, Supplies = 0;
    int64 Gross() const { return static_cast<int64>(Wage) + Commission + Assets; }
    int64 Net() const { return Gross() - Upkeep - Supplies; }
};

class FEconomySystem
{
public:
    FEconomySystem(FSaveGame& Save, FEventBus& Bus) : State(Save), Events(Bus) {}
    bool SetSkill(int32 Skill);
    bool Spend(int32 Amount);
    int32 MealPrice() const;
    bool Rent();
    bool OpenStall();
    bool UpgradeStall();
    TOptional<FDailyBill> DailyIncome(const FWorkDay& Work) const;
    bool Settle(const FWorkDay& Work);
    bool SettleContract(EBank Bank, bool Fulfilled);
    bool Invest();
    void OnDay(int32 Day);

private:
    bool BuyLevel(int32 Level, int32 MinimumSkill);
    FSaveGame& State;
    FEventBus& Events;
};
}
