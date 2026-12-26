#include "Systems/LifeSession.h"
#include "Core/DataTable.h"
#include <cmath>
#include <fstream>

namespace
{
using namespace JiangAn;

// 只有路线选择、班次、手艺进度和未来消费是测试输入。所有收入与扣款都走正式系统。
struct FRoute
{
    const char* Name;
    int Jobs;
    int SkillDays[7];
    int Base[5]; // 每日合计，下标 0 表示尚未开摊
    int HouseDay;
    bool Sensitivity = false;
};

bool RunRoute(const FRoute& Route, std::ofstream& Output)
{
    const auto& Tables = FDataTable::Get();
    const auto& R = Tables.Rules();
    const auto& House = *Tables.FindHouse("H3");
    const auto Finish = Tables.FindRenovation("精装")->CumCost;
    const bool Standard = Route.Jobs == 2;
    const int Plan[] = {22, 38, 52, 66};
    int Levels[4]{}, Payback[4]{}, Bought = 0, Decorated = 0, FirstNet = 0, LastNet = 0, Day85 = 0;
    int64 Earnings = 0;
    FLifeSession Session;
    auto& Economy = Session.Economy;
    auto& Vitals = Session.Vitals;
    const auto& S = Session.Snapshot();
    const auto& E = S.Economy;
    for (int Day = 1; Day <= 90; ++Day)
    {
        const auto Start = E.Cash;
        int Skill = 0;
        for (int Threshold : Route.SkillDays) if (Day >= Threshold) ++Skill;
        if (!Economy.SetSkill(Skill) || S.Meta.Day != Day) return false;
        if (!Bought && Day >= 21 && S.Progress.RentUntil < Day && !Economy.Rent()) return false;
        if (E.Stall < 4 && (!Standard || Day >= Plan[E.Stall]) &&
            (E.Stall ? Economy.UpgradeStall() : Economy.OpenStall()))
        {
            Levels[E.Stall - 1] = Day;
            Earnings = 0;
        }
        auto Outlay = Start - E.Cash;
        const int TradingLevel = E.Stall;
        const auto Bank = Day <= 10 ? EBank::North : EBank::East;
        FWorkDay Work{Route.Base[E.Stall], Route.Jobs * 4, Bank, ECommission::Regular, E.Stall != 0};
        const auto Quote = Economy.DailyIncome(Work);
        if (!Quote.IsSet()) return false;
        if (Work.AtStall)
        {
            // 按整数百分比四舍五入，避免 350 × 35% 被浮点截成 122 元。
            const auto Percent = std::llround(R.SupplyRate * 100);
            Work.Supplies = static_cast<int>((Quote.GetValue().Wage * Percent + 50) / 100);
        }
        const auto Bill = Economy.DailyIncome(Work).GetValue();
        if (!Economy.Settle(Work) || E.Cash != Start - Outlay + Bill.Net()) return false;
        if (Work.AtStall)
        {
            Earnings += Bill.Wage - Bill.Supplies - Bill.Upkeep;
            if (!Payback[E.Stall - 1] && Earnings >= Tables.FindStall(E.Stall)->Cost)
                Payback[E.Stall - 1] = Day - Levels[E.Stall - 1] + 1;
        }
        const int Contract = Day % 7 == 0 && E.Skill >= R.ContractSkill ? R.ContractPay : 0;
        if (Contract && !Economy.SettleContract(Bank, true)) return false;
        const int Living = Economy.MealPrice() + (Day < 21 ? R.InnPrice : 0);
        if (!Economy.Spend(Living)) return false;
        LastNet = static_cast<int>(Bill.Net()) - Living;
        if (Day == 1) FirstNet = LastNet;
        // 日初利润不足时，允许用当日净经营所得收摊后再升级。新乘数次日才生效。
        if (Standard && E.Stall && E.Stall < 4 && Day >= Plan[E.Stall] && Economy.UpgradeStall())
        {
            Outlay += Tables.FindStall(E.Stall)->Cost;
            Levels[E.Stall - 1] = Day;
            Earnings = 0;
        }
        const int BeforeHousing = E.Cash;
        if (!Bought && Day >= Route.HouseDay && S.Progress.Reputation[1] >= 3 && Economy.Spend(House.Downpay))
            Bought = Day;
        if (Bought)
        {
            const int Age = Day - Bought;
            if (Age && Age % R.RentDays == 0 && Age / R.RentDays <= House.Months && !Economy.Spend(House.Monthly))
                return false;
            if (!Decorated && Age >= (Standard ? 10 : 15) && Economy.Spend(Finish)) Decorated = Day;
        }
        if (Day == 85) Day85 = E.Cash;
        if (E.Cash < 0 || E.Cash != Start - Outlay + LastNet + Contract - (BeforeHousing - E.Cash)) return false;
        Output << Route.Name << ',' << Day << ',' << Start << ',' << Skill << ',' << TradingLevel
               << ',' << E.Stall << ',' << Outlay
               << ',' << Work.BaseWage << ',' << Bill.Wage << ',' << Bill.Commission << ',' << Bill.Supplies
               << ',' << Bill.Upkeep << ',' << Living << ',' << LastNet << ',' << Contract << ','
               << BeforeHousing - E.Cash << ',' << E.Cash << ',' << S.Progress.Overworked << '\n';
        // 用餐和睡眠调用实际恢复逻辑，工种和小游戏还未接入，模拟每日固定消耗。
        Vitals.Adjust(EStatKind::Stamina, -8 * Route.Jobs);
        Vitals.Adjust(EStatKind::Focus, -7 * Route.Jobs);
        Vitals.Adjust(EStatKind::Hunger, -25);
        Vitals.EatNoodles();
        Vitals.Sleep();
        if (Day < 90 && !Session.NextDay()) return false;
    }
    std::printf("%s L1-4=%d/%d/%d/%d payback=%d/%d/%d/%d house=%d decor=%d net=%d->%d D85=%d D90=%d\n",
        Route.Name, Levels[0], Levels[1], Levels[2], Levels[3], Payback[0], Payback[1], Payback[2], Payback[3],
        Bought, Decorated, FirstNet, LastNet, Day85, E.Cash);
    if (!Bought || !Decorated || !Levels[0] || !FSaveSystem::Save(Route.Name, S)) return false;
    if (Standard)
    {
        for (int I = 0; I < 4; ++I)
        {
            if (!Payback[I] || Payback[I] > 21) return false;
            if ((!Route.Sensitivity || I < 3) && Levels[I] != Plan[I]) return false;
        }
        if (Bought != 60 || LastNet < FirstNet * 5) return false;
        if (!Route.Sensitivity && (Decorated != 70 || Day85 < Tables.FindHouse("H4")->Full)) return false;
    }
    return E.Cash > 0;
}
}

bool SimulateRoutes(const char* Report)
{
    const FRoute Routes[] = {
        {"conservative", 1, {8,16,24,41,59,73,91}, {32,108,120,130,138}, 54},
        // 第 60 天付首付。L3 每天一班普通工、一班高薪检修，另跑两班普通工的对照组。
        {"standard", 2, {7,14,22,35,52,58,80}, {43,108,152,95+138,276}, 60},
        {"expansion", 3, {7,14,21,33,44,56,70}, {66,162,228,285,414}, 42},
        // 完美经营仅在开摊后提前一档选工，单班仍限制在 138 以内。
        {"perfect", 3, {7,14,21,33,44,56,70}, {66,228,285,414,414}, 42},
        {"standard_regular", 2, {7,14,22,35,52,58,80}, {43,108,152,95+95,276}, 60, true}
    };
    std::ofstream Output(Report);
    Output << "route,day,start,skill,trading_level,stall,rent_and_stall,base,wage,commission,supplies,upkeep,living,net,contract,housing,cash,overworked\n";
    for (const auto& Route : Routes)
        if (!RunRoute(Route, Output)) return false;
    Output.close();
    return !Output.fail();
}
