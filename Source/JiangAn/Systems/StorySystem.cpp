#include "StorySystem.h"
#include "LifeSession.h"
#include "../Core/DataTable.h"
#include <algorithm>

namespace JiangAn
{
namespace
{
constexpr int32 DockPoint=0, Ferry=1, Diner=2, River=3, Lodging=4, Trade=7;
struct FTask { const TCHAR* Id; int32 Place; const TCHAR* Title; };
const FTask Quests[]={
    {TEXT("xu"),DockPoint,TEXT("许师傅  ·  码头搬货")},
    {TEXT("lan"),Diner,TEXT("兰姨  ·  买一份饭")},
    {TEXT("man"),DockPoint,TEXT("小满  ·  包裹分拣")},
    {TEXT("zhou"),Trade,TEXT("老周  ·  修车学徒")},
    {TEXT("wu"),Lodging,TEXT("吴姐  ·  在旅社过夜")},
    {TEXT("chen"),Ferry,TEXT("陈伯  ·  江边散心")}
};
}

int32 FStorySystem::Flag(const char* Key) const
{
    const auto It=State.Assets.find(Key);
    return It==State.Assets.end()?0:It->second;
}

bool FStorySystem::Valid(const FSaveGame& S)
{
    const auto Within=[&](const char* Key,int32 Limit) {
        auto It=S.Assets.find(Key);
        return It==S.Assets.end() || (It->second>0 && It->second<=Limit);
    };
    const auto& R=FDataTable::Get().Contacts().Story;
    for (auto Key:{"r4.hill","r4.nightmarket","r4.loan","r4.east.net","r4.east.bath","r4.east.fish",
        "r4.east.cafe","r4.hidden.complete","r4.engaged","r4.prompt","r4.market.done","r4.east.open","r4.home.ready"})
        if (!Within(Key,1)) return false;
    const bool Active=S.Assets.count("r4.market.stall")!=0;
    if (Active!=(S.Assets.count("r4.market.day")!=0) || (!Active && S.Assets.count("r4.market.sold")) ||
        (Active && (S.Assets.at("r4.market.day")!=S.Meta.Day || (S.Assets.count("r4.market.closed") &&
         S.Assets.at("r4.market.closed")==S.Meta.Day)))) return false;
    for (const auto& It:S.Assets)
        if (It.first.find("r4.work.")==0 && (It.second<1 || It.second>S.Meta.Day)) return false;
    const char* Prev="r4.nightmarket";
    for (auto Key:{"r4.east.open","r4.east.net","r4.east.bath","r4.east.fish","r4.east.cafe","r4.home.ready"})
    {
        if (S.Assets.count(Key) && !S.Assets.count(Prev)) return false;
        Prev=Key;
    }
    for (auto Key:{"r4.hidden.0","r4.hidden.1","r4.hidden.2"})
        if (!Within(Key,S.Meta.Playthrough==2?5:0)) return false;
    return Within("r4.cross",R.Crossings) && Within("quay.chapter.completed",9) &&
        Within("r4.transit",7) && Within("r4.market.stall",2) && Within("r4.market.sold",R.Units) &&
        Within("r4.market.closed",S.Meta.Day) && Within("r4.scene.day",S.Meta.Day) &&
        Within("r4.start",3) && Within("r4.bank",2) && Within("r4.branch",2) &&
        Within("r4.ending",7) && Within("r4.defer",S.Meta.Day) && Within("r4.zhou.choice",2);
}

void FStorySystem::DockWork()
{
    Work(TEXT("dock"));
    if (!Flag("r4.start")) State.Assets["r4.start"]=1;
    if (State.Story.Story==1) ++State.Story.Story;
}

void FStorySystem::Meal(FName Product)
{
    if (Flag("r4.start")==1 && (Product==FName(TEXT("I01")) || Product==FName(TEXT("I05"))))
        State.Assets["r4.start"]=2;
    if (State.Story.Story==4 && Product==FName(TEXT("I02"))) ++State.Story.Story;
}

void FStorySystem::Rest()
{
    if (Flag("r4.start")==2) State.Assets["r4.start"]=3;
    if (State.Story.Story==13) ++State.Story.Story;
}

void FStorySystem::RiverWalk()
{
    if (State.Story.Story==16) ++State.Story.Story;
}

void FStorySystem::EastWork()
{
    if (Flag("r4.cross")<FDataTable::Get().Contacts().Story.Crossings) ++State.Assets["r4.cross"];
}

int32 FStorySystem::Chapter() const
{
    if (!State.Story.Story && Flag("r4.start")<3) return 1;
    if (State.Story.Story<18) return 2;
    if (!Flag("r4.bank")) return 3;
    if (!Flag("r4.branch") && !State.Economy.Stall) return 4;
    if (!Flag("r4.hill")) return 5;
    if (Flag("r4.cross")<FDataTable::Get().Contacts().Story.Crossings) return 6;
    if (!Flag("r4.east.open") && (!Flag("r4.nightmarket") || State.Progress.Reputation[1]<FDataTable::Get().Contacts().Story.Community)) return 7;
    if (EastStep()<4 || !Flag("r4.home.ready")) return 8;
    return 9;
}

int32 FStorySystem::Target() const
{
    const int32 Step=State.Story.Story;
    switch (Chapter())
    {
    case 1: return Flag("r4.start")==0?DockPoint:Flag("r4.start")==1?Diner:Lodging;
    case 2: return Step==16?River:Quests[Step/3].Place;
    case 3: return DockPoint;
    case 4: return Trade;
    case 7: return Flag("r4.nightmarket")?DockPoint:Trade;
    case 5: return Lodging;
    case 6: return DockPoint;
    case 8: return EastStep()==2?River:EastStep()==4?Lodging:Trade;
    default:return Lodging;
    }
}

FString FStorySystem::Objective() const
{
    const int32 Step=State.Story.Story;
    switch (Chapter())
    {
    case 1: return Flag("r4.start")==0?TEXT("落脚  /  去码头完成日结"):Flag("r4.start")==1?
        TEXT("落脚  /  去兰姨面馆吃一碗面"):TEXT("落脚  /  去旅社过夜");
    case 2: return FString::Printf(TEXT("旧渡口  %d / 6    %s   ·   %s"),Step/3+1,Quests[Step/3].Title,
        Step%3==0?TEXT("接任务"):Step%3==2?TEXT("交任务"):TEXT("进行中"));
    case 3: return TEXT("复航之后  /  先去对岸工作，再选择去留");
    case 4: return TEXT("半山  /  手艺 3 后选择开摊或投靠");
    case 5: return TEXT("山顶  /  吴姐交情达到 2 后看江");
    case 6: return FString::Printf(TEXT("过江  /  到访对岸 %d / 3"),Flag("r4.cross"));
    case 7:
        if (Flag("r4.nightmarket")) return TEXT("前往码头  /  对岸声望达到 5 后进入东翼");
        if (Flag("r4.transit")!=7) return TEXT("过江图鉴  /  体验桥、索道与公交");
        if (!Life.Relations.Get(TEXT("seller"))->Stage) return TEXT("夜市  /  在街坊页找摊主代表商量租摊");
        if (!Flag("r4.market.done")) return TEXT("夜市  /  17–23 时经营 EK7 或 EK8");
        return TEXT("夜市  /  找摊主代表结算后交任务");
    case 8:
    {
        const TCHAR* Steps[]={TEXT("网吧查单   2 元"),TEXT("洗浴听旧事   12 元"),TEXT("从南桥头去东翼钓场实钓一条鱼"),
            TEXT("晴天到露天座见业主"),TEXT("安家  /  现金 3000、对岸声望 3、管家交情 3")};
        return Steps[EastStep()];
    }
    default:return TEXT("安家  /  去留由你决定");
    }
}

FItemResult FStorySystem::Advance(int32 Place,int32 Choice)
{
    if (Ending()!=EEnding::None || Place!=Target() || Choice<0 || Choice>1 || (Choice && Chapter()!=3 && Chapter()!=4)) return {false,TEXT("先去目标地点")};
    auto& Step=State.Story.Story;
    const auto& R=FDataTable::Get().Rules();
    const auto& C=FDataTable::Get().Contacts().Story;
    switch (Chapter())
    {
    case 2:
    {
        const auto& Task=Quests[Step/3];
        if (Step%3==0) { ++Step; return {true,Task.Title}; }
        if (Step%3==2)
        {
            const int32 Pay=C.QuestBase+C.QuestStep*(Step/3);
            if (State.Economy.Cash>1000000000-Pay) return {false,TEXT("现金超过上限")};
            State.Economy.Cash+=Pay;
            Life.Vitals.Adjust(EStatKind::Mood,C.QuestMood);
            Life.Relations.Befriend(Task.Id,C.FriendGain);
            Life.Relations.Change(Task.Id,0,C.FriendGain);
            ++Step;
            return {true,FString::Printf(TEXT("任务完成   +%d 元    交情 +1"),Pay)};
        }
        if (Step!=7 && Step!=10) return {false,TEXT("请在街区完成任务后再回来")};
        const bool Sort=Step==7;
        const int32 Cost=Sort?C.SortCost:C.FixCost, Food=Sort?C.SortFood:C.FixFood;
        FWorkDay Work;
        Work.BaseWage=Sort?C.SortWage:C.FixWage;
        Work.Hours=Sort?C.SortHours:C.FixHours;
        if (State.Meta.Hour*2+State.Progress.HalfHour+2*Work.Hours>2*(Sort?C.SortClose:C.FixClose) ||
            State.Vitals.Energy<Cost || State.Vitals.Food<Food || State.Vitals.Mood<C.MinMood ||
            !Life.Economy.Settle(Work)) return {false,TEXT("今日已结算、状态不足或过了工时")};
        Life.Vitals.Adjust(EStatKind::Stamina,-Cost);
        Life.Vitals.Adjust(EStatKind::Hunger,-Food);
        Life.Vitals.Adjust(EStatKind::Mood,Sort?0:C.FixMood);
        Life.AdvanceHalfHours(Work.Hours*2);
        this->Work(Sort?TEXT("dock"):TEXT("repair"));
        if (!Sort) Life.Economy.SetSkill(State.Economy.Skill+1);
        ++Step;
        return {true,TEXT("完工，找委托人交任务")};
    }
    case 3:
        if (!Flag("r4.cross")) return {false,TEXT("先在码头完成一次对岸交货")};
        State.Assets["r4.bank"]=Choice+1;
        State.Progress.Reputation[Choice]=std::min(R.ReputationCap,State.Progress.Reputation[Choice]+1);
        State.Progress.LastContact[Choice]=State.Meta.Day;
        return {true,Choice?TEXT("过江看看"):TEXT("留在北岸")};
    case 4:
        if (State.Economy.Skill<R.OpenSkill) return {false,TEXT("需要手艺 3")};
        if (Choice)
        {
            if (!Life.Economy.Spend(C.Affiliate)) return {false,TEXT("需要 300 元")};
            Life.Relations.Befriend(TEXT("zhou"),C.AffiliateFriend);
        }
        else if (!Life.Economy.OpenStall()) return {false,TEXT("首次开摊需要 840 元")};
        State.Assets["r4.branch"]=Choice+1;
        return {true,Choice?TEXT("挂在老周名下，修理分成三成"):TEXT("已独立开摊")};
    case 5:
        if (Life.Relations.Friendship(TEXT("wu"))<C.HillFriend) return {false,TEXT("需要吴姐交情 2")};
        State.Assets["r4.hill"]=1;
        State.Assets["quay.chapter.completed"]=std::max(Flag("r4.transit")==7?6:5,Flag("quay.chapter.completed"));
        return {true,TEXT("陈伯：我在这条江上撑了三十年船。从前对岸是农田，现在全是灯。")};
    case 7:
        if (Flag("r4.nightmarket")) return {false,Objective()};
        if (Flag("r4.transit")!=7 || !Flag("r4.market.done") || Life.Relations.Get(TEXT("seller"))->Stage<2) return {false,TEXT("先完成摊主代表第二节")};
        State.Assets["r4.nightmarket"]=1;
        State.Assets["quay.chapter.completed"]=7;
        return {true,TEXT("夜市收摊")};
    case 8: return Explore();
    default:return {false,Objective()};
    }
}

EEnding FStorySystem::Ending() const { return static_cast<EEnding>(Flag("r4.ending")); }

bool FStorySystem::Available(EEnding Which) const
{
    if (Ending()!=EEnding::None) return false;
    const bool Own=OwnsHome();
    const auto& C=FDataTable::Get().Contacts().Story;
    const auto& Rep=State.Progress.Reputation;
    switch (Which)
    {
    case EEnding::Home: return Own && Life.Relations.Friendship(TEXT("steward"))>=C.HomeFriend;
    case EEnding::Letter: return State.Economy.Cash>=C.Postage && Life.Relations.Get(TEXT("shen"))->Stage==5;
    case EEnding::Shop: return State.Economy.Skill>=C.ShopSkill && Life.Relations.Friendship(TEXT("zhou"))>=C.ShopFriend && Flag("r4.zhou.choice")==1;
    case EEnding::Fame: return Rep[0]>=C.Community && Rep[1]>=C.Community && State.Economy.Skill>=FDataTable::Get().Rules().SecondSkillCap && AlbumCount()==C.AlbumSize;
    case EEnding::Visitor: return State.Meta.Playthrough==2 && Own && Rep[1]>=C.Community && Flag("r4.hidden.complete");
    case EEnding::Couple: return Own && Rep[1]>=C.Community && Flag("r4.engaged");
    case EEnding::Leave: return true;
    default:return false;
    }
}

bool FStorySystem::Enter(EEnding Which,bool Confirmed)
{
    if (!Confirmed || !Available(Which)) return false;
    if (Which==EEnding::Letter && !Life.Economy.Spend(FDataTable::Get().Contacts().Story.Postage)) return false;
    Acknowledge();
    State.Assets["r4.ending"]=static_cast<int32>(Which);
    State.Assets["r4.history."+std::to_string(static_cast<int32>(Which))]=1;
    Life.Events.Publish(EGameEvent::StoryFlagSet,{TEXT("ending"),int32(Which),State.Meta.Day,State.Meta.Hour});
    return true;
}

bool FStorySystem::Reminder() const
{
    const auto& R=FDataTable::Get().Contacts().Story;
    return State.Meta.Day>=R.RemindDay && (State.Meta.Day-R.RemindDay)%R.RemindInterval==0 && Flag("r4.defer")!=State.Meta.Day && Ending()==EEnding::None;
}
void FStorySystem::Defer()
{
    if (Reminder()) State.Assets["r4.defer"]=State.Meta.Day;
}
}
