#include "VitalsSystem.h"
#include "../Core/DataTable.h"
#include <algorithm>

namespace JiangAn
{
namespace
{
FName StatKey(EStatKind Kind)
{
    switch (Kind)
    {
    case EStatKind::Stamina: return TEXT("stamina");
    case EStatKind::Focus: return TEXT("focus");
    case EStatKind::Mood: return TEXT("mood");
    default: return TEXT("hunger");
    }
}
}

bool FStat::IsWarning() const
{
    return Value < Cap * FDataTable::Get().Rules().WarningRatio;
}

FVitalsSystem::FVitalsSystem(FSaveGame& Save, FEventBus& Bus) : State(Save), Events(Bus)
{
    if (!State.Vitals.Focus.IsSet()) State.Vitals.Focus = FDataTable::Get().Rules().InitialFocus;
}

FStat FVitalsSystem::Get(EStatKind Kind) const
{
    const auto& V = State.Vitals;
    switch (Kind)
    {
    case EStatKind::Stamina: return {V.Energy, V.EnergyCap};
    case EStatKind::Focus: return {V.Focus.GetValue(), V.FocusCap};
    case EStatKind::Mood: return {V.Mood, V.MoodCap};
    default: return {V.Food, V.FoodCap};
    }
}

void FVitalsSystem::Adjust(EStatKind Kind, int32 Delta)
{
    auto& V = State.Vitals;
    const auto& R = FDataTable::Get().Rules();
    if (Kind == EStatKind::Stamina && Delta > 0 && V.Food < R.HungerThreshold)
        Delta = static_cast<int32>(Delta * R.HungryRecovery);
    const auto Stat = Get(Kind);
    const auto Value = static_cast<int32>(std::clamp<int64>(static_cast<int64>(Stat.Value) + Delta, 0, Stat.Cap));
    switch (Kind)
    {
    case EStatKind::Stamina: V.Energy = Value; break;
    case EStatKind::Focus: V.Focus = Value; break;
    case EStatKind::Mood: V.Mood = Value; break;
    case EStatKind::Hunger: V.Food = Value; break;
    }
}

int32 FVitalsSystem::AddCap(EStatKind Kind, EGrowth Source)
{
    if (Kind == EStatKind::Hunger) return 0; // 饱腹固定 100，永不成长。
    auto& V = State.Vitals;
    auto& P = State.Progress;
    const int32 Id = static_cast<int32>(Source);
    const bool Training = Kind != EStatKind::Mood;
    const int32 Start = Kind == EStatKind::Stamina ? 0 : Kind == EStatKind::Focus ? 2 : 4;
    const auto& Row = *FDataTable::Get().FindCap(StatKey(Kind));
    if (Id < Start || Id - Start >= Row.Sources.Num()) return 0;
    const auto& Entry = Row.Sources[Id - Start];
    auto& Count = Training ? P.Training[Id] : P.MoodAwards[Id - Start];
    if (Count >= (Training ? Entry.PerWeek : Entry.Cap)) return 0;

    auto& Cap = Kind == EStatKind::Stamina ? V.EnergyCap : Training ? V.FocusCap : V.MoodCap;
    auto& Weekly = Kind == EStatKind::Stamina ? P.EnergyGain : P.FocusGain;
    int32 Gain = std::min(Entry.Gain, Row.Max - Cap);
    if (Training) Gain = std::min(Gain, Row.WeeklyGain - Weekly);
    if (Gain <= 0) return 0;
    int32 HalfHours = 0;
    if (Training)
    {
        // 31 的四种训练，只有成功提升才消耗状态。
        constexpr int32 Costs[] = {6, 4, 10, 15};
        // 读完一本书为完成奖励，时间已计入阅读。
        constexpr int32 Duration[] = {2, 1, 2, 0};
        HalfHours = Duration[Id];
        if (Get(Kind).Value < Costs[Id] ||
            HalfHours + P.HalfHour > (FCalendar::LastHour - State.Meta.Hour) * 2) return 0;
        Adjust(Kind, -Costs[Id]);
        if (Source == EGrowth::Gym) Adjust(EStatKind::Mood, 3);
        Weekly += Gain;
    }
    ++Count;
    Cap += Gain;
    if (HalfHours) Events.Publish(EGameEvent::TrainingElapsed, {Row.Key, HalfHours, State.Meta.Day, State.Meta.Hour});
    Events.Publish(EGameEvent::CapChanged, {Row.Key, Cap, State.Meta.Day, State.Meta.Hour});
    return Gain;
}

int32 FVitalsSystem::UnlockTier(EStatKind Kind) const
{
    const int32 Cap = Get(Kind).Cap;
    int32 Tier = 0;
    for (const auto& Unlock : FDataTable::Get().FindCap(StatKey(Kind))->Unlocks)
        if (Cap >= Unlock.At) ++Tier;
    return Tier;
}

int32 FVitalsSystem::SafeHours() const
{
    const auto& R = FDataTable::Get().Rules();
    const auto Tier = UnlockTier(EStatKind::Stamina);
    return Tier == 0 ? R.WorkHoursBase : Tier == 1 ? R.WorkHoursTrained : R.WorkHoursMax;
}

ERecovery FVitalsSystem::RecoveryStop() const
{
    const auto& V = State.Vitals;
    if (State.Meta.Hour == FCalendar::LastHour) return ERecovery::Lodging;
    if (!V.Food) return ERecovery::Food;
    if (!V.Energy || !V.Mood) return ERecovery::River;
    if (!V.Focus.GetValue()) return ERecovery::Rest;
    return ERecovery::None;
}

void FVitalsSystem::EatNoodles()
{
    Adjust(EStatKind::Hunger, 45);
    Adjust(EStatKind::Stamina, 10);
    Adjust(EStatKind::Mood, 2);
}

void FVitalsSystem::Sleep()
{
    Adjust(EStatKind::Stamina, 26);
    Adjust(EStatKind::Focus, 22);
    Adjust(EStatKind::Mood, 4);
    Adjust(EStatKind::Hunger, -20);
}

void FVitalsSystem::OnHour(int32 Hour)
{
    if (State.Vitals.Food < FDataTable::Get().Rules().HungerThreshold && Hour > State.Meta.Hour)
        Adjust(EStatKind::Mood, State.Meta.Hour - Hour);
    State.Meta.Hour = Hour;
}

void FVitalsSystem::OnDay(int32 Day)
{
    auto& P = State.Progress;
    const auto& R = FDataTable::Get().Rules();
    if (FCalendar::Week(Day) != FCalendar::Week(State.Meta.Day))
    {
        P.EnergyGain = P.FocusGain = 0;
        P.Training.fill(0);
    }
    P.Overworked = P.WorkHours > SafeHours();
    P.WorkHours = 0;
    P.HalfHour = 0;
    if (P.Overworked)
    {
        Adjust(EStatKind::Stamina, -R.OverworkEnergy);
        Adjust(EStatKind::Mood, -R.OverworkMood);
    }
    if (P.SickDays) --P.SickDays;
    P.TiredDays = State.Vitals.Energy < R.PhysicalThreshold ? P.TiredDays + 1 : 0;
    if (P.TiredDays >= R.SickAfterDays)
    {
        P.SickDays = R.SickDays;
        P.TiredDays = 0;
    }
    State.Meta.Day = Day;
    State.Meta.Hour = FCalendar::FirstHour;
}
}
