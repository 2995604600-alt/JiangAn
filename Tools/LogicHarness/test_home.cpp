#include "Systems/LifeSession.h"
#include "TestCase.h"

bool TestHome()
{
    using namespace JiangAn;
    FSaveGame Start;
    Start.Progress.Reputation[1]=3;
    Start.Economy.Cash=34000;
    Start.Vitals.Energy=20;
    FLifeSession L(Start);
    auto& H=L.Home;
    auto& I=L.Items;
    const auto& S=L.Snapshot();
    constexpr int R=29;
    CASE("T-HOM-002",H.Valid(S) && !H.Upgrade(R,2).Ok && L.Assets.Buy(R,true) && L.Assets.MoveIn(R));
    CASE("T-HOM-002",H.Level(R)==0 && !H.Buy(R,16).Ok && I.Take("C08").Ok && !I.Transfer("C08",true,R).Ok);
    CASE("T-HOM-002",H.Upgrade(R,1).Ok && S.Economy.Cash==29200 && I.Transfer("C08",true,R).Ok &&
        !I.Stored("C08") && I.Stored("C08",R)==1 && H.LockerSize(S,R)==30 && !H.Buy(R,16).Ok);
    CASE("T-HOM-002",H.Upgrade(R,2).Ok && S.Economy.Cash==28000 && !H.Upgrade(R,2).Ok &&
        !H.ChooseStyle(R,1) && H.Upgrade(R,3).Ok && S.Economy.Cash==26000 && S.Vitals.MoodCap==105);
    for (int N=0;N<4;++N) CASE("T-HOM-002",H.ChooseStyle(R,N) && H.Style(R)==N);
    for (int Id=1;Id<=20;++Id)
        CASE("T-HOM-001",H.Buy(R,Id).Ok && !H.Buy(R,Id).Ok && H.Status(R,Id)==1 && H.Arrange(R,Id,true).Ok);
    CASE("T-HOM-001",S.Economy.Cash==23430 && H.Kitchen(R) && H.FoodLife(R)==2 && H.LockerSize(S,R)==40);
    H.Sleep(R);
    CASE("T-HOM-003",S.Vitals.Energy==54 && H.Bonus(R,1)==5 && H.Bonus(R,13)==3);
    CASE("T-HOM-004",H.Slots(R)==6 && H.Buy(R,21).Ok && H.Slots(R)==6 && S.Economy.Cash==23230);
    int Mood=0;
    for (int N=1;N<=7;++N)
    {
        const int Codes[]={1,7,11,17,21,26,28};
        const int Code=Codes[N-1];
        const auto& E=*H.Exhibit(Code);
        CASE("T-HOM-004",I.Take(E.Key).Ok && H.Display(R,Code,N).Ok==(N<=6));
        if (N==7)
        {
            CASE("T-HOM-004",!H.Awarded(Code) && I.Count(E.Key)==1 && H.Arrange(R,21,true).Ok &&
                H.Slots(R)==12 && H.Display(R,Code,N).Ok);
        }
        CASE("T-HOM-004",!H.Display(R,Code,N+1).Ok && !I.Count(E.Key) && H.Awarded(Code));
        Mood+=E.Row->Mood;
    }
    CASE("T-HOM-005",Mood==21 && H.DisplayMood(R)==Mood && S.Vitals.MoodCap==112 && H.Shown(R)==7);
    CASE("T-HOM-006",H.Rating(R)==4 && !H.Invite().Ok && L.AdvanceHalfHours(6) && H.Dine().Ok &&
        L.NextDay() && L.AdvanceHalfHours(6) && H.Dine().Ok && H.Friendship()==4 && H.Invite().Ok &&
        !H.Invite().Ok && !L.Assets.MoveOut());
    CASE("T-HOM-006",I.Take("C14.1").Ok && H.Display(R,17,8).Ok && H.Rating(R)==5 && H.Shown(R)==8 &&
        S.Progress.MoodAwards[0]==7 && !H.Arrange(R,6,false).Ok && !H.Arrange(R,21,false).Ok);
    CASE("T-HOM-007",FSaveSystem::Save("home.ja9",S));
    FSaveGame Read;
    CASE("T-HOM-007",FSaveSystem::Load("home.ja9",Read) && H.Valid(Read) && I.Valid(Read));
    FLifeSession Copy(Read);
    auto& C=Copy.Home;
    CASE("T-HOM-007",C.At(R,8)==17 && C.Style(R)==3 && C.Invited()==R && C.Shown(R)==8);
    CASE("T-HOM-006",Copy.NextDay() && C.VisitToday()==5 && C.Friendship()==5 &&
        Copy.Snapshot().Assets.count("r3.visit.ending") && !C.Invited());
    CASE("T-HOM-005",C.Collect(R,8).Ok && C.Rating(R)==4 && C.Display(R,17,9).Ok &&
        Copy.Snapshot().Progress.MoodAwards[0]==7);
    Read.Assets["r3.home.29.f6"]=1;
    CASE("T-HOM-007",!H.Valid(Read));
    for (int Room:{27,28})
    {
        CASE("T-HOM-004",L.Assets.Buy(Room,true) && H.Upgrade(Room,3).Ok && H.Rating(Room)==1 &&
            H.Buy(Room,16).Ok && H.Arrange(Room,16,true).Ok && !H.Buy(Room,21).Ok && H.Slots(Room)==6);
        CASE("T-HOM-006",H.Buy(Room,6).Ok && H.Arrange(Room,6,true).Ok && H.Rating(Room)==2 &&
            H.Buy(Room,15).Ok && H.Arrange(Room,15,true).Ok && H.Rating(Room)==3);
        CASE("T-HOM-004",I.Take("C15.2").Ok && !H.Display(Room,12,1).Ok && !H.Awarded(12) &&
            H.Collect(R,4).Ok && H.Display(Room,17,1).Ok && S.Progress.MoodAwards[0]==7);
        CASE("T-HOM-004",H.Collect(Room,1).Ok && H.Display(R,17,4).Ok);
    }
    CASE("T-HOM-002",S.Progress.MoodAwards[2]==1 && !H.Upgrade(28,3).Ok);
    for (int Id=1;Id<=28;++Id)
    {
        if (H.Awarded(Id)) continue;
        const auto& E=*H.Exhibit(Id);
        CASE("T-HOM-005",I.Take(E.Key).Ok && H.Display(R,Id,10).Ok && H.Collect(R,10).Ok && I.Discard(E.Key).Ok);
    }
    CASE("T-HOM-005",S.Progress.MoodAwards[0]==20 && H.Valid(S));
    FLifeSession Tight(Start);
    auto& T=Tight.Home;
    CASE("T-HOM-004",Tight.Assets.Buy(27,true) && T.Upgrade(27,2).Ok && T.Buy(27,16).Ok &&
        T.Arrange(27,16,true).Ok && T.Buy(27,6).Ok && T.Arrange(27,6,true).Ok &&
        Tight.Items.Take("C14.2").Ok && T.Display(27,18,1).Ok);
    for (int N=0;N<342;++N)
        CASE("T-HOM-004",Tight.Items.Take("C08").Ok && (N>=270 || Tight.Items.Transfer("C08",true,27).Ok));
    CASE("T-HOM-004",!T.Collect(27,1).Ok && T.At(27,1)==18 && T.Buy(27,5).Ok && T.Arrange(27,5,true).Ok &&
        T.Collect(27,1).Ok && Tight.Items.Stored("C14.2",27)==1 && !T.Arrange(27,5,false).Ok);
    FLifeSession Trip(Start);
    CASE("T-HOM-005",Trip.Home.Photograph(1).Ok && !Trip.Home.Photograph(4).Ok && Trip.Home.Watch(10,1).Ok &&
        Trip.Snapshot().Economy.Cash==33985 && Trip.Snapshot().Meta.Hour==12 && !Trip.Home.Watch(10,2).Ok &&
        !Trip.Snapshot().Progress.MoodAwards[0]);
    // Document 31: controlled starting funds and story flags, no simulated income.
    // Use the actual cash/clock/item/locker and JA9 path throughout days 70..90.
    FSaveGame Route=Start;
    Route.Meta.Day=70;
    Route.Assets["quay.chapter.completed"]=6;
    for (int Day=70;Day<=90;++Day)
    {
        FLifeSession Run(Route);
        auto& Home=Run.Home;
        auto& Bag=Run.Items;
        auto Furnish=[&](int Id){return Home.Buy(R,Id).Ok && Home.Arrange(R,Id,true).Ok;};
        auto Screen=[&](int Code) {
            for (int Hour:{10,13,16,19})
                for (int Hall:{1,2})
                    if (Home.Showing(Hour,Hall)==Code) return Home.Watch(Hour,Hall).Ok;
            return false;
        };
        if (Day==70)
            CASE("T-HOM-007",Run.Assets.Buy(R,true) && Run.Assets.MoveIn(R) && Home.Upgrade(R,2).Ok &&
                Furnish(16) && Furnish(19));
        if (Day==76) CASE("T-HOM-007",Furnish(21) && Furnish(17));
        if (Day==86) CASE("T-HOM-007",Home.Upgrade(R,3).Ok && Furnish(6));
        if (Day<=81)
        {
            const int Code=Day<=72?Day-69:Day<=75?Day-66:Day-65;
            const bool Got=Day<=72?Home.Photograph(Code).Ok:Day<=75?Screen(Code):
                Bag.Buy(Home.Exhibit(Code)->Key,ECounter::Books).Ok;
            CASE("T-HOM-007",Got && Home.Display(R,Code,Day-69).Ok);
        }
        if (Day>=87)
            for (int N=0;N<2;++N)
            {
                const int Slot=2*(Day-87)+N+1;
                const int Code=Slot<=4?Slot+16:Slot<=7?Slot-1:10;
                const auto Prior=Home.Exhibit(Home.At(R,Slot))->Key;
                CASE("T-HOM-007",Home.Collect(R,Slot).Ok && Bag.Transfer(Prior,true,R).Ok);
                const bool Got=Code>=17?Bag.Buy(Home.Exhibit(Code)->Key,ECounter::Books).Ok:
                    Code==10?Screen(Code):Home.Photograph(Code).Ok;
                CASE("T-HOM-007",Got && Home.Display(R,Code,Slot).Ok);
            }
        CASE("T-HOM-007",Run.Snapshot().Meta.Day==Day && (Day==90 || Run.NextDay()) &&
            FSaveSystem::Save("route.ja9",Run.Snapshot()) && FSaveSystem::Load("route.ja9",Route) &&
            H.Valid(Route) && I.Valid(Route));
    }
    FLifeSession Last(Route);
    CASE("T-HOM-007",Route.Progress.MoodAwards[0]==20 && Last.Home.Shown(R)==12 &&
        Last.Items.LockerUsed(R)==8 && Route.Economy.Cash==Start.Economy.Cash-4000-2000-2670-182);
    return true;
}
