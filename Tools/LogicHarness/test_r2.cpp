#include "Systems/LifeSession.h"
#include "Core/DataTable.h"
#include "TestCase.h"
#include <climits>
#include <fstream>

namespace
{
using namespace JiangAn;
using K = EStatKind;
using G = EGrowth;
#define REQUIRE(Expr) do { if (!(Expr)) { \
    std::fprintf(stderr, "%s:%d failed: %s\n", __FILE__, __LINE__, #Expr); return false; \
} } while (false)

bool TestGrowth()
{
    FLifeSession A;
    auto& V = A.Vitals;
    int Changes = 0;
    A.Events.Subscribe(EGameEvent::CapChanged, [&](const FEventPayload&) { ++Changes; });
    CASE("T-VIT-002", V.Get(K::Hunger).Cap == 100 && !V.AddCap(K::Hunger, G::Gym) && V.Get(K::Hunger).Cap == 100);
    REQUIRE(!V.AddCap(K::Focus, G::Gym) && !Changes);
    REQUIRE(V.AddCap(K::Stamina, G::Morning) == 1 && V.Get(K::Stamina).Value == 96);
    REQUIRE(V.AddCap(K::Stamina, G::Gym) == 2 && V.Get(K::Stamina).Value == 90 && V.Get(K::Mood).Value == 73);
    REQUIRE(V.AddCap(K::Stamina, G::Gym) == 2 && V.AddCap(K::Stamina, G::Gym) == 1);
    REQUIRE(V.AddCap(K::Focus, G::FinishBook) == 3 && V.AddCap(K::Focus, G::Read) == 1);
    REQUIRE(!V.AddCap(K::Stamina, G::Morning) && !V.AddCap(K::Focus, G::Read) && Changes == 6);
    REQUIRE(A.Snapshot().Meta.Hour == 11 && A.Snapshot().Progress.HalfHour == 1);
    CASE("T-VIT-006", V.Get(K::Stamina).Cap == 106 && V.Get(K::Focus).Cap == 104 && V.Get(K::Focus).Value == 75);
    REQUIRE(V.AddCap(K::Mood, G::Custom) == 5);
    for (int I = 1; I < 7; ++I) REQUIRE(A.NextDay());
    REQUIRE(A.Snapshot().Progress.EnergyGain == 6 && A.Snapshot().Progress.FocusGain == 4);
    FSaveGame Restored;
    REQUIRE(FSaveSystem::Save("week.dat", A.Snapshot()) && FSaveSystem::Load("week.dat", Restored));
    FLifeSession B(Restored);
    auto& W = B.Vitals;
    REQUIRE(!W.AddCap(K::Stamina, G::Morning) && !W.AddCap(K::Focus, G::Read));
    Restored.Progress.EnergyGain = 7;
    REQUIRE(!FSaveSystem::Save("week.dat", Restored));
    REQUIRE(B.NextDay());
    const auto& P = B.Snapshot().Progress;
    CASE("T-VIT-007", B.Snapshot().Meta.Day == 8 && !P.EnergyGain && !P.FocusGain && !P.Training[0]);
    REQUIRE(!W.AddCap(K::Mood, G::Custom) && P.MoodAwards[2] == 1);
    for (int Week = 2; Week <= 13; ++Week)
    {
        W.Adjust(K::Stamina, INT_MAX);
        W.Adjust(K::Focus, INT_MAX);
        for (int N = 0; N < 3; ++N) W.AddCap(K::Stamina, G::Gym);
        for (int N = 0; N < 2; ++N) W.AddCap(K::Focus, G::Read);
        if (Week == 4) REQUIRE(W.SafeHours() == 10 && W.UnlockTier(K::Stamina) == 1);
        if (Week < 13) for (int I = 0; I < 7; ++I) REQUIRE(B.NextDay());
    }
    CASE("T-VIT-003", W.Get(K::Stamina).Cap == 150 && W.SafeHours() == 12 && !W.AddCap(K::Stamina, G::Morning));
    CASE("T-VIT-004", W.Get(K::Focus).Cap == 150 && W.UnlockTier(K::Focus) == 2 && !W.AddCap(K::Focus, G::Read));
    for (int I = 0; I < 20; ++I) REQUIRE(W.AddCap(K::Mood, G::Display) == 1);
    REQUIRE(!W.AddCap(K::Mood, G::Display));
    for (int I = 0; I < 10; ++I) REQUIRE(W.AddCap(K::Mood, G::Scene) == 2);
    CASE("T-VIT-005", W.AddCap(K::Mood, G::Friendship) == 5 && W.Get(K::Mood).Cap == 150 &&
         W.UnlockTier(K::Mood) == 2 && !W.AddCap(K::Mood, G::Secret));
    for (auto Kind : {K::Stamina, K::Focus, K::Mood, K::Hunger})
    {
        W.Adjust(Kind, INT_MAX);
        CASE("T-VIT-008", W.Get(Kind).Value == W.Get(Kind).Cap);
        W.Adjust(Kind, INT_MIN);
        REQUIRE(W.Get(Kind).Value == 0);
    }
    W.Adjust(K::Mood, 25);
    CASE("T-VIT-009", W.Get(K::Mood).IsWarning());
    W.Adjust(K::Mood, 19);
    REQUIRE(W.Get(K::Mood).IsWarning());
    W.Adjust(K::Mood, 1);
    REQUIRE(!W.Get(K::Mood).IsWarning());
    return FSaveSystem::Save("full.dat", B.Snapshot());
}

