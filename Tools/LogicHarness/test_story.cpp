#include "Systems/LifeSession.h"
#include "TestCase.h"

// No seeded skill, chapter, permit, inventory, attitude or funds. Use the street's
// dock shift, food checkout and inn price; save and reload after every night.
static bool FromTheQuay()
{
    using namespace JiangAn;
    FSaveGame Save;
    CASE("T-STR-001",Save.Economy.Cash==40 && !Save.Economy.Skill);
    for (int Day=1;Day<=28;++Day)
    {
        FLifeSession L(Save);
        auto& Q=L.Story;
        auto& I=L.Items;
        auto& R=L.Relations;
        const auto& S=L.Snapshot();
        if (Day==2) CASE("T-STR-001",Q.Advance(0).Ok);
        if (Day==3 || Day==4)
        {
            CASE("T-STR-001",Q.Advance(Q.Target()).Ok && Q.Advance(Q.Target()).Ok && Q.Advance(Q.Target()).Ok);
            if (Day==4) CASE("T-STR-001",Q.Advance(4).Ok);
        }
        else if (Day==28)
        {
            CASE("T-ACT-001",S.Economy.Skill>=3 && L.Activities.Perform(EActivity::Fix,0).Ok);
        }
        else
        {
            FWorkDay W;
            W.BaseWage=Day%2?96:80;
            W.Hours=4;
            CASE("T-STR-001",L.Economy.Settle(W) && L.AdvanceHalfHours(8));
            Q.DockWork();
            L.Vitals.Adjust(EStatKind::Stamina,-16);
            L.Vitals.Adjust(EStatKind::Focus,-8);
            L.Vitals.Adjust(EStatKind::Hunger,-12);
            L.Vitals.Adjust(EStatKind::Mood,-2);
        }
        if (Day==2)
        {
            CASE("T-STR-001",Q.Advance(0).Ok && Q.Advance(2).Ok && I.Buy("I02",ECounter::Noodles).Ok && Q.Advance(2).Ok);
        }
        else if (Day==1 || S.Vitals.Food<=60)
            CASE("T-STR-001",I.Buy(Day==1?"I01":"I02",ECounter::Noodles).Ok);
        if (Day==5)
        {
            CASE("T-STR-001",Q.Advance(4).Ok && Q.Advance(1).Ok && L.AdvanceHalfHours(1));
            Q.RiverWalk();
            CASE("T-STR-001",Q.Advance(1).Ok && Q.Chapter()==3);
        }
        if (Day<=20) CASE("T-REL-002",R.Chat("zhou").Ok);
        if (R.Get("zhou")->Score()>=60 && !R.Get("zhou")->Stage) CASE("T-REL-004",R.NextEvent("zhou",true).Ok);
        if (R.Get("shen")->Debt<100) CASE("T-REL-002",R.Help("shen").Ok);
        CASE("T-REL-002",R.Chat("shen").Ok);
        const auto* B=R.Get("shen");
        if (B->Stage<5 && B->Score()>=B->Person->Events[B->Stage].Minimum)
            CASE("T-REL-004",R.NextEvent("shen",true).Ok);
        if (Day==28)
        {
            CASE("T-STR-004",Q.Available(EEnding::Letter) && Q.Ending()==EEnding::None && !Q.Enter(EEnding::Letter,false));
            std::printf("Quay route day %d skill %d cash %d Shen %d/5 repair paid, letter optional\n",
                Day,S.Economy.Skill,S.Economy.Cash,B->Stage);
            break;
        }
        CASE("T-STR-006",L.Economy.Spend(20));
        Q.Rest();
        L.Home.Sleep(0);
        CASE("T-STR-006",L.NextDay() && R.Valid(S) && FSaveSystem::Save("daily.ja9",S) && FSaveSystem::Load("daily.ja9",Save));
    }
    return true;
}

