#include "Systems/LifeSession.h"
#include "Core/DataTable.h"
#include <cstdio>
using namespace JiangAn;
static TUniquePtr<const FDataTable> Data;
const FDataTable& FDataTable::Get() { return *Data; }
static void Bond(FSaveGame& S,const char* Id,int Value)
{
    for (auto K:{"r","c","d"}) S.Assets[std::string("r4.person.")+Id+"."+K]=Value+1;
}
#define CHECK(condition) do { if (!(condition)) { printf("fixture error %d: %s\n",__LINE__,#condition);return 2;} }while(false)
int main(int argc, char** argv)
{
    FString Error;
    CHECK(argc>=2);
    Data=FDataTable::Load(argv[1],Error);
    CHECK(Data);
    int blocked=0;
    auto Verify=[&](bool ok,const char* Id){printf("%s %s\n",ok?"PASS":"BLOCK",Id); if(!ok)++blocked;};
    // Only the chapter prerequisites, skill, funds and seller score are seeded.
    // No EK7/EK8 rental or sale takes place in this route.
    FSaveGame Seed;
    Seed.Story.Story=18;
    Seed.Assets["r4.bank"]=1;
    Seed.Economy.Cash=880;
    Seed.Assets["r4.person.wu.friend"]=2;
    Seed.Economy.Skill=3;
    Bond(Seed,"seller",85);
    CHECK(FRelationSystem::Valid(Seed) && FStorySystem::Valid(Seed));
    FLifeSession L(Seed);
    auto& Q=L.Story;
    CHECK(Q.Chapter()==4 && Q.Advance(Q.Target(),0).Ok);
    CHECK(L.Snapshot().Economy.Cash==40 && L.Snapshot().Economy.Stall==1);
    CHECK(Q.Chapter()==5 && Q.Advance(Q.Target()).Ok && Q.Chapter()==6);
    for(int i=0;i<3;++i) Q.EastWork();
    CHECK(Q.Chapter()==7);
    printf("deliveries=3 chapter=%d unlockedPhotoChapter=%d\n",Q.Chapter(),L.Snapshot().Assets.at("quay.chapter.completed"));
    Verify(!Q.Advance(Q.Target()).Ok,"night market gated before seller events");
    auto& R=L.Relations;
    CHECK(R.NextEvent("seller",true).Ok);
    int before=L.Snapshot().Economy.Cash;
    bool paid=R.NextEvent("seller",true).Ok;
    bool moved=Q.Advance(Q.Target()).Ok;
    printf("market hour=%d paid=%d delta=%d progressed=%d chapter=%d\n",L.Snapshot().Meta.Hour,paid,L.Snapshot().Economy.Cash-before,moved,Q.Chapter());
    Verify(!paid && !moved && before==L.Snapshot().Economy.Cash,"no night market settlement at 07 without operating a stall");
    // Isolate the next chapter even if an earlier settlement is blocked.
    auto Next=L.Snapshot();
    Next.Assets["r4.nightmarket"]=1;
    Next.Progress.Reputation[1]=5;
    Next.Assets["r4.person.shen.stage"]=3;
    FLifeSession Eight(Next);
    printf("east rep=5 shen=3 chapter=%d cash=%d steward=%d fish=%d\n",Eight.Story.Chapter(),Next.Economy.Cash,Eight.Relations.Friendship("steward"),Eight.Activities.FishCount());
    Verify(Eight.Story.Chapter()!=9,"no chapter 9 shortcut without chapter 8 visits or housing conditions");

    FSaveGame Rain;
    Bond(Rain,"man",85);
    Rain.Assets["quay.rain"]=1;
    Rain.Economy.Cash=500;
    FLifeSession M(Rain);
    CHECK(M.Relations.Romantic("man") && M.Relations.Chat("man").Ok);
    Verify(M.Relations.Get("man")->Heart==0,"ordinary chat does not grant romance");
    for(int i=0;i<4;++i) CHECK(M.Relations.NextEvent("man",true).Ok);
    printf("man score=%d stage=%d heart=%d loanOutstanding=%zu\n",M.Relations.Get("man")->Score(),M.Relations.Get("man")->Stage,M.Relations.Get("man")->Heart,M.Snapshot().Assets.count("r4.loan"));
    Verify(M.Relations.Get("man")->Heart>=15,"loan scene produces the configured heart event");

    FSaveGame First;
    First.Assets["r4.person.zhou.friend"]=5;
    First.Assets["r4.zhou.choice"]=1;
    FLifeSession C(First);
    CHECK(C.Economy.SetSkill(7));
    Verify(!C.Economy.SetSkill(8) && !C.Story.Available(EEnding::Shop),"skill cap prevents C in first run");
    CHECK(C.Story.Enter(EEnding::Leave,true));
    FSaveGame S;
    CHECK(FSaveSystem::Save("ending.ja9",C.Snapshot()) && FSaveSystem::Load("ending.ja9",S));
    FLifeSession Back(S);
    Verify(Back.Story.Ending()==EEnding::Leave && !Back.Story.Available(EEnding::Leave),"ending retained and cannot reenter");
    FSaveGame Later;
    Later.Meta.Playthrough=2;
    Later.Economy.Skill=8;
    Bond(Later,"zhou",85);
    FLifeSession Z(Later);
    Z.Relations.Befriend("zhou",5);
    CHECK(!Z.Story.Available(EEnding::Shop));
    for (int j=0;j<4;++j) CHECK(Z.Relations.NextEvent("zhou",true).Ok);
    Verify(Z.Story.Available(EEnding::Shop) && !Z.Story.Enter(EEnding::Shop,false) && Z.Story.Enter(EEnding::Shop,true),"C branch works with pre-existing second run and real takeover choice");

    FSaveGame Invalid;
    Invalid.Assets["r4.cross"]=4;
    FSaveGame Loaded;
    const bool accepted=FSaveSystem::Save("invalid.ja9",Invalid) &&
        FSaveSystem::Load("invalid.ja9",Loaded) && FStorySystem::Valid(Loaded);
    Verify(!accepted,"out of range crossing progress rejected");
    FSaveGame BadBond;
    BadBond.Relations.Bond[0]=6;
    Verify(!FSaveSystem::Save("badbond.ja9",BadBond),"legacy bond range");
    // Real inventory, clock, receipts, and relationship calls for all positive paths.
    FSaveGame Middle=Seed;
    Middle.Economy.Cash=5200;
    Middle.Progress.Reputation[1]=5;
    Middle.Meta.Hour=17;
    FLifeSession Trips(Middle);
    auto& T=Trips.Story;
    CHECK(T.Advance(T.Target()).Ok && T.Advance(T.Target()).Ok);
    CHECK(T.Cross(0).Ok && T.Cross(1).Ok && T.Cross(2).Ok && T.Chapter()==7);
    CHECK(T.Flag("quay.chapter.completed")==6 && Trips.Home.Photograph(5).Ok && Trips.Home.Photograph(6).Ok);
    CHECK(Trips.Relations.NextEvent("seller",true).Ok);
    const int Base=Trips.Snapshot().Economy.Cash;
    CHECK(T.Market(0).Ok && !T.Market(1).Ok && !T.Market(3).Ok);
    CHECK(T.Market(2).Ok && FSaveSystem::Save("night.ja9",Trips.Snapshot()));
    FSaveGame Stock;
    CHECK(FSaveSystem::Load("night.ja9",Stock) && FStorySystem::Valid(Stock));
    FLifeSession Evening(Stock);
    auto& N=Evening.Story;
    for(int i=1;i<8;++i) CHECK(N.Market(2).Ok);
    Verify(!N.Market(2).Ok && N.Market(3).Ok && !N.Market(3).Ok && !N.Market(0).Ok &&
        Evening.Snapshot().Economy.Cash==Base && Evening.Snapshot().Progress.MoodAwards[1]==1,
        "EK7 full batch 48-36-12 reload and single settlement");
    CHECK(Evening.Relations.NextEvent("seller",true).Ok && N.Advance(N.Target()).Ok);
    Verify(N.Chapter()==8 && Evening.Snapshot().Economy.Cash==Base+12 &&
        !Evening.Relations.NextEvent("seller",true).Ok,"first settlement reward once");
    auto Low=Evening.Snapshot();
    Low.Progress.Reputation[1]=4;
    FLifeSession Gate(Low);
    Verify(Gate.Story.Chapter()==7 && !Gate.Story.Explore().Ok,"east reputation gate");
    auto Wet=Middle;
    Wet.Assets["quay.rain"]=1;
    FLifeSession Rainy(Wet);
    auto& K=Rainy.Story;
    CHECK(K.Advance(K.Target()).Ok && K.Advance(K.Target()).Ok && K.Cross(0).Ok && K.Cross(1).Ok && K.Cross(2).Ok);
    CHECK(Rainy.Relations.NextEvent("seller",true).Ok);
    int Money=Rainy.Snapshot().Economy.Cash;
    CHECK(K.Market(1).Ok);
    for (int i=0;i<8;++i) CHECK(K.Market(2).Ok);
    Verify(K.Market(3).Ok && Rainy.Snapshot().Economy.Cash==Money-4,"EK8 rainy full batch 48-36-12-4");
    CHECK(N.Advance(7).Ok && N.Advance(7).Ok && N.EastStep()==2 && !N.Advance(N.Target()).Ok);
    auto& Pier=Evening.Activities;
    using D=EPierDeal;
    CHECK(Evening.Items.Take("V07").Ok && Pier.Trade(D::Ticket).Ok && Pier.Trade(D::Rod).Ok && Pier.Trade(D::Bait).Ok);
    CHECK(Pier.Reel(false,0).Ok && N.EastStep()==2 && Pier.Reel(false,50).Ok && N.EastStep()==3);
    CHECK(N.Advance(7).Ok && N.EastStep()==4 && !N.Advance(4).Ok);
    Evening.Relations.Befriend("steward",3);
    auto Poor=Evening.Snapshot();
    Poor.Economy.Cash=2999;
    FLifeSession Almost(Poor);
    Verify(!Almost.Story.Advance(4).Ok && N.Advance(4).Ok && N.Chapter()==9 && !N.Available(EEnding::Home),
        "real east visits, cash and steward gate, no automatic ending");
    CHECK(Evening.Assets.Buy(27,false) && N.Prompt() && N.Available(EEnding::Home));
    N.Acknowledge();
    Verify(!N.Prompt() && Evening.Home.Upgrade(27,1).Ok && N.Prompt() && N.Ending()==EEnding::None,
        "home and renovation prompt, no forced ending");

    auto Ready=Rain;
    Ready.Assets.erase("quay.rain");
    Bond(Ready,"man",100);
    Ready.Assets["r4.person.man.heart"]=86;
    Ready.Economy.Cash=8000;
    Ready.Progress.Reputation[1]=5;
    FLifeSession Together(Ready);
    CHECK(Together.Assets.Buy(27,false));
    Together.Story.Acknowledge();
    CHECK(Together.Relations.Date("man").Ok && Together.Relations.Propose("man").Ok);
    Verify(Together.Story.Prompt() && Together.Story.Available(EEnding::Couple) &&
        !Together.Relations.Propose("man").Ok,"date and proposal unlock F");
    FSaveGame Love;
    CHECK(FSaveSystem::Save("love.ja9",M.Snapshot()) && FSaveSystem::Load("love.ja9",Love));
    FLifeSession Sweet(Love);
    Verify(Sweet.Relations.NextEvent("man",true).Ok && Sweet.Relations.Get("man")->Heart==30 && !Sweet.Snapshot().Assets.count("r4.loan"),
        "umbrella and repayment each once across reload");
    FLifeSession Job;
    int Respect=Job.Relations.Get("man")->Respect;
    Job.Story.DockWork();
    Job.Story.DockWork();
    Verify(Job.Relations.Get("man")->Respect==Respect+2 && Job.Relations.Chat("man").Ok &&
        Job.Relations.Get("man")->Gained==3,"first shift only and shared daily cap");
    FSaveGame Old;
    Old.Economy.Skill=7;
    Old.Progress.Reputation={5,3};
    Old.Assets["r4.skill.0"]=71;
    Old.Assets["r4.fish.21"]=1;
    Old.Assets["r3.album.4"]=1;
    Old.Assets["r4.person.zhou.friend"]=4;
    Old.Assets["r3.friend.chen"]=2;
    Old.Assets["r3.pet.id"]=5;
    Old.Inventory["C01"]=1;
    FLifeSession Previous(Old);
    FSaveGame Again;
    CHECK(!Previous.Story.NextRun(Again) && Previous.Story.Enter(EEnding::Leave,true) && Previous.Story.NextRun(Again));
    FLifeSession Reborn(Again);
    Verify(Again.Meta.Playthrough==2 && Again.Economy.Skill==3 && Again.Economy.Cash==300 &&
        Again.Progress.Reputation[0]==4 && Again.Progress.Reputation[1]==2 && Again.Inventory.empty() &&
        Reborn.Story.Flag("r4.skill.0")==21 && Reborn.Story.AlbumCount()==4 && !Reborn.Story.Flag("r3.pet.id") &&
        Reborn.Relations.Friendship("zhou")==4 && !Reborn.Story.NextRun(Old),"16 inheritance and no third run");
    Again.Economy.Cash=9000;
    Again.Progress.Reputation[1]=5;
    FLifeSession Visitor(Again);
    CHECK(Visitor.Assets.Buy(27,false));
    Visitor.Story.Acknowledge();
    for (int i=0;i<5;++i) CHECK(Visitor.Story.Hidden(1,Visitor.Story.HiddenStop(1)).Ok);
    Verify(Visitor.Story.Prompt() && Visitor.Story.Available(EEnding::Visitor) && !Visitor.Story.Hidden(1,1).Ok,
        "second run hidden story E");
    Again.Economy.Skill=10;
    Again.Progress.Reputation[0]=5;
    FLifeSession Album(Again);
    for(const auto& P:Data->Contacts().People) Album.Relations.Befriend(P.Id,1);
    for(const auto& Id:Data->Contacts().Goods) Album.Story.Discover(Id);
    auto Collection=Album.Snapshot();
    for(int i=1;i<=6;++i) Collection.Assets["r3.album."+std::to_string(i)]=1;
    for(int i=21;i<=23;++i) Collection.Assets["r4.fish."+std::to_string(i)]=1;
    Collection.Assets["r4.fish.25"]=1;
    FLifeSession Missing(Collection);
    CHECK(Missing.Story.AlbumCount()==46 && !Missing.Story.Available(EEnding::Fame));
    Collection.Assets["r4.fish.24"]=1;
    FLifeSession All(Collection);
    Verify(All.Story.AlbumCount()==47 && All.Story.Available(EEnding::Fame),"D excludes rare fish and ending records");
    // No edited save, injected skill, relationship points, goods, playthrough or choices.
    FLifeSession Start;
    FSaveGame Journey;
    CHECK(Start.Snapshot().Economy.Cash==40 && Start.Story.Enter(EEnding::Leave,true));
    CHECK(Start.Story.NextRun(Journey) && Journey.Economy.Skill==0);
    bool TookShop=false;
    for (int day=1;day<=90 && !TookShop;++day)
    {
        FLifeSession Run(Journey);
        const auto& S=Run.Snapshot();
        CHECK(S.Meta.Day==day);
        FWorkDay Shift;
        Shift.BaseWage=day%2?96:80;
        Shift.Hours=4;
        CHECK(Run.Economy.Settle(Shift));
        Run.Story.DockWork();
        Run.Vitals.Adjust(EStatKind::Stamina,-Run.Items.CarryCost(16));
        Run.Vitals.Adjust(EStatKind::Focus,-8);
        Run.Vitals.Adjust(EStatKind::Mood,-2);
        Run.Vitals.Adjust(EStatKind::Hunger,-12);
        CHECK(Run.AdvanceHalfHours(8));
        if (S.Vitals.Food<=60) CHECK(Run.Items.Buy("I02",ECounter::Noodles).Ok);
        auto& Social=Run.Relations;
        if (Social.Friendship("zhou")<5) CHECK(Run.Home.Dine("zhou").Ok);
        for (auto id:{"zhou","chef","mechanic","lan","fang","shen","hang","qing"})
        {
            const auto* Person=Social.Get(id);
            if (Person->Stage>=4) continue;
            if (S.Vitals.Focus.Get(0)>=2) CHECK(Social.Chat(id).Ok);
            if (S.Vitals.Energy>=10 && Person->Debt<100 && Person->Gained<3 && S.Meta.Hour<21)
                Social.Help(id);
            if (Person->Score()>=Person->Person->Events[Person->Stage].Minimum) Social.NextEvent(id,true);
        }
        if (Run.Story.Available(EEnding::Shop))
        {
            CHECK(!Run.Story.Enter(EEnding::Shop,false) && Run.Story.Enter(EEnding::Shop,true));
            printf("natural second run day=%d cash=%d skill=%d zhou=%d stage=%d\n",day,S.Economy.Cash,S.Economy.Skill,
                Social.Friendship("zhou"),Social.Get("zhou")->Stage);
            TookShop=true;
        }
        else
        {
            CHECK(Run.Economy.Spend(Data->Rules().InnPrice));
            Run.Home.Sleep(0);
            Run.Story.Rest();
            CHECK(Run.NextDay());
        }
        CHECK(FStorySystem::Valid(S) && FRelationSystem::Valid(S) && FSaveSystem::Save("natural.ja9",S) &&
            FSaveSystem::Load("natural.ja9",Journey));
    }
    Verify(TookShop && FLifeSession(Journey).Story.Ending()==EEnding::Shop,"fresh game to G, actual second run to C, nightly reload");
    auto BeforeOpen=Stock;
    BeforeOpen.Meta.Hour=16;
    BeforeOpen.Progress.HalfHour=1;
    FLifeSession Early(BeforeOpen);
    CHECK(!Early.Story.Market(2).Ok && !Early.Story.Market(3).Ok);
    CHECK(Early.AdvanceHalfHours(1) && Early.Story.Market(2).Ok);
    auto Closing=Early.Snapshot();
    Closing.Meta.Hour=23;
    FLifeSession Closed(Closing);
    const auto CashAtClose=Closing.Economy.Cash;
    CHECK(!Closed.Story.Market(3).Ok && Closed.NextDay());
    Verify(!Closed.Story.Flag("r4.market.stall") && !Closed.Story.Flag("r4.market.done") &&
        Closed.Snapshot().Economy.Cash<=CashAtClose,"17 inclusive, 23 exclusive, no overnight reward");
    FLifeSession View(Stock);
    CHECK(View.Story.Lookout().Ok && View.Story.Market(3).Ok);
    Verify(View.Snapshot().Progress.MoodAwards[1]==1,"lookout and market share one daily scene");
    auto Weak=Stock;
    Weak.Assets.erase("r4.market.day");
    Weak.Assets.erase("r4.market.stall");
    Weak.Assets.erase("r4.market.sold");
    Weak.Progress.Reputation[1]=2;
    FLifeSession Insufficient(Weak);
    CHECK(!Insufficient.Story.Market(1).Ok);
    Weak.Progress.Reputation[1]=3;
    Weak.Assets["r4.person.seller.c"]=40;
    FLifeSession NotClose(Weak);
    CHECK(!NotClose.Story.Market(1).Ok);
    Weak.Assets["r4.person.seller.c"]=41;
    FLifeSession Qualified(Weak);
    Verify(Qualified.Story.Market(1).Ok,"self-operation requires east reputation 3 and seller closeness 40");
    FSaveGame Basket;
    Basket.Economy.Cash=10000;
    FLifeSession Buyer(Basket);
    for (const auto& Id:Data->Contacts().Goods)
    {
        std::string Key=Id==FName("C14")?"C14.1":std::string(*Id.ToString());
        const auto* Product=Buyer.Items.Find(Key);
        CHECK(Product && Product->Counter!=ECounter::None && Buyer.Items.Buy(Key,Product->Counter).Ok);
        if(Product->InBag()) CHECK(Buyer.Items.Discard(Key).Ok);
    }
    Verify(Buyer.Story.AlbumCount()==12,"all 12 products purchasable and permanent after disposal");
    auto Pending=Collection;
    Pending.Assets.erase("r3.album.6");
    Pending.Assets["quay.chapter.completed"]=6;
    FLifeSession Last(Pending);
    Last.Story.Acknowledge();
    CHECK(Last.Home.Photograph(6).Ok);
    Verify(Last.Story.Prompt() && Last.Story.Available(EEnding::Fame) && Last.Story.Ending()==EEnding::None,
        "last photo triggers D choice without auto ending");
    FSaveGame Fault;
    Fault.Assets["r4.cross"]=4;
    Verify(!FSaveSystem::Save("overflow.ja9",Fault) && !FStorySystem::Valid(Fault),"core write and session validation both reject overflow");
    FLifeSession Repaid;
    Verify(!Repaid.Relations.NextEvent("man",true).Ok && Repaid.Relations.Get("man")->Heart==0,
        "untrusted contact cannot collect heart events");
    printf("failed acceptance checks = %d\n",blocked);
    return blocked?1:0;
}