bool TestRecoveryR2()
{
    FSaveGame S;
    REQUIRE(FSaveSystem::Deserialize("JA1,1,7,60,90,75,70,5,1", S));
    FLifeSession Old(S);
    REQUIRE(Old.Snapshot().Economy.Cash == 60 && Old.Snapshot().Vitals.Energy == 90 &&
            Old.Vitals.Get(K::Focus).Value == 100 && !Old.Economy.OpenStall());
    FLifeSession A;
    auto& V = A.Vitals;
    REQUIRE(V.RecoveryStop() == ERecovery::None && A.Economy.Spend(40));
    V.Adjust(K::Focus, -100);
    REQUIRE(V.RecoveryStop() == ERecovery::Rest && !V.AddCap(K::Focus, G::Read));
    V.Adjust(K::Mood, -70);
    REQUIRE(V.RecoveryStop() == ERecovery::River);
    V.Adjust(K::Mood, 70);
    V.Adjust(K::Stamina, -100);
    REQUIRE(V.RecoveryStop() == ERecovery::River);
    V.Adjust(K::Hunger, -75);
    for (int I = 0; I < 4; ++I) REQUIRE(A.Tick());
    REQUIRE(A.Snapshot().Meta.Hour == 11 && V.RecoveryStop() == ERecovery::Food && V.Get(K::Mood).Value == 66);
    for (int I = 0; I < 12; ++I) REQUIRE(A.Tick());
    REQUIRE(V.RecoveryStop() == ERecovery::Lodging && A.Tick() && A.Snapshot().Meta.Day == 2);
    V.Sleep();
    REQUIRE(V.Get(K::Stamina).Value == 13 && V.Get(K::Focus).Value == 22);
    REQUIRE(A.NextDay() && A.NextDay() && A.Snapshot().Progress.SickDays == 2);
    V.EatNoodles();
    REQUIRE(V.Get(K::Hunger).Value == 45 && V.Get(K::Stamina).Value == 23);
    REQUIRE(!A.Economy.Settle({100, 2, EBank::North, ECommission::Physical}));
    REQUIRE(A.Economy.Settle({100, 2}) && A.Snapshot().Economy.Cash == 45);
    return A.NextDay() && A.NextDay() && A.Snapshot().Progress.SickDays == 0;
}

