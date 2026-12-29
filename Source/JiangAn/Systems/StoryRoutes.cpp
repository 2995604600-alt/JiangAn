#include "StorySystem.h"
#include "LifeSession.h"
#include "../Core/DataTable.h"
#include <algorithm>

namespace JiangAn
{
namespace
{
const FStoryRules& StoryRules() { return FDataTable::Get().Contacts().Story; }
std::string HiddenKey(int32 Line) { return "r4.hidden."+std::to_string(Line); }
std::string ProductKey(FName Id)
{
    const FString Name=Id.ToString();
    return std::string("r4.goods.")+TCHAR_TO_UTF8(*Name);
}
void ClearBatch(FSaveGame& S)
{
    for (auto K:{"r4.market.stall","r4.market.day","r4.market.sold"}) S.Assets.erase(K);
}
}

bool FStorySystem::OwnsHome() const
{
    for (int32 Unit:{27,28,29}) if (Life.Assets.Contract(Unit).Bought) return true;
    return false;
}

void FStorySystem::Notify()
{
    if (Ending()==EEnding::None) State.Assets["r4.prompt"]=1;
}

bool FStorySystem::Prompt() const { return Flag("r4.prompt") && Ending()==EEnding::None; }
void FStorySystem::Acknowledge() { State.Assets.erase("r4.prompt"); }

void FStorySystem::OnDay()
{
    // Unsettled stock expires. Never issue a sale or an event reward at midnight.
    ClearBatch(State);
}

bool FStorySystem::NextRun(FSaveGame& Out) const
{
    if (State.Meta.Playthrough!=1 || Ending()==EEnding::None) return false;
    const auto& C=StoryRules();
    FSaveGame Fresh;
    Fresh.Meta.Playthrough=2;
    Fresh.Economy.Cash=C.SecondCash;
    Fresh.Economy.Skill=State.Economy.Skill*C.SkillKeep/100;
    Fresh.Relations.Bond=State.Relations.Bond;
    for (int32 I=0;I<2;++I) Fresh.Progress.Reputation[I]=std::max(0,State.Progress.Reputation[I]-C.RepLoss);
    for (const auto& P:State.Assets)
    {
        const auto& K=P.first;
        if (K=="r3.friend.chen" || (K.find("r4.person.")==0 && K.size()>=7 && K.compare(K.size()-7,7,".friend")==0) ||
            K.find("r3.album.")==0 || K.find("r4.goods.")==0 || K.find("r4.fish.")==0 ||
            K.find("r4.history.")==0 || K=="r4.transit") Fresh.Assets[K]=P.second;
        if (K.find("r4.skill.")==0)
        {
            const int32 Value=int64(P.second)*C.TrainingKeep/100;
            if (Value) Fresh.Assets[K]=Value;
        }
    }
    Fresh.Assets["r4.history."+std::to_string(int32(Ending()))]=1;
    Out=std::move(Fresh);
    return true;
}

void FStorySystem::Discover(FName Item)
{
    for (const auto* Key:{TEXT("I25"),TEXT("I16"),TEXT("I17"),TEXT("I18")})
        if (Item==FName(Key)) State.Assets[std::string("r4.visit.")+TCHAR_TO_UTF8(Key)]=1;
    for (const auto& Id:FDataTable::Get().Contacts().Goods)
        if (Id==Item)
        {
            if (State.Assets.emplace(ProductKey(Id),1).second && AlbumCount()==StoryRules().AlbumSize) Notify();
            break;
        }
}

int32 FStorySystem::AlbumCount() const
{
    int32 Count=Life.Activities.FishCount();
    const auto& Cast=FDataTable::Get().Contacts();
    for (const auto& Id:Cast.Goods) Count+=int32(State.Assets.count(ProductKey(Id)));
    for (const auto& P:Cast.People) Count+=int32(Life.Relations.Friendship(P.Id)>0);
    for (int32 I=1;I<=6;++I) Count+=int32(State.Assets.count("r3.album."+std::to_string(I)));
    return Count;
}

void FStorySystem::Work(FName Type)
{
    // Even if chat has exhausted the gain limit, the first shift consumes today's opportunity.
    for (const auto& P:FDataTable::Get().Contacts().People)
    {
        if (P.WorkType.IsEmpty() || FName(*P.WorkType)!=Type) continue;
        const FString Id=P.Id.ToString();
        const auto Key=std::string("r4.work.")+TCHAR_TO_UTF8(*Id);
        if (Flag(Key.c_str())==State.Meta.Day) continue;
        State.Assets[Key]=State.Meta.Day;
        Life.Relations.Change(P.Id,0,StoryRules().WorkRespect);
    }
}

void FStorySystem::AwardScene()
{
    if (Flag("r4.scene.day")==State.Meta.Day) return;
    State.Assets["r4.scene.day"]=State.Meta.Day;
    Life.Vitals.AddCap(EStatKind::Mood,EGrowth::Scene);
}

FItemResult FStorySystem::Lookout()
{
    const auto& C=StoryRules();
    const bool Rain=Flag("quay.rain")!=0;
    if (!Life.AdvanceHalfHours(C.LookTime)) return {false,TEXT("今日观景时间不足")};
    Life.Vitals.Adjust(EStatKind::Mood,Rain?C.LookRain:C.LookMood);
    AwardScene();
    return {true,Rain?TEXT("雨中看江  ·  心情 +8"):State.Meta.Hour*2+State.Progress.HalfHour<=16?
        TEXT("山顶日出  ·  心情 +6"):TEXT("山顶看江  ·  心情 +6")};
}

FItemResult FStorySystem::Cross(int32 Mode)
{
    if (Mode<0 || Mode>2 || !Flag("r4.bank")) return {false,TEXT("先在第三章选定去留")};
    const auto& C=StoryRules();
    if (State.Meta.Hour>=FCalendar::LastHour || (Mode==1 && State.Meta.Hour>=C.CableClose))
        return {false,TEXT("今日已停运")};
    const int32 Fare=Mode==1?C.CableFare:Mode==2?C.BusFare:0;
    if (Fare && !Life.Economy.Spend(Fare)) return {false,TEXT("车费不足")};
    if (Mode==1) Life.AdvanceHalfHours(C.CableTime);
    State.Assets["r4.transit"]|=1<<Mode;
    EastWork();
    if (Flag("r4.transit")==7 && Flag("r4.hill"))
        State.Assets["quay.chapter.completed"]=std::max(6,Flag("quay.chapter.completed"));
    const TCHAR* Text[]={TEXT("走过跨江大桥  ·  桥修好之前，这条江只有船。"),
        TEXT("索道中段  ·  四块钱，就为看这一眼。你说值不值？"),
        TEXT("L3 司机  ·  桥上不许停车。要看风景，坐索道去。")};
    return {true,Text[Mode]};
}

FItemResult FStorySystem::Market(int32 Action)
{
    const auto& C=StoryRules();
    const int32 Day=State.Meta.Day, Hour=State.Meta.Hour;
    if (Action<0 || Action>3 || Chapter()<7 || Flag("r4.transit")!=7 ||
        State.Economy.Skill<C.MarketSkill || !Life.Relations.Get(TEXT("seller"))->Stage)
        return {false,TEXT("需手艺 2、三种过江体验及摊主第一节")};
    if (Hour<C.MarketOpen || Hour>=C.MarketClose || Flag("r4.market.closed")==Day)
        return {false,TEXT("17 点至 23 点经营，每晚结算一次")};
    const bool Active=Flag("r4.market.day")==Day;
    if (!Active && (State.Progress.Reputation[1]<C.MarketRep || Life.Relations.Get(TEXT("seller"))->Close<C.SellerClose))
        return {false,TEXT("需要对岸声望 3、摊主代表亲近 40")};
    if (Action<2)
    {
        if (Active || !Life.Economy.Spend(C.Batch)) return {false,TEXT("已有货物或余额不足")};
        State.Assets["r4.market.day"]=Day;
        State.Assets["r4.market.stall"]=Action+1;
        return {true,TEXT("进货完成  ·  逐份售卖，收市前结算")};
    }
    const int32 Sold=Flag("r4.market.sold");
    if (!Active) return {false,TEXT("请先选摊进货")};
    if (Action==2)
    {
        if (Sold>=C.Units) return {false,TEXT("已经卖完，请结算")};
        State.Assets["r4.market.sold"]=Sold+1;
        return {true,FString::Printf(TEXT("已售 %d / %d 份"),Sold+1,C.Units)};
    }
    if (!Sold) return {false,TEXT("还没有成交")};
    const int32 Loss=(Hour>=C.HotHour?C.HotLoss:Hour>=C.WarmHour?C.WarmLoss:0)+(Flag("quay.rain")?C.RainLoss:0);
    const int32 Net=Sold*C.Price-Loss;
    if (Net>1000000000-State.Economy.Cash || (Net<0 && !Life.Economy.Spend(-Net)))
        return {false,TEXT("无法结算，请检查余额或继续售卖")};
    if (Net>0) State.Economy.Cash+=Net;
    ClearBatch(State);
    State.Assets["r4.market.closed"]=Day;
    State.Assets["r4.market.done"]=1;
    Work(TEXT("market"));
    AwardScene();
    return {true,FString::Printf(TEXT("营业额 %d  ·  损耗 %d  ·  净赚 %d 元"),Sold*C.Price,Loss,Net-C.Batch)};
}

int32 FStorySystem::EastStep() const
{
    int32 N=0;
    for (auto Key:{"r4.east.net","r4.east.bath","r4.east.fish","r4.east.cafe"})
    {
        if (!Flag(Key)) break;
        ++N;
    }
    return N;
}

void FStorySystem::EastCatch()
{
    if (Chapter()==8 && EastStep()==2) State.Assets["r4.east.fish"]=1;
}

FItemResult FStorySystem::Explore()
{
    const auto& C=StoryRules();
    if (Chapter()!=8) return {false,Objective()};
    switch (EastStep())
    {
    case 0:
    case 1:
    {
        const bool Net=EastStep()==0;
        if (State.Meta.Hour<(Net?C.NetOpen:C.BathOpen)) return {false,TEXT("网吧 8 点、洗浴 10 点开门")};
        auto Paid=Life.Items.Buy(Net?"I25":"I16",Net?ECounter::Market:ECounter::Pharmacy);
        if (!Paid.Ok) return Paid;
        State.Assets["r4.east.open"]=1;
        State.Assets[Net?"r4.east.net":"r4.east.bath"]=1;
        return {true,Net?TEXT("网管递来明天的紧缺品种清单。"):TEXT("搓澡师傅说起这条江的旧事。")};
    }
    case 2: return {false,Objective()};
    case 3:
        if (Flag("quay.rain") || State.Meta.Hour<C.CafeOpen || State.Meta.Hour>=FCalendar::LastHour)
            return {false,TEXT("露天座需要晴天，8 至 23 点开放")};
        State.Assets["r4.east.cafe"]=1;
        State.Assets["quay.chapter.completed"]=8;
        Life.Vitals.Adjust(EStatKind::Mood,C.ParkMood);
        return {true,TEXT("露天座  ·  遇到了看江的业主。")};
    default:
        if (State.Economy.Cash<C.ChapterCash || State.Progress.Reputation[1]<C.ChapterRep ||
            Life.Relations.Friendship(TEXT("steward"))<C.HomeFriend) return {false,Objective()};
        State.Assets["r4.home.ready"]=1;
        return {true,TEXT("管家  ·  那栋房子空了两年。要我帮你办手续吗？")};
    }
}

int32 FStorySystem::HiddenStop(int32 Line) const
{
    if (Line<0 || Line>=3 || State.Meta.Playthrough!=2) return -1;
    const int32 Step=Flag(HiddenKey(Line).c_str());
    return Step>=5?-1:FDataTable::Get().Contacts().Hidden[Line*5+Step].Stop;
}

FItemResult FStorySystem::Hidden(int32 Line,int32 Stop)
{
    if (Stop<0 || HiddenStop(Line)!=Stop) return {false,TEXT("请先前往对应地点")};
    if (Line==0 && State.Meta.Day<StoryRules().HiddenDay) return {false,TEXT("周明远第 20 天回来")};
    const auto Key=HiddenKey(Line);
    const int32 Step=Flag(Key.c_str());
    const auto& Scene=FDataTable::Get().Contacts().Hidden[Line*5+Step];
    State.Assets[Key]=Step+1;
    if (Scene.Axis) State.Assets[Key+".axis."+std::to_string(Scene.Axis)]=StoryRules().HiddenGain;
    if (Step==4)
    {
        State.Assets["r4.hidden.complete"]=1;
        Life.Vitals.AddCap(EStatKind::Mood,EGrowth::Secret);
        Notify();
    }
    return {true,Scene.Text};
}
}
