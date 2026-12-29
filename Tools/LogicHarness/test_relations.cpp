#include "Systems/LifeSession.h"
#include "Core/DataTable.h"
#include "TestCase.h"

bool TestRelations()
{
    using namespace JiangAn;
    FSaveGame Start;
    Start.Vitals.Mood=70;
    Start.Vitals.Energy=90;
    Start.Economy.Cash=140;
    FLifeSession L(Start);
    auto& R=L.Relations;
    const auto& Config=FDataTable::Get().Contacts();
    CASE("T-REL-001",R.Count()==25 && !R.Get("unknown"));
    for (const auto& P:Config.People)
        CASE("T-REL-001",R.Get(P.Id) && R.Get(P.Id)->Person==&P && P.Events.Num()==5);
    CASE("T-REL-003",Config.Romance.Num()==4 && R.Romantic("man") && R.Romantic("hang") &&
        R.Romantic("tang") && !R.Romantic("snow") && !R.Romantic("chen"));
    const auto* B=R.Get("chen");
    CASE("T-REL-002",B->Score()==46 && R.Chat("chen").Ok && !R.Chat("chen").Ok &&
        R.Change("chen",1,80)==1 && B->Close==33 && !R.Get("chen")->Heart);
    CASE("T-REL-004",!R.NextEvent("chen",true).Ok && B->Stage==0);
    CASE("T-REL-005",R.Valid(L.Snapshot()) && FSaveSystem::Save("friends.ja9",L.Snapshot()));
    FSaveGame Resume;
    CASE("T-REL-005",FSaveSystem::Load("friends.ja9",Resume));
    FLifeSession Again(Resume);
    CASE("T-REL-005",Again.Relations.Get("chen")->Close==33 && !Again.Relations.Chat("chen").Ok);
    for (int I=0;I<14;++I) CASE("T-REL-002",Again.NextDay());
    CASE("T-REL-002",Again.Relations.Get("chen")->Close==28 &&
        Again.Relations.Change("chen",2,-999)==-50 && Again.Relations.Get("chen")->Debt==0);
    FLifeSession Dinner(Start);
    CASE("T-REL-004",Dinner.AdvanceHalfHours(6) && Dinner.Home.Dine("steward").Ok &&
        Dinner.Relations.Friendship("steward")==2 && !Dinner.Home.Dine("chen").Ok &&
        Dinner.NextDay() && Dinner.AdvanceHalfHours(6) && Dinner.Home.Dine("steward").Ok &&
        Dinner.Snapshot().Economy.Cash==60 && Dinner.Relations.Friendship("steward")==4);
    CASE("T-REL-004",Dinner.Relations.Chat("shen").Ok && Dinner.Relations.Help("shen").Ok &&
        !Dinner.Relations.Help("shen").Ok && Dinner.Relations.Get("shen")->Gained==3);
    Start.Meta.Playthrough=2;
    Start.Assets["r4.person.man.r"]=100;
    Start.Assets["r4.person.man.c"]=101;
    Start.Assets["r4.person.man.d"]=101;
    FLifeSession Future(Start);
    auto& F=Future.Relations;
    CASE("T-REL-003",F.Romantic("snow") && F.Change("man",0,999)==1 && F.Get("man")->Respect==100);
    CASE("T-REL-004",F.NextEvent("man",true).Ok && F.NextEvent("man",true).Ok && F.NextEvent("man",true).Ok &&
        Future.Snapshot().Economy.Cash==40 && F.NextEvent("man",true).Ok && Future.Snapshot().Economy.Cash==140 &&
        F.NextEvent("man",true).Ok && !F.NextEvent("man",true).Ok && F.Friendship("man")==3);
    Start.Assets["r4.person.man.r"]=102;
    CASE("T-REL-005",!F.Valid(Start));
    return true;
}