bool TestEconomy()
{
    FSaveGame S;
    S.Economy.Skill = 3;
    S.Economy.Cash = 839;
    FLifeSession Poor(S);
    REQUIRE(!Poor.Economy.OpenStall() && Poor.Snapshot().Economy.Cash == 839 && !Poor.Snapshot().Economy.Stall);
    S.Economy.Cash = 840;
    S.Economy.Skill = 2;
    FLifeSession A(S);
    auto& E = A.Economy;
    const auto& Cash = A.Snapshot().Economy.Cash;
    int Levels = 0, Days = 0;
    A.Events.Subscribe(EGameEvent::StallUpgraded, [&](const FEventPayload& Event) { Levels = Event.Value; });
    A.Events.Subscribe(EGameEvent::JobFinished, [&](const FEventPayload&) { ++Days; });
    REQUIRE(E.MealPrice() == 12 && !E.OpenStall() && Cash == 840 && !Levels);
    REQUIRE(E.SetSkill(3) && E.MealPrice() == 16 && E.OpenStall() && Cash == 0 && Levels == 1);
    REQUIRE(!E.OpenStall() && !E.UpgradeStall() && !E.Spend(-1) && !E.Spend(1));
    REQUIRE(!E.Settle({}) && !Days && E.Settle({1000, 8, EBank::North, ECommission::Regular}));
    REQUIRE(Cash == 1137 && Days == 1 && !E.UpgradeStall() && !E.OpenStall() && Cash == 1137);
    REQUIRE(!E.Settle({100, 2}) && Cash == 1137 && Days == 1);
    FSaveGame Back;
    REQUIRE(FSaveSystem::Save("cash.dat", A.Snapshot()) && FSaveSystem::Load("cash.dat", Back));
    FLifeSession B(Back);
    REQUIRE(!B.Economy.Settle({100, 2}) && B.Snapshot().Progress.Reputation[0] == 1);
    REQUIRE(A.NextDay() && E.Settle({1000, 8, EBank::East, ECommission::None, true, 0, 75}));
    REQUIRE(A.Snapshot().Progress.StallFunds == 1000 && E.UpgradeStall() && Levels == 2 && Cash == 1137);
    REQUIRE(A.NextDay() && E.Settle({1500, 6, EBank::East, ECommission::None, true}));
    REQUIRE(!E.UpgradeStall() && E.SetSkill(5) && E.UpgradeStall() && Levels == 3);
    REQUIRE(A.NextDay() && E.Settle({1600, 6, EBank::East, ECommission::None, true}));
    REQUIRE(!E.UpgradeStall() && E.SetSkill(6) && E.MealPrice() == 24 && E.UpgradeStall() && Levels == 4);
    REQUIRE(!E.UpgradeStall() && !E.SetSkill(8) && !E.Invest());
    REQUIRE(FSaveSystem::Save("cash.dat", A.Snapshot()));

    S.Economy = {};
    S.Economy.Cash = 1000;
    S.Economy.Stall = 4;
    S.Economy.Skill = 7;
    S.Progress.Reputation[0] = 5;
    S.Vitals.Energy = 30;
    S.Vitals.Focus = 40;
    S.Vitals.Mood = 30;
    FLifeSession C(S);
    const FWorkDay Full{100, 8, EBank::North, ECommission::Regular, true, 40};
    auto Bill = C.Economy.DailyIncome(Full);
    REQUIRE(Bill.IsSet() && Bill.GetValue().Wage == 306 && Bill.GetValue().Gross() == 408 && Bill.GetValue().Net() == 353);
    REQUIRE(!C.Economy.Settle({INT_MAX, 8}) && !C.Economy.Settle({-1}) && !C.Economy.Settle({0, 17}));
    for (auto Kind : {K::Stamina, K::Focus, K::Mood})
    {
        C.Vitals.Adjust(Kind, -1);
        Bill = C.Economy.DailyIncome(Full);
        REQUIRE(Bill.GetValue().Wage == 276 && Bill.GetValue().Assets == 40 &&
                Bill.GetValue().Commission == (Kind == K::Mood ? 56 : 62));
        C.Vitals.Adjust(Kind, 1);
    }
    for (auto Kind : {K::Stamina, K::Focus, K::Mood}) C.Vitals.Adjust(Kind, -1);
    REQUIRE(C.Economy.DailyIncome(Full).GetValue().Wage == 276);
    REQUIRE(C.Economy.Settle(Full) && C.Snapshot().Economy.Cash == 1317 && C.Snapshot().Progress.Reputation[0] == 5);
    REQUIRE(C.NextDay() && C.NextDay() && C.Snapshot().Economy.Cash == 1262);
    S.Economy.Stall = 0;
    S.Progress.LastContact[0] = 1;
    FLifeSession D(S);
    for (int I = 0; I < 30; ++I) REQUIRE(D.NextDay());
    REQUIRE(D.Snapshot().Progress.Reputation[0] == 4 && D.Snapshot().Progress.Reputation[1] == 0);
    return true;
}

