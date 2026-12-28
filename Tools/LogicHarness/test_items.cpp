#include "Systems/LifeSession.h"
#include "Core/DataTable.h"
#include "TestCase.h"

bool TestItems()
{
    using namespace JiangAn;
    using C=ECounter;
    FSaveGame Seed;
    Seed.Vitals.Food=18;
    Seed.Economy.Cash=1500;
    FLifeSession L(Seed);
    auto& B=L.Items;
    const auto& S=L.Snapshot();
    std::set<FName> Seen;
    int Types[6]={};
    for (const auto& P:B.Products())
    {
        CASE("T-ITM-001",B.Find(P.Key)==&P && !P.Detail.IsEmpty());
        if (Seen.insert(P.Row->Id).second) ++Types[int(P.Kind)];
    }
    CASE("T-ITM-001",Seen.size()==100 && Types[1]==25 && Types[2]==30 && Types[3]==15 &&
        Types[4]==10 && Types[5]==20 && B.Find("I20")->Row->Price==45);
    int Used=0;
    L.Events.Subscribe(EGameEvent::ItemUsed,[&](const FEventPayload&){++Used;});
    CASE("T-ITM-002",!B.Buy("I01",C::Books).Ok && !B.Take("I01").Ok && B.Buy("I01",C::Noodles).Ok);
    CASE("T-ITM-002",S.Economy.Cash==1488 && S.Vitals.Food==48 && S.Progress.HalfHour==1 &&
        Used==1 && !B.Count("I01") && !B.Used());
    CASE("T-ITM-003",B.ToolIncome("修车委托",40)==40 && B.Buy("C23",C::Tools).Ok &&
        B.ToolIncome("修车委托",40)==56 && B.ToolIncome("修电路委托",30)==30 && B.Count("C23")==1);
    CASE("T-ITM-004",B.Capacity()==8 && B.Buy("E12",C::Outfit).Ok && B.Capacity()==8 &&
        B.Use("E12",true).Ok && B.Capacity()==10 && B.Used()==1);
    CASE("T-ITM-004",B.Take("E09").Ok && B.Use("E09",true).Ok && !B.CarryCost(16) &&
        B.Take("E11").Ok && B.Use("E11",true).Ok && !B.Equipped("E09") && B.CarryCost(16)==8);
    CASE("T-ITM-004",B.Take("E06").Ok && B.Use("E06",false).Ok && B.WalkSpeed()==1.05);
    FWorkDay Shift;
    Shift.BaseWage=96;
    CASE("T-ITM-004",B.Take("E01").Ok && B.Use("E01",true).Ok);
    Shift.EfficiencyPercent=B.CarryBonus();
    CASE("T-ITM-004",L.Economy.DailyIncome(Shift).GetValue().Wage==106);
    CASE("T-ITM-005",!B.Redeem("V07") && B.Buy("V07",C::River).Ok &&
        B.Redeem("V07") && B.Redeem("V07") && B.HasPermit("V07") && B.Used()==1);
    CASE("T-ITM-005",B.Take("V05").Ok && B.Redeem("V05") && !B.Redeem("V05"));
    CASE("T-ITM-006",B.Buy("M01",C::Supplies).Ok && B.Use("M01",true).Message=="这是材料" && B.Count("M01")==1);
    for (int I=0;I<8*9;++I) CASE("T-ITM-007",B.Take("C08").Ok);
    CASE("T-ITM-007",B.Used()==10 && !B.Use("E12",true).Ok && B.Equipped("E12"));
    const auto Money=S.Economy.Cash;
    CASE("T-ITM-007",B.Buy("C06",C::Noodles).Message=="背包已满" && !B.Take("C08").Ok &&
        S.Economy.Cash==Money && B.Buy("I05",C::Noodles).Ok && B.Take("V08").Ok);
    CASE("T-ITM-009",B.Use("C08",true).Ok && B.Count("C08")==71 && B.Buy("C08",C::Noodles).Ok && B.Used()==10);
    CASE("T-ITM-009",!B.Buy("E12",C::Outfit).Ok && !B.Buy("V07",C::River).Ok && S.Economy.Cash==Money-12);
    CASE("T-ITM-004",B.Expand().Ok && !B.Expand().Ok && B.Capacity()==12 && B.Use("E12",true).Ok && B.Capacity()==12);
    CASE("T-ITM-009",B.Buy("C14.1",C::Books).Ok && B.Buy("C14.4",C::Books).Ok &&
        B.Used()==12 && B.Use("C14.4",true).Ok && B.Count("C14.1")==1 && S.Vitals.FocusCap==103);
    CASE("T-ITM-009",B.Valid(S) && FSaveSystem::Save("bag.ja9",S));
    FSaveGame Reload;
    CASE("T-ITM-009",FSaveSystem::Load("bag.ja9",Reload) && B.Valid(Reload));
    FLifeSession Loaded(Reload);
    CASE("T-ITM-009",Loaded.Items.ToolIncome("修车委托",40)==61 && Loaded.Items.Capacity()==12 &&
        Loaded.Items.Equipped("E11") && Loaded.Items.Count("C08")==72 && Loaded.Items.HasPermit("V07"));
    Reload.Inventory["r3.bag.M01"]=999;
    CASE("T-ITM-007",!B.Valid(Reload));
    FLifeSession Fresh(Seed);
    auto& I=Fresh.Items;
    CASE("T-ITM-009",I.Take("C06").Ok && !I.Use("C06",false).Ok && I.Use("C06",true).Ok &&
        Fresh.Snapshot().Vitals.Food==33 && !I.Count("C06"));
    for (int N=0;N<7;++N) CASE("T-ITM-005",I.Buy("C14.2",C::Books).Ok && I.HasPermit("V06")==(N==6));
    CASE("T-ITM-005",Fresh.Snapshot().Economy.Cash==1444);
    CASE("T-ITM-002",Fresh.AdvanceHalfHours(31) && !I.Buy("I16",C::Pharmacy).Ok &&
        I.Buy("I11",C::Cafe).Ok && !I.Buy("I01",C::Noodles).Ok && Fresh.Snapshot().Economy.Cash==1434);
    return true;
}
