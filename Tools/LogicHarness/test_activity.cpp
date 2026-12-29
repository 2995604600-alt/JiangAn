#include "Systems/LifeSession.h"
#include "TestCase.h"

// No injected relationship, rod, cash, ticket, weather or season. Rebuild the session from disk each night.
static bool FromStreetToRod()
{
    using namespace JiangAn;
    using D=EPierDeal;
    FSaveGame Save;
    for (int Day=1;Day<=60;++Day)
    {
        FLifeSession L(Save);
        auto& Jobs=L.Activities;
        auto& R=L.Relations;
        const auto& S=L.Snapshot();
        const auto* Owner=R.Get("angler");
        if (Day==1)
        {
            CASE("T-ACT-006",S.Economy.Cash==40 && Owner->Respect==55 && Owner->Score()==46 &&
                L.Items.Buy("V07",ECounter::River).Ok);
        }
        FWorkDay Work;
        Work.BaseWage=Day%2?96:80;
        Work.Hours=4;
        CASE("T-ACT-001",L.Economy.Settle(Work) && L.AdvanceHalfHours(8));
        L.Story.DockWork();
        L.Vitals.Adjust(EStatKind::Stamina,-16);
        L.Vitals.Adjust(EStatKind::Focus,-8);
        L.Vitals.Adjust(EStatKind::Hunger,-12);
        L.Vitals.Adjust(EStatKind::Mood,-2);
        if (S.Vitals.Food<=60) CASE("T-ACT-001",L.Items.Buy("I02",ECounter::Noodles).Ok);
        CASE("T-ACT-001",Jobs.Trade(D::Ticket).Ok && Jobs.Trade(D::Rod).Ok &&
            L.AdvanceHalfHours(2*(18-S.Meta.Hour)-S.Progress.HalfHour) &&
            Jobs.Reel(true,50).Ok && Jobs.Trade(D::Sell,24).Ok && Jobs.Trade(D::Rod).Ok);
        CASE("T-REL-002",R.Chat("angler").Ok && Owner->Gained<=3);
        if (Owner->Score()>=Owner->Person->Events[Owner->Stage].Minimum)
            CASE("T-REL-004",R.NextEvent("angler",true).Ok);
        CASE("T-STR-006",L.Economy.Spend(20));
        L.Story.Rest();
        L.Home.Sleep(0);
        CASE("T-STR-006",L.NextDay() && R.Valid(S) && Jobs.Valid(S) &&
            FSaveSystem::Save("pier.ja9",S) && FSaveSystem::Load("pier.ja9",Save));
        if (Owner->Stage==5)
        {
            FLifeSession Reload(Save);
            CASE("T-REL-005",Reload.Activities.PierStatus().OldRod && !Reload.Activities.PierStatus().Ticket &&
                !Reload.Items.Count("memory.25"));
            std::printf("Pier route: day %d, score %d, old rod after reload, cash %d\n",Day,Owner->Score(),Save.Economy.Cash);
            return true;
        }
    }
    CASE("T-REL-004",false);
    return false;
}