bool TestStory()
{
    if (!FromTheQuay()) return false;
    using namespace JiangAn;
    using E=EEnding;
    FSaveGame Start;
    Start.Vitals.Food=70;
    Start.Vitals.Energy=100;
    Start.Vitals.Mood=70;
    Start.Economy.Cash=20000;
    Start.Progress.Reputation[1]=3;
    FLifeSession L(Start);
    auto& Q=L.Story;
    CASE("T-STR-001",Q.Chapter()==1 && !Q.Advance(0).Ok && !Q.Enter(E::Leave,false));
    Q.DockWork();
    CASE("T-STR-001",L.Items.Buy("I01",ECounter::Noodles).Ok && Q.Target()==4);
    Q.Rest();
    CASE("T-STR-001",L.NextDay() && Q.Chapter()==2 && !Q.Advance(1).Ok);
    for (int I=0;I<6;++I)
    {
        CASE("T-STR-001",Q.Advance(Q.Target()).Ok && L.Snapshot().Story.Story==3*I+1);
        switch (I)
        {
        case 0: Q.DockWork(); break;
        case 1: CASE("T-STR-001",L.Items.Buy("I02",ECounter::Noodles).Ok); break;
        case 2: case 3: CASE("T-STR-001",L.NextDay() && Q.Advance(Q.Target()).Ok); break;
        case 4: Q.Rest(); break;
        case 5: Q.RiverWalk(); break;
        }
        CASE("T-STR-001",Q.Advance(Q.Target()).Ok && L.Snapshot().Story.Story==3*I+3);
    }
    CASE("T-STR-001",Q.Chapter()==3 && !Q.Advance(Q.Target()).Ok);
    Q.EastWork();
    CASE("T-STR-001",Q.Advance(Q.Target(),1).Ok && Q.Chapter()==4 && !Q.Advance(Q.Target()).Ok);
    const int Before=L.Snapshot().Economy.Cash;
    CASE("T-STR-001",L.Economy.SetSkill(3) && Q.Advance(Q.Target()).Ok &&
        L.Snapshot().Economy.Cash==Before-840 && Q.Chapter()==5);
    CASE("T-STR-002",!Q.Advance(Q.Target()).Ok && L.Relations.Friendship("wu")==1);
    L.Relations.Befriend("wu",1);
    CASE("T-STR-002",Q.Advance(Q.Target()).Ok && Q.Chapter()==6);
    Q.EastWork();
    Q.EastWork();
    CASE("T-STR-002",Q.Chapter()==7 && !Q.Advance(Q.Target()).Ok &&
        L.Snapshot().Assets.at("quay.chapter.completed")==5 && !L.Home.Photograph(5).Ok);
    CASE("T-STR-003",L.Assets.Buy(27,true) && !Q.Available(E::Home));
    CASE("T-STR-003",L.AdvanceHalfHours(6) && L.Home.Dine("steward").Ok &&
        L.NextDay() && L.AdvanceHalfHours(6) && L.Home.Dine("steward").Ok);
    CASE("T-STR-003",Q.Available(E::Home) && !Q.Enter(E::Home,false) && Q.Ending()==E::None &&
        Q.Enter(E::Home,true) && !Q.Enter(E::Leave,true));
    FSaveGame Restore;
    CASE("T-STR-006",FSaveSystem::Save("choice.ja9",L.Snapshot()) && FSaveSystem::Load("choice.ja9",Restore));
    FLifeSession After(Restore);
    CASE("T-STR-006",After.Story.Ending()==E::Home && After.Story.Chapter()==7);
    Start.Meta.Day=90;
    Start.Economy.Cash=300;
    Start.Assets["r4.person.shen.stage"]=5;
    FLifeSession Post(Start);
    CASE("T-STR-004",Post.Story.Reminder() && Post.Story.Available(E::Letter) && !Post.Story.Enter(E::Letter,false));
    Post.Story.Defer();
    CASE("T-STR-004",!Post.Story.Reminder() && Post.Snapshot().Meta.Day==90 && Post.Story.Enter(E::Letter,true) &&
        Post.Snapshot().Economy.Cash==0 && !Post.Story.Enter(E::Letter,true));
    Start.Meta.Playthrough=2;
    Start.Assets["r4.person.zhou.friend"]=5;
    Start.Assets["r4.zhou.choice"]=1;
    FLifeSession Shop(Start);
    CASE("T-STR-005",!Shop.Story.Available(E::Shop) && Shop.Economy.SetSkill(8) &&
        Shop.Story.Available(E::Shop) && Shop.Story.Available(E::Letter) && Shop.Story.Enter(E::Shop,true));
    return true;
}
