#include "Systems/LifeSession.h"
#include "Core/DataTable.h"
#include "TestCase.h"
#include <cmath>
#include <fstream>
#include <sstream>

using namespace JiangAn;

static bool CheckHandoff()
{
    FSaveGame Start;
    Start.Economy.Cash=25000;
    Start.Progress.Reputation[1]=3;
    Start.Assets["r3.friend.chen"]=4;
    Start.Assets["r3.album.1"]=1; // retained knowledge, no owned print
    Start.Assets["quay.chapter.completed"]=6;
    FLifeSession L(Start);
    auto& H=L.Home;
    auto& I=L.Items;
    auto Build=[&](int Room,int Id){return H.Buy(Room,Id).Ok && H.Arrange(Room,Id,true).Ok;};
    auto Visit=[&](int Expected){
        FLifeSession Guest(L.Snapshot());
        auto& G=Guest.Home;
        return G.Invite().Ok && Guest.NextDay() && G.VisitToday()==Expected &&
            G.Friendship()==5 && Guest.Snapshot().Assets.count("r3.visit.ending")==size_t(Expected==5) &&
            Guest.Snapshot().Assets.count("r3.visit.fishing")==size_t(Expected==4);
    };
    for (int Room:{27,29})
        CASE("T-HOM-004",L.Assets.Buy(Room,true) && H.Upgrade(Room,3).Ok && Build(Room,16));
    CASE("T-HOM-006",L.Assets.MoveIn(29) && Visit(1) && Build(29,6) && Visit(2) &&
         Build(29,15) && Visit(3) && Build(29,18) && I.Take("memory.25").Ok &&
         H.Display(29,25,1).Ok && Visit(4));
    CASE("T-HOM-004",Build(29,19) && !H.Display(29,1,2).Ok && !H.Awarded(1) &&
         !H.Display(29,4,2).Ok && !H.Display(29,17,2).Ok);
    CASE("T-HOM-005",H.Photograph(1).Ok && I.Discard("memory.1").Ok && !H.Display(29,1,2).Ok &&
        H.Photograph(1).Ok && H.Photograph(1).Ok && H.Display(29,1,2).Ok && H.Display(29,1,3).Ok &&
        !H.Display(29,1,4).Ok && H.Shown(29)==3 && L.Snapshot().Progress.MoodAwards[0]==2);
    CASE("T-HOM-004",H.Collect(29,3).Ok && !H.Display(27,1,1).Ok && I.Count("memory.1")==1 &&
        Build(27,19) && H.Display(27,1,1).Ok && L.Snapshot().Progress.MoodAwards[0]==2);
    CASE("T-HOM-005",I.Buy("C15.1",ECounter::Books).Ok && I.Use("C15.1",true,true).Ok &&
        Build(29,17) && !H.Display(29,11,3).Ok && !H.Awarded(11));
    CASE("T-HOM-005",I.Buy("C14.1",ECounter::Books).Ok && H.Display(29,17,3).Ok &&
        H.Collect(29,3).Ok && I.Use("C14.1",false).Ok && !H.Display(29,17,3).Ok && H.Awarded(17));
    CASE("T-HOM-005",H.Watch(10,1).Ok && H.Watch(16,1).Ok && H.Display(29,7,3).Ok &&
        H.Display(29,7,4).Ok && H.Awarded(7) && L.Snapshot().Progress.MoodAwards[0]==4);
    CASE("T-HOM-006",Build(29,21));
    for (int Slot=5;Slot<=8;++Slot)
        CASE("T-HOM-006",H.Photograph(2).Ok && H.Display(29,2,Slot).Ok);
    CASE("T-HOM-006",!H.Arrange(29,19,false).Ok && Visit(5) && H.Collect(29,8).Ok && Visit(4) &&
        H.Display(29,2,8).Ok && Visit(5) && L.Snapshot().Progress.MoodAwards[0]==5);
    int Gear=0;
    for (const auto& Product:I.Products())
    {
        if (Product.Kind!=EItemKind::Gear) continue;
        FLifeSession Fresh;
        auto& Bag=Fresh.Items;
        CASE("T-ITM-004",Bag.Take(Product.Key).Ok && Bag.Use(Product.Key,true).Ok && Bag.Equipped(Product.Key)
            && Bag.Use(Product.Key,true).Ok && !Bag.Equipped(Product.Key) && Bag.Valid(Fresh.Snapshot()));
        ++Gear;
    }
    CASE("T-ITM-004",Gear==15);
    // A single rollover pays rental income before the instalment, then tries upkeep.
    FLifeSession Debt(Start);
    auto& A=Debt.Assets;
    CASE("T-AST-003",A.Buy(27,true) && A.SetLet(27,true) && A.Buy(29,false) && A.BuyCar(2).Ok);
    for (int K=0;K<29;++K) CASE("T-AST-003",Debt.NextDay());
    CASE("T-AST-002",Debt.Economy.Spend(Debt.Snapshot().Economy.Cash-396) && Debt.NextDay() &&
        A.LastBill().Rent==4 && A.LastBill().Payments==400 && A.Car().Fees==2 && !A.Car().Ready(31) &&
        !A.PayFees().Ok && A.Valid(Debt.Snapshot()));
    CASE("T-AST-005",Debt.NextDay() && A.LastBill().CarFee==4 && A.Car().Ready(32) &&
        !A.PayFees().Ok && Debt.Snapshot().Economy.Cash==0);
    return true;
}