bool TestActivities()
{
    if (!FromStreetToRod()) return false;
    using namespace JiangAn;
    using T=EActivity;
    FSaveGame S;
    S.Economy.Cash=34000;
    S.Progress.Reputation[1]=3;
    S.Vitals.Energy=100;
    S.Vitals.Food=30;
    S.Vitals.Mood=50;
    FLifeSession L(S);
    auto& I=L.Items;
    auto& A=L.Activities;
    A.SeedFishing(2);
    const auto& V=L.Snapshot();
    CASE("T-ACT-002",A.Line(T::Cook).Actions.Num()==8 && L.Assets.Rent());
    for (int32 N=0;N<8;++N)
    {
        const auto& Recipe=A.Line(T::Cook).Actions[N];
        for (const auto& Ingredient:Recipe.Inputs)
            CASE("T-ACT-002",I.Take(TCHAR_TO_UTF8(*Ingredient)).Ok);
        const auto Cash=V.Economy.Cash;
        const auto Key="dish."+std::to_string(N+1);
        CASE("T-ACT-002",A.Perform(T::Cook,N).Ok && V.Economy.Cash==Cash && I.Count(Key)==1);
        CASE("T-ACT-003",I.Use(Key,false).Ok && !I.Count(Key) && !I.Use(Key,false).Ok);
    }
    CASE("T-ACT-004",V.Vitals.Energy==84 && V.Meta.Hour==S.Meta.Hour+4);
    CASE("T-ACT-005",I.Take("M04").Ok && !A.Perform(T::Cook,1).Ok && I.Count("M04")==1 && V.Vitals.Energy==84);
    CASE("T-ACT-006",!A.Perform(T::Fish,0).Ok && I.Take("V07").Ok);
    CASE("T-ACT-001",A.Perform(T::Fish,0).Ok && I.Count("memory.21")==1 && A.FishCount()==1 &&
        A.Perform(T::Fish,0).Ok && I.Count("memory.22")==1 && A.FishCount()==2);
    CASE("T-ACT-004",V.Vitals.Energy==84 && !A.Perform(T::Gather,0).Ok && I.Take("V08").Ok);
    CASE("T-ACT-001",A.Perform(T::Gather,0).Ok && A.Perform(T::Gather,0).Ok &&
        I.Count("M11")==2 && A.Perform(T::Gather,5).Ok && !I.Count("M11") && I.Count("brew.1"));
    CASE("T-ACT-004",V.Vitals.Energy==60 && I.Use("brew.1",false).Ok && V.Vitals.Energy==80);
    CASE("T-ACT-001",!A.Perform(T::Fix,0).Ok && L.Economy.SetSkill(3) && I.Take("C23").Ok);
    const int32 Before=V.Economy.Cash;
    CASE("T-ACT-004",A.Perform(T::Fix,0).Ok && V.Economy.Cash==Before+56 && V.Vitals.Energy==74 &&
        I.Count("C23")==1 && !A.Perform(T::Fix,0).Ok);
    CASE("T-ACT-001",L.Assets.Buy(28,true) && !A.Perform(T::Farm,0,28,4).Ok && A.Perform(T::Farm,0,28).Ok &&
        !A.Perform(T::Farm,0,28).Ok && V.Vitals.Energy==73 && A.Perform(T::Farm,1,28,3).Ok && L.NextDay());
    auto GardenDay=V;
    for (int D=1;D<5;++D)
    {
        GardenDay.Assets.erase("quay.rain"); // four deliberately dry days
        FLifeSession Reload(GardenDay);
        auto& Garden=Reload.Activities;
        CASE("T-ACT-001",Garden.Plot(28,1).Growth==D && Garden.Perform(T::Farm,0,28).Ok && Reload.NextDay());
        GardenDay=Reload.Snapshot();
    }
    FLifeSession Harvest(GardenDay);
    auto& Garden=Harvest.Activities;
    CASE("T-ACT-001",!Garden.Plot(28,3).Seed && Garden.Perform(T::Farm,0,28).Ok &&
        Harvest.Items.Count("M04")==4 && !Garden.Plot(28,1).Seed && Garden.Valid(Harvest.Snapshot()));
    auto Wet=Harvest.Snapshot();
    Wet.Assets["quay.rain"]=1;
    FLifeSession Rain(Wet);
    CASE("T-ACT-001",!Rain.Activities.Perform(T::Gather,0).Ok && Rain.Activities.Perform(T::Farm,1,28).Ok && Rain.NextDay());
    Wet=Rain.Snapshot();
    Wet.Assets["quay.rain"]=1;
    FLifeSession Shower(Wet);
    CASE("T-ACT-001",Shower.NextDay() && Shower.Activities.Plot(28,1).Growth==2);
    FLifeSession Full(S);
    for (int N=0;N<8;++N) CASE("T-ACT-003",Full.Items.Take("M0"+std::to_string(N+1)).Ok);
    CASE("T-ACT-003",Full.Items.Take("V07").Ok && !Full.Activities.Perform(T::Fish,0).Ok &&
        Full.Snapshot().Economy.Cash==S.Economy.Cash && !Full.Activities.FishCount());
    // Same roll lands between 57 and 67. The book must affect the catch, not the cost.
    auto Water=S;
    Water.Assets["r4.fishing.seed"]=26000;
    FLifeSession Miss(Water);
    CASE("T-ACT-006",Miss.Items.Take("V07").Ok && Miss.Activities.Perform(T::Fish,3).Ok &&
         !Miss.Activities.FishCount() && Miss.Snapshot().Economy.Cash==33995 &&
         Miss.Snapshot().Meta.Hour==8 && Miss.Snapshot().Vitals.Energy==100 && Miss.Snapshot().Vitals.Mood==55);
    FLifeSession Book(Water);
    CASE("T-ACT-006",Book.Activities.PierStatus().Chance==57 && Book.Items.Take("C14.3").Ok &&
        Book.Items.Use("C14.3",false).Ok && Book.Activities.PierStatus().Chance==67);
    CASE("T-ACT-006",Book.Items.Take("V07").Ok && Book.Activities.Perform(T::Fish,3).Ok && Book.Items.Count("memory.24"));
    using D=EPierDeal;
    FLifeSession Daily(S);
    auto& Dock=Daily.Activities;
    const auto* Angler=Daily.Relations.Get("angler");
    CASE("T-REL-002",Daily.Items.Take("V07").Ok && Dock.Trade(D::Ticket).Ok && Dock.Trade(D::Rod).Ok &&
        Dock.Trade(D::Bait).Ok && Dock.Perform(T::Fish,0).Ok && Angler->Respect==55 &&
        Dock.Reel(false,0).Ok && Angler->Respect==55 && Dock.Reel(false,50).Ok && Angler->Respect==57);
    FSaveGame Reloaded;
    CASE("T-REL-005",FSaveSystem::Save("first.ja9",Daily.Snapshot()) && FSaveSystem::Load("first.ja9",Reloaded));
    FLifeSession More(Reloaded);
    const auto* After=More.Relations.Get("angler");
    CASE("T-REL-005",More.Activities.Reel(false,50).Ok && After->Respect==57 && After->Gained==2 && More.NextDay());
    CASE("T-REL-002",More.Activities.Trade(D::Ticket).Ok && More.Activities.Trade(D::Bait).Ok &&
        More.Relations.Chat("angler").Ok && More.Activities.Reel(false,50).Ok &&
        After->Respect==58 && After->Gained==3 && More.Activities.Reel(false,50).Ok && After->Respect==58);
    auto East=S;
    East.Meta.Hour=18;
    for (const char* Axis:{"r","c","d"}) East.Assets[std::string("r4.person.angler.")+Axis]=91;
    FLifeSession First(East);
    auto& Pier=First.Activities;
    auto& R=First.Relations;
    CASE("T-REL-004",!R.NextEvent("angler",true).Ok && Pier.Trade(D::Ticket).Ok &&
        !Pier.Trade(D::Ticket).Ok && R.NextEvent("angler",true).Ok && !R.NextEvent("angler",true).Ok);
    CASE("T-ACT-006",Pier.Trade(D::Rod).Ok && Pier.Trade(D::Bait).Ok && !Pier.Reel(false,50).Ok &&
        First.Items.Take("V07").Ok && Pier.Reel(false,20).Ok && Pier.PierStatus().Bait==2 &&
        !Pier.FishCount() && First.Snapshot().Economy.Cash==33984);
    CASE("T-ACT-006",Pier.Reel(true,21).Ok && First.Items.Count("memory.24") && Pier.Trade(D::Sell,24).Ok &&
        !Pier.Trade(D::Sell,24).Ok && !Pier.Trade(D::Sell,23).Ok && First.Snapshot().Economy.Cash==33993);
    for (int I=1;I<5;++I) CASE("T-REL-004",R.NextEvent("angler",true).Ok);
    CASE("T-REL-004",Pier.PierStatus().OldRod && Pier.Trade(D::Rod).Ok && !Pier.Trade(D::Rod).Ok &&
        First.Snapshot().Economy.Cash==34007 && !First.Items.Count("memory.25"));
    auto Saved=First.Snapshot();
    Saved.Assets["r4.fishing.seed"]=2;
    FLifeSession Dry(Saved);
    CASE("T-ACT-001",Dry.Activities.Reel(true,50).Ok && Dry.Items.Count("memory.24")==1 && !Dry.Items.Count("memory.25"));
    Saved.Assets["quay.rain"]=1;
    FLifeSession North(Saved);
    CASE("T-ACT-001",North.Activities.Perform(T::Fish,3).Ok && North.Items.Count("memory.24")==1 &&
        !North.Items.Count("memory.25"));
    auto Ordinary=Saved;
    Ordinary.Assets["r4.fishing.seed"]=26000;
    FLifeSession Common(Ordinary);
    CASE("T-ACT-001",Common.Activities.Reel(true,50).Ok && Common.Items.Count("memory.24")==1 &&
        !Common.Items.Count("memory.25"));
    FLifeSession Outside(Saved);
    CASE("T-ACT-004",Outside.Activities.Reel(true,78).Ok && !Outside.Items.Count("memory.25") &&
        !Outside.Items.Count("memory.24") && Outside.Snapshot().Economy.Cash==34002);
    FLifeSession Rare(Saved);
    CASE("T-ACT-001",Rare.Activities.PierStatus().OldRod && Rare.Activities.Reel(true,77).Ok &&
         Rare.Items.Count("memory.25")==1 && Rare.Activities.FishCount()==1 && Rare.Activities.Trade(D::Sell,25).Ok &&
         Rare.Snapshot().Economy.Cash==34028 && Rare.NextDay() && !Rare.Activities.PierStatus().Ticket &&
         Rare.Activities.PierStatus().Bait==2 && !Rare.Activities.Reel(false,50).Ok);
    return true;
}