bool TestExtras()
{
    for (const int Cap : {100, 119, 120, 149, 150})
    {
        const int Hours = Cap < 120 ? 8 : Cap < 150 ? 10 : 12;
        FSaveGame Day;
        Day.Vitals.EnergyCap = Cap;
        FLifeSession Shift(Day);
        REQUIRE(Shift.Vitals.SafeHours() == Hours && Shift.Economy.Settle({50, Hours}) && Shift.NextDay());
        REQUIRE(!Shift.Snapshot().Progress.Overworked);
        REQUIRE(Shift.Economy.Settle({50, Hours + 1}) && Shift.NextDay() && Shift.Snapshot().Progress.Overworked);
    }
    FSaveGame Evening;
    Evening.Meta.Hour = 22;
    FLifeSession Late(Evening);
    REQUIRE(Late.Vitals.AddCap(K::Stamina, G::Morning) && Late.Snapshot().Progress.HalfHour == 1);
    REQUIRE(FSaveSystem::Save("late.dat", Late.Snapshot()) && FSaveSystem::Load("late.dat", Evening));
    FLifeSession Resume(Evening);
    REQUIRE(!Resume.Vitals.AddCap(K::Focus, G::Read) && Resume.Snapshot().Vitals.Focus.GetValue() == 100);
    REQUIRE(Resume.Vitals.AddCap(K::Stamina, G::Morning) && Resume.Snapshot().Meta.Hour == 23);
    REQUIRE(!Resume.Vitals.AddCap(K::Stamina, G::Morning) && Resume.Tick() && Resume.Snapshot().Meta.Day == 2);
    FSaveGame S;
    S.Meta.Playthrough = 2;
    S.Economy.Cash = 9000;
    FLifeSession A(S);
    auto& E = A.Economy;
    const auto& Cash = A.Snapshot().Economy.Cash;
    REQUIRE(E.SetSkill(8) && !E.Invest() && E.SetSkill(9) && E.Invest() && Cash == 1000 && !E.Invest());
    REQUIRE(E.Rent() && Cash == 360 && !E.Rent() && A.Snapshot().Progress.RentUntil == 30);
    REQUIRE(E.Settle({0, 12, EBank::East, ECommission::Regular}) && Cash == 462);
    REQUIRE(A.NextDay() && A.Snapshot().Vitals.Energy == 88 && A.Snapshot().Vitals.Mood == 64);
    REQUIRE(E.DailyIncome({100, 8}).GetValue().Wage == 114 && !E.SettleContract(EBank::East, true));
    for (int Day = 3; Day <= 7; ++Day) REQUIRE(A.NextDay());
    REQUIRE(E.SettleContract(EBank::East, true) && Cash == 752 && !E.SettleContract(EBank::East, false));
    for (int Day = 8; Day <= 14; ++Day) REQUIRE(A.NextDay());
    REQUIRE(E.SettleContract(EBank::East, false) && Cash == 972 && !A.Snapshot().Progress.Reputation[1]);
    return FSaveSystem::Save("investment.dat", A.Snapshot());
}
}

bool SimulateRoutes(const char* Report);

bool TestR2(const char* Report)
{
    if (!TestGrowth() || !TestRecoveryR2() || !TestEconomy() || !TestExtras()) return false;
    std::puts("R2 growth, recovery, transactions, migration: PASS");
    return SimulateRoutes(Report);
}