// Reuse the standard R2 job inputs, never its outputs as grants. Compare the
// independent cash ledger after every day. Only R4 prerequisites are fixtures.
bool TestR3Route(const char* Reference)
{
    if (!CheckHandoff()) return false;
    std::ifstream In(Reference);
    std::string Line;
    FSaveGame Save;
    CASE("T-AST-007",Save.Meta.Day==1 && Save.Economy.Cash==40);
    int Days=0,Extra=0,Gym=0,Read=0,Rotated=0;
    const auto& Rules=FDataTable::Get().Rules();
    constexpr int R=29;
    while (std::getline(In,Line))
    {
        if (Line.rfind("standard,",0)!=0) continue;
        std::istringstream Row(Line);
        std::string Cell;
        std::getline(Row,Cell,',');
        int V[18]{};
        for (int I=1;I<=17;++I)
        {
            CASE("T-AST-007",bool(std::getline(Row,Cell,',')));
            V[I]=std::stoi(Cell);
        }
        const int D=++Days;
        CASE("T-AST-007",D==V[1] && Save.Meta.Day==D);
        // The mortgage is charged on entry to day 90, before work.
        CASE("T-AST-002",Save.Economy.Cash==V[2]-Extra-(D==90?400:0));
        if (D==60) Save.Assets["r3.friend.chen"]=5;
        if (D==89) Save.Assets["quay.chapter.completed"]=6;
        FLifeSession L(Save);
        const auto& S=L.Snapshot();
        auto& A=L.Assets;
        auto& H=L.Home;
        auto& B=L.Items;
        auto& E=L.Economy;
        auto& Stats=L.Vitals;
        const auto& Cash=S.Economy.Cash;
        if (D==60) CASE("T-HOM-006",Stats.AddCap(EStatKind::Mood,EGrowth::Friendship)==5);
        CASE("T-AST-001",E.SetSkill(V[3]));
        if (D==21 || D==51) CASE("T-AST-001",A.Rent());
        if (S.Economy.Stall<V[4]) CASE("T-AST-002",S.Economy.Stall?E.UpgradeStall():E.OpenStall());
        if (D==70)
        {
            CASE("T-HOM-002",Cash==2129 && H.Upgrade(R,2).Ok && Cash==129 && !H.Buy(R,16).Ok &&
                !H.Status(R,16) && Cash==129);
        }
        FWorkDay Work{V[7],8,D<=10?EBank::North:EBank::East,ECommission::Regular,S.Economy.Stall!=0};
        const auto Quote=E.DailyIncome(Work);
        CASE("T-AST-007",Quote.IsSet() && Quote.GetValue().Wage==V[8]);
        if (Work.AtStall) Work.Supplies=int(std::round(Quote.GetValue().Wage*Rules.SupplyRate+1.e-8));
        CASE("T-AST-007",E.Settle(Work) && !E.Settle(Work) && L.AdvanceHalfHours(16));
        if (V[14]) CASE("T-AST-007",E.SettleContract(Work.Bank,true));
        CASE("T-AST-007",E.Spend(E.MealPrice()+(D<21?Rules.InnPrice:0)) && L.AdvanceHalfHours(1));
        Stats.Adjust(EStatKind::Stamina,-16);
        Stats.Adjust(EStatKind::Focus,-14);
        Stats.Adjust(EStatKind::Hunger,-25);
        Stats.EatNoodles();
        if (V[5]!=V[4]) CASE("T-AST-007",E.UpgradeStall());
        if (D==60) CASE("T-AST-001",A.Buy(R,false) && A.MoveIn(R) && A.Contract(R).Next==90);
        // External event inputs from the conditional plan in document 31.
        const bool View=D==24 || D==28 || D==45 || D==76 || D==82;
        const bool Night=D==26 || D==35 || D==55 || D==79 || D==85;
        if (Night)
        {
            CASE("T-HOM-005",L.AdvanceHalfHours(3) && S.Meta.Hour==17 && E.Spend(3));
            Extra+=3;
        }
        if (View || Night)
            CASE("T-HOM-005",L.AdvanceHalfHours(1) && Stats.AddCap(EStatKind::Mood,EGrowth::Scene)==2);
        auto Furnish=[&](int Id){return H.Buy(R,Id).Ok && H.Arrange(R,Id,true).Ok;};
        if (D==70) { CASE("T-HOM-004",Furnish(16) && Furnish(19)); Extra+=250; }
        if (D==76) { CASE("T-HOM-004",Furnish(21) && Furnish(17)); Extra+=240; }
        if (D==82)
        {
            CASE("T-AST-005",A.BuyCar(2).Ok && A.Park(3175,-70,1) && A.BuyPet(2).Ok &&
                 !A.LoadCargo(4).Ok && B.HasPermit("V03") && B.HasPermit("V04"));
            Extra+=730;
        }
        if (D>=82)
        {
            CASE("T-AST-006",A.Care(EPetCare::Feed).Ok && A.Care(EPetCare::Pat).Ok && A.Pet().Food==100);
            Extra+=5;
        }
        if (D==86)
        {
            CASE("T-HOM-002",H.Upgrade(R,3).Ok && Furnish(6) && H.Invite().Ok);
            Extra+=2180;
        }
        if (D==87) CASE("T-HOM-006",H.VisitToday()==5 && S.Assets.count("r3.visit.ending"));
        for (int N=0;N<(D>=87?2:(D>=70 && D<=81?1:0));++N)
        {
            const int Slot=D>=87?2*(D-87)+N+1:D-69;
            const int Id=D>=87?(Slot<=4?Slot+16:Slot<=7?Slot-1:10):(D<=72?D-69:D<=75?D-66:D-65);
            if (D>=87)
            {
                const auto Key=H.Exhibit(H.At(R,Slot))->Key;
                CASE("T-ITM-008",H.Collect(R,Slot).Ok && B.Transfer(Key,true,R).Ok);
                ++Rotated;
            }
            if (Id<=6) CASE("T-HOM-005",H.Photograph(Id).Ok);
            else if (Id<=10)
            {
                bool Got=false;
                for (int Hour:{16,19}) for (int Hall:{1,2})
                    if (!Got && H.Showing(Hour,Hall)==Id) Got=H.Watch(Hour,Hall).Ok;
                CASE("T-HOM-005",Got);
                Extra+=15;
            }
            else
            {
                CASE("T-HOM-005",B.Buy(H.Exhibit(Id)->Key,ECounter::Books).Ok);
                Extra+=Id>16?8:15;
            }
            CASE("T-HOM-007",H.Display(R,Id,Slot).Ok && H.Awarded(Id));
        }
        const int Weekday=(D-1)%7+1;
        if ((D<=56 && (Weekday==1 || Weekday==3 || Weekday==5)) || D==60)
        {
            CASE("T-HOM-007",Stats.AddCap(EStatKind::Stamina,EGrowth::Gym)==2);
            ++Gym;
        }
        if ((D<=84 && (Weekday==2 || Weekday==4)) || D==85)
        {
            CASE("T-HOM-007",Stats.AddCap(EStatKind::Focus,EGrowth::Read)==2);
            ++Read;
        }
        if (D==60 || D==70 || D==85 || D==90)
            std::printf("R3 D%d %02d:%02d cash=%d expected=%d awards=%d cap=%d locker=%d paid=%d\n",
                D,S.Meta.Hour,S.Progress.HalfHour*30,Cash,V[16]-Extra,S.Progress.MoodAwards[0],
                S.Vitals.MoodCap,B.LockerUsed(R),A.Contract(R).Paid);
        CASE("T-AST-007",Cash==V[16]-Extra && S.Meta.Hour<=23);
        if (D<90)
        {
            H.Sleep(A.Current());
            CASE("T-AST-007",L.NextDay() && A.LastBill().Payments==(D==89?400:0) &&
                A.LastBill().CarFee==(D>=82?2:0));
            if (D>=82) Extra+=2;
        }
        CASE("T-HOM-007",FSaveSystem::Save("r3-full.ja9",S) && FSaveSystem::Load("r3-full.ja9",Save)
             && A.Valid(Save) && B.Valid(Save) && H.Valid(Save));
    }
    FLifeSession End(Save);
    CASE("T-AST-007",Days==90 && Save.Economy.Cash==7392 && End.Assets.Contract(R).Paid==1 &&
        End.Assets.Car().Distance==3175 && End.Assets.Pet().Trust==18 && End.Assets.Pet().Fed);
    CASE("T-HOM-007",Gym==25 && Read==25 && Save.Vitals.EnergyCap==150 && Save.Vitals.FocusCap==150 &&
        Save.Vitals.MoodCap==150 && Save.Progress.MoodAwards[0]==20 && Rotated==8 &&
        End.Home.Shown(R)==12 && End.Items.LockerUsed(R)==8);
    return true;
}
