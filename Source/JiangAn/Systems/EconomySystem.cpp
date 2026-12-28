#include "EconomySystem.h"
#include "../Core/DataTable.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace JiangAn
{
namespace
{
constexpr int32 MaxMoney = 1000000000; // 与存档上限一致
bool IsBank(EBank Bank) { return Bank == EBank::North || Bank == EBank::East; }
}

bool FEconomySystem::SetSkill(int32 Skill)
{
    const auto& R = FDataTable::Get().Rules();
    if (Skill < 0 || Skill > (State.Meta.Playthrough == 1 ? R.SkillCap : R.SecondSkillCap)) return false;
    State.Economy.Skill = Skill;
    return true;
}

bool FEconomySystem::Spend(int32 Amount)
{
    if (Amount <= 0 || Amount > State.Economy.Cash) return false;
    State.Economy.Cash -= Amount;
    State.Progress.StallFunds = std::min(State.Progress.StallFunds, State.Economy.Cash);
    return true;
}

int32 FEconomySystem::MealPrice() const
{
    const auto& R = FDataTable::Get().Rules();
    return State.Economy.Skill < 3 ? R.BasicMeal : State.Economy.Skill < 6 ? R.RegularMeal : R.PremiumMeal;
}

bool FEconomySystem::Rent()
{
    const auto& R = FDataTable::Get().Rules();
    if (State.Meta.Day <= State.Progress.RentUntil || !Spend(R.MonthlyRent + R.Utilities)) return false;
    State.Progress.RentUntil = State.Meta.Day + R.RentDays - 1;
    return true;
}

bool FEconomySystem::BuyLevel(int32 Level, int32 MinimumSkill)
{
    const auto* Row = FDataTable::Get().FindStall(Level);
    auto& E = State.Economy;
    if (!Row || E.Stall + 1 != Level || E.Skill < MinimumSkill ||
        (Level > 1 && State.Progress.StallFunds < Row->Cost) || !Spend(Row->Cost)) return false;
    E.Stall = Level;
    State.Progress.StallFunds = 0; // 下次升级只累计本级经营所得。
    Events.Publish(EGameEvent::StallUpgraded, {{}, Level, State.Meta.Day, State.Meta.Hour});
    return true;
}

bool FEconomySystem::OpenStall()
{
    // L1 表价已包含摊位、工具和首批配件，不另扣分项。
    return BuyLevel(1, FDataTable::Get().Rules().OpenSkill);
}

bool FEconomySystem::UpgradeStall()
{
    const auto& R = FDataTable::Get().Rules();
    switch (State.Economy.Stall)
    {
    case 1: return BuyLevel(2, R.CanopySkill);
    case 2: return BuyLevel(3, R.CabinetSkill);
    case 3: return BuyLevel(4, R.DoubleStallSkill);
    default: return false;
    }
}

TOptional<FDailyBill> FEconomySystem::DailyIncome(const FWorkDay& Work) const
{
    const auto& Tables = FDataTable::Get();
    const auto& R = Tables.Rules();
    const auto& V = State.Vitals;
    const auto& E = State.Economy;
    const auto& P = State.Progress;
    const auto* Stall = Tables.FindStall(E.Stall);
    if (!IsBank(Work.Bank) || Work.EfficiencyPercent<0 || Work.BaseWage < 0 || Work.Hours < 0 ||
        Work.Hours > FCalendar::LastHour - FCalendar::FirstHour || Work.AssetIncome < 0 ||
        Work.AssetIncome > MaxMoney - R.Dividend || Work.Supplies < 0 ||
        (Work.AtStall && !Stall) || (!Work.AtStall && Work.Supplies)) return {};
    if (Work.Commission != ECommission::None && Work.Commission != ECommission::Regular &&
        Work.Commission != ECommission::Physical) return {};
    if (Work.Commission != ECommission::None && V.Energy < R.PhysicalThreshold) return {};
    if (Work.Commission == ECommission::Physical && (V.Food < R.HungerThreshold || P.SickDays)) return {};

    FDailyBill Bill;
    double Mult = 1.0 + R.SkillRate * E.Skill;
    Mult *= 1.0 + R.ReputationRate * P.Reputation[static_cast<int32>(Work.Bank)];
    if (Work.AtStall)
    {
        Mult *= Stall->Multiplier;
        const auto Cat=State.Assets.find("r3.pet.id");
        if (Cat!=State.Assets.end() && Cat->second==9 && State.Assets.count("r3.pet.mood")) Mult*=1.02;
    }
    Mult *= 1.0 + Work.EfficiencyPercent / 100.0;
    if (V.Energy < R.LowEnergyThreshold || V.Focus.Get(R.InitialFocus) < R.LowFocusThreshold ||
        V.Mood < R.LowMoodThreshold) Mult *= R.LowEnergyMultiplier;
    if (P.Overworked) Mult *= R.OverworkMultiplier;
    if (P.SickDays) Mult *= R.SickMultiplier;
    // 工资只取整一次。用机器精度校正连乘后半元边界的浮点误差。
    const double GrossWage = Work.BaseWage * Mult;
    const double Wage = std::round(GrossWage + GrossWage * std::numeric_limits<double>::epsilon() * 8);
    if (!(Wage >= 0 && Wage <= MaxMoney)) return {};
    Bill.Wage = static_cast<int32>(Wage);
    if (Work.Commission != ECommission::None)
        Bill.Commission = V.Mood < R.LowMoodThreshold ?
            static_cast<int32>(std::round(R.DailyCommission * R.LowMoodCommission)) : R.DailyCommission;
    Bill.Assets = Work.AssetIncome + (P.Invested ? R.Dividend : 0);
    Bill.Upkeep = Stall ? Stall->Upkeep : 0;
    Bill.Supplies = Work.Supplies;
    return Bill;
}

bool FEconomySystem::Settle(const FWorkDay& Work)
{
    auto& E = State.Economy;
    auto& P = State.Progress;
    if (P.SettledDay == State.Meta.Day) return false;
    const auto Quote = DailyIncome(Work);
    if (!Quote.IsSet()) return false;
    const auto& Bill = Quote.GetValue();
    const int64 Cash = E.Cash + Bill.Net();
    const int64 Trading = static_cast<int64>(Work.AtStall ? Bill.Wage : 0) - Bill.Upkeep - Bill.Supplies;
    const int64 Profit = E.Profit + Trading;
    if (Cash < 0 || Cash > MaxMoney || Profit < -MaxMoney || Profit > MaxMoney) return false;

    E.Cash = static_cast<int32>(Cash);
    E.Profit = static_cast<int32>(Profit);
    P.StallFunds = static_cast<int32>(std::clamp<int64>(P.StallFunds + Trading, 0, Cash));
    P.SettledDay = State.Meta.Day;
    P.WorkHours = Work.Hours;
    const int32 Bank = static_cast<int32>(Work.Bank);
    if (Work.BaseWage || Bill.Commission) P.LastContact[Bank] = State.Meta.Day;
    const auto& R = FDataTable::Get().Rules();
    if (Bill.Commission) P.Reputation[Bank] = std::min(R.ReputationCap, P.Reputation[Bank] + R.CommissionReputation);
    Events.Publish(EGameEvent::JobFinished, {{}, static_cast<int32>(Bill.Net()), State.Meta.Day, State.Meta.Hour});
    return true;
}

bool FEconomySystem::SettleContract(EBank Bank, bool Fulfilled)
{
    auto& P = State.Progress;
    auto& E = State.Economy;
    const auto& R = FDataTable::Get().Rules();
    const int32 Week = FCalendar::Week(State.Meta.Day);
    if (!IsBank(Bank) || E.Skill < R.ContractSkill || P.ContractWeek == Week || State.Meta.Day % 7) return false;
    const auto Index = static_cast<int32>(Bank);
    if (Fulfilled)
    {
        if (E.Cash > MaxMoney - R.ContractPay) return false;
        E.Cash += R.ContractPay;
    }
    else
    {
        if (!Spend(R.ContractFine)) return false;
        P.Reputation[Index] = std::max(0, P.Reputation[Index] - 1);
    }
    P.LastContact[Index] = State.Meta.Day;
    P.ContractWeek = Week;
    return true;
}

bool FEconomySystem::Invest()
{
    const auto& R = FDataTable::Get().Rules();
    if (State.Meta.Playthrough != 2 || State.Economy.Skill < R.InvestmentSkill ||
        State.Progress.Invested || !Spend(R.InvestmentCost)) return false;
    State.Progress.Invested = 1;
    return true;
}

void FEconomySystem::OnDay(int32 Day)
{
    auto& P = State.Progress;
    const auto& R = FDataTable::Get().Rules();
    for (int32 I = 0; I < 2; ++I)
    {
        if (P.Reputation[I] && Day - P.LastContact[I] >= R.DecayDays)
        {
            --P.Reputation[I];
            P.LastContact[I] = Day;
        }
    }
}
}
