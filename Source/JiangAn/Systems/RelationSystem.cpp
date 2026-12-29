#include "RelationSystem.h"
#include "LifeSession.h"
#include "../Core/DataTable.h"
#include <algorithm>

namespace JiangAn
{
namespace
{
const FRelationRules& CastRules() { return FDataTable::Get().Contacts(); }
std::string Prefix(FName Id)
{
    const FString Text=Id.ToString();
    return std::string("r4.person.")+TCHAR_TO_UTF8(*Text)+".";
}
int32 ReadField(const FSaveGame& S,const std::string& Key,int32 Default=0)
{
    const auto It=S.Assets.find(Key);
    return It==S.Assets.end()?Default:It->second;
}
FBond RestoreBond(const FSaveGame& S,const FContact& P)
{
    const auto K=Prefix(P.Id);
    return {&P,ReadField(S,K+"r",P.Respect+1)-1,ReadField(S,K+"c",P.Close+1)-1,
        ReadField(S,K+"d",P.Debt+1)-1,ReadField(S,K+"heart"),ReadField(S,K+"stage"),
        ReadField(S,K+"last"),ReadField(S,K+"chat"),ReadField(S,K+"gain")};
}
}

int32 FBond::Score() const
{
    const auto Main=Person->Axis==0?Respect:Person->Axis==1?Close:Debt;
    const int32 Weight=CastRules().Story.AxisWeight;
    return (Respect+Close+Debt+(Weight-1)*Main)/(Weight+2);
}

FRelationSystem::FRelationSystem(FSaveGame& Save,FLifeSession& Session):State(Save),Life(Session)
{
    for (const auto& P:CastRules().People) Bonds.Add(P.Id,RestoreBond(State,P));
}

bool FRelationSystem::Valid(const FSaveGame& S)
{
    const auto& R=CastRules();
    for (const auto& P:R.People)
    {
        const auto B=RestoreBond(S,P);
        for (int32 N:{B.Respect,B.Close,B.Debt}) if (N<0 || N>R.Story.AxisCap) return false;
        if (B.Stage<0 || B.Stage>P.Events.Num() || B.Heart<0 || B.Heart>std::max(0,B.Score()-R.HeartGap) ||
            (B.Heart && !R.Romance.Contains(P.Id)) || B.Last>S.Meta.Day || B.ChatDay>B.Last ||
            B.Gained>R.DailyLimit || (B.Gained && B.Last!=S.Meta.Day) || ReadField(S,Prefix(P.Id)+"friend")>R.Story.FriendCap ||
            ReadField(S,Prefix(P.Id)+"hearts")>7 || ReadField(S,Prefix(P.Id)+"help")>S.Meta.Day) return false;
    }
    return ReadField(S,"r4.dates")<=R.Story.WeeklyDates;
}

void FRelationSystem::Persist(const FBond& B)
{
    const auto K=Prefix(B.Person->Id);
    auto Set=[&](const char* Field,int32 Value) {
        if (Value) State.Assets[K+Field]=Value; else State.Assets.erase(K+Field);
    };
    Set("r",B.Respect+1); Set("c",B.Close+1); Set("d",B.Debt+1);
    Set("last",B.Last); Set("chat",B.ChatDay); Set("gain",B.Gained);
    Set("stage",B.Stage); Set("heart",B.Heart);
}

bool FRelationSystem::Romantic(FName Id) const
{
    const auto* Info=CastRules().Romance.Find(Id);
    return Info && State.Meta.Playthrough>=Info->Playthrough;
}

int32 FRelationSystem::Friendship(FName Id) const
{
    if (Id==FName(TEXT("chen"))) return Life.Home.Friendship();
    return ReadField(State,Prefix(Id)+"friend");
}

void FRelationSystem::Befriend(FName Id,int32 Gain)
{
    if (!Get(Id) || Gain<=0) return;
    if (Id==FName(TEXT("chen"))) { Life.Home.AddFriendship(Gain); return; }
    const int32 Before=Friendship(Id);
    const int32 After=std::min(CastRules().Story.FriendCap,Before+Gain);
    State.Assets[Prefix(Id)+"friend"]=After;
    if (!Before && Life.Story.AlbumCount()==CastRules().Story.AlbumSize) Life.Story.Notify();
    if (Before<CastRules().Story.FriendCap && After==CastRules().Story.FriendCap) Life.Vitals.AddCap(EStatKind::Mood,EGrowth::Friendship);
}

int32 FRelationSystem::Change(FName Id,int32 Axis,int32 Delta)
{
    auto* B=Bonds.Find(Id);
    if (!B || Axis<0 || Axis>2) return 0;
    auto& Value=Axis==0?B->Respect:Axis==1?B->Close:B->Debt;
    const int32 Before=Value;
    const auto& R=CastRules();
    if (Delta>0)
    {
        if (State.Vitals.Mood<FDataTable::Get().Rules().LowMoodThreshold) Delta/=2;
        Delta=std::min(Delta,R.DailyLimit-B->Gained);
    }
    Value=std::clamp(Delta,-Before,R.Story.AxisCap-Before)+Before;
    B->Gained+=std::max(0,Value-Before);
    B->Last=State.Meta.Day;
    B->Heart=std::min(B->Heart,std::max(0,B->Score()-R.HeartGap));
    Persist(*B);
    Life.Events.Publish(EGameEvent::RelationshipChanged,{Id,B->Score(),State.Meta.Day,State.Meta.Hour});
    return Value-Before;
}

FItemResult FRelationSystem::Chat(FName Id)
{
    auto* B=Bonds.Find(Id);
    if (!B || B->ChatDay==State.Meta.Day) return {false,TEXT("今天聊过了，明天再来")};
    if (State.Vitals.Focus.Get(0)<CastRules().Story.ChatFocus || State.Meta.Hour>=FCalendar::LastHour)
        return {false,TEXT("精力不足或已到休息时间")};
    const bool First=!B->ChatDay;
    B->ChatDay=State.Meta.Day;
    // 闲聊增加亲近，低心情在 Change 中统一处理。
    int32 Gain=State.Vitals.Mood>=CastRules().Story.GoodMood?CastRules().Story.ChatGain:1;
    Change(Id,1,Gain);
    Life.Vitals.Adjust(EStatKind::Focus,-CastRules().Story.ChatFocus);
    Life.Vitals.Adjust(EStatKind::Mood,CastRules().Story.ChatMood);
    const auto& Lines=B->Person->Lines;
    const bool Wet=State.Assets.count("quay.rain")!=0;
    const FString When=First?TEXT("初见"):Wet?TEXT("天气"):TEXT("日常");
    for (int32 I=0;I<Lines.Num();++I)
    {
        const auto& L=Lines[(I+(First?0:State.Meta.Day))%Lines.Num()];
        if (L.When==When) return {true,L.Text};
    }
    return {true,Lines[0].Text};
}

FItemResult FRelationSystem::Help(FName Id)
{
    const auto* B=Get(Id);
    if (!B) return {false,TEXT("没有这位街坊")};
    const auto Key=Prefix(Id)+"help";
    if (ReadField(State,Key)==State.Meta.Day || B->Gained>=CastRules().DailyLimit || B->Debt>=CastRules().Story.AxisCap)
        return {false,TEXT("今天不用帮忙了")};
    if (State.Vitals.Energy<CastRules().Story.HelpEnergy || State.Progress.SickDays || !Life.AdvanceHalfHours(CastRules().Story.HelpTime))
        return {false,TEXT("需要健康、5 点体力和一小时")};
    State.Assets[Key]=State.Meta.Day;
    Life.Vitals.Adjust(EStatKind::Stamina,-CastRules().Story.HelpEnergy);
    const auto Gain=Change(Id,2,CastRules().Story.HelpDebt);
    Life.Vitals.Adjust(EStatKind::Mood,CastRules().Story.HelpMood);
    return {true,FString::Printf(TEXT("帮忙一小时  ·  亏欠 +%d"),Gain)};
}

void FRelationSystem::OnDay()
{
    const auto& R=CastRules();
    if (FCalendar::Week(State.Meta.Day)!=FCalendar::Week(State.Meta.Day-1)) State.Assets.erase("r4.dates");
    for (const auto& P:R.People)
    {
        auto& B=*Bonds.Find(P.Id);
        if (!B.Last) continue;
        const bool Decay=(State.Meta.Day-B.Last)%R.DecayDays==0;
        if (!B.Gained && !Decay) continue;
        B.Gained=0;
        if (Decay)
        {
            for (auto* Axis:{&B.Respect,&B.Close,&B.Debt}) *Axis=std::max(0,*Axis-R.Decay);
            B.Heart=std::min(B.Heart,std::max(0,B.Score()-R.HeartGap));
        }
        Persist(B);
    }
}

FItemResult FRelationSystem::NextEvent(FName Id,bool Accept)
{
    auto* B=Bonds.Find(Id);
    if (!B || !B->Person->Events.IsValidIndex(B->Stage)) return {false,TEXT("这段故事已经结束")};
    const auto& Event=B->Person->Events[B->Stage];
    if (B->Score()<Event.Minimum) return {false,FString::Printf(TEXT("需要好感达到 %d"),Event.Minimum)};
    const int32 Step=B->Stage+1;
    const bool Loan=Id==FName(TEXT("man")) && Step==3;
    const bool Shop=Id==FName(TEXT("zhou")) && Step==4;
    if (!Event.RequiredFlag.IsEmpty() && !State.Assets.count(TCHAR_TO_UTF8(*Event.RequiredFlag)))
    {
        if (Id==FName(TEXT("seller"))) return {false,Step==2?TEXT("先在夜市实际经营并结算"):TEXT("雨天再来看看摊位")};
        return {false,TEXT("请先完成  ·  ")+Event.Summary};
    }
    if (!Accept && !Shop && !Loan) return {false,TEXT("下次再聊")};
    if (Id==FName(TEXT("wei")) && Step==1 && !Life.Assets.Pet().Id) return {false,TEXT("先领回一只宠物")};
    if (Id==FName(TEXT("steward")) && Step==5 && !Life.Story.OwnsHome()) return {false,TEXT("购买住宅后再来领钥匙")};
    if (Id==FName(TEXT("hang")) && Step==2 && State.Assets.count("quay.rain")) return {false,TEXT("雨天露天座关闭")};
    if (Id==FName(TEXT("wu")) && Step==4 && !State.Progress.SickDays) return {false,TEXT("生病时再找吴姐")};
    const bool Repay=Id==FName(TEXT("man")) && Step==4 && State.Assets.count("r4.loan");
    const int32 Cash=Event.Cash-(Loan && Accept?CastRules().Story.Loan:0)+(Repay?CastRules().Story.Loan:0);
    if (Cash>1000000000-State.Economy.Cash || (Cash<0 && !Life.Economy.Spend(-Cash)))
        return {false,TEXT("余额不足或已达到上限")};
    if (Cash>0) State.Economy.Cash+=Cash;
    if (Loan && Accept) State.Assets["r4.loan"]=1;
    if (Repay)
    {
        State.Assets.erase("r4.loan");
        HeartEvent(Id,1);
    }
    if (Id==FName(TEXT("man")) && Step==1 && State.Assets.count("quay.rain")) HeartEvent(Id,0);
    if (Id==FName(TEXT("hang")))
    {
        if (Step==2 && State.Meta.Hour>=CastRules().Story.CoastStart) HeartEvent(Id,0);
        if (Step==3) HeartEvent(Id,1);
        if (Step==5 && State.Meta.Hour==FCalendar::LastHour) HeartEvent(Id,2);
    }
    if (Id==FName(TEXT("tang")) && Step==2) HeartEvent(Id,1);
    if (Id==FName(TEXT("tang")) && Step==5) HeartEvent(Id,2);
    if (Shop) State.Assets["r4.zhou.choice"]=Accept?1:2;
    if (Event.Skill) Life.Economy.SetSkill(State.Economy.Skill+Event.Skill);
    State.Economy.Tools=std::min(CastRules().Story.ToolCap,State.Economy.Tools+Event.Tools);
    if (Event.Rep) State.Progress.Reputation[0]=std::min(FDataTable::Get().Rules().ReputationCap,State.Progress.Reputation[0]+Event.Rep);
    Life.Vitals.Adjust(EStatKind::Stamina,Event.Energy);
    Life.Vitals.Adjust(EStatKind::Hunger,Event.Food);
    Life.Vitals.Adjust(EStatKind::Focus,Event.Focus);
    Life.Vitals.Adjust(EStatKind::Mood,Event.Mood);
    if (Event.Cure) State.Progress.SickDays=State.Progress.TiredDays=0;
    const int32 Friend=Event.Friend+int32(Loan && Accept);
    Befriend(Id,Friend);
    B->Stage=Step;
    B->Last=State.Meta.Day;
    Persist(*B);
    if (Event.Respect) Change(Id,0,Event.Respect);
    if (Event.Close) Change(Id,1,Event.Close);
    if (Event.Debt) Change(Id,2,Event.Debt);
    Life.Events.Publish(EGameEvent::StoryFlagSet,{Id,Step,State.Meta.Day,State.Meta.Hour});
    if (Id==FName(TEXT("angler")) && Step==5) return {true,TEXT("得到旧竿  ·  雨天到东翼用活虾钓江团")};
    return {true,Event.Scene+TEXT("  ·  ")+Event.Summary};
}

bool FRelationSystem::HeartEvent(FName Id,int32 Index)
{
    const auto& R=CastRules();
    const auto* Love=R.Romance.Find(Id);
    auto* B=Bonds.Find(Id);
    if (!B || !Love || !Romantic(Id) || !Love->Events.IsValidIndex(Index) || B->Score()<R.Trust) return false;
    const auto Key=Prefix(Id)+"hearts";
    if (ReadField(State,Key)&(1<<Index)) return false;
    State.Assets[Key]|=1<<Index;
    B->Heart=std::min(B->Score()-R.HeartGap,B->Heart+Love->Events[Index].Gain);
    Persist(*B);
    return true;
}

FItemResult FRelationSystem::Date(FName Id)
{
    auto* B=Bonds.Find(Id);
    const auto& R=CastRules();
    const auto& C=R.Story;
    if (!B || !Romantic(Id) || B->Score()<R.Trust || B->Heart<C.HeartStart)
        return {false,TEXT("公园约会需要好感 60、恋心 20")};
    if (State.Assets.count("quay.rain") || ReadField(State,"r4.dates")>=C.WeeklyDates)
        return {false,TEXT("请选晴天，每周最多两次")};
    const int32 Next=std::min(B->Score()-R.HeartGap,B->Heart+C.DateGain);
    if (Next==B->Heart) return {false,TEXT("先提高好感，再约会")};
    for (const auto& P:R.People)
        if (P.Id!=Id && Next>=C.Lover && Get(P.Id)->Heart>=C.Lover)
            return {false,TEXT("已有恋人")};
    if (State.Vitals.Energy<C.DateEnergy || State.Vitals.Focus.Get(0)<C.DateFocus || !Life.AdvanceHalfHours(C.DateTime))
        return {false,TEXT("约会需要三小时、体力 10、精力 5")};
    ++State.Assets["r4.dates"];
    B->Heart=Next;
    B->Last=State.Meta.Day;
    Persist(*B);
    Life.Vitals.Adjust(EStatKind::Stamina,-C.DateEnergy);
    Life.Vitals.Adjust(EStatKind::Focus,-C.DateFocus);
    Life.Vitals.Adjust(EStatKind::Mood,C.DateMood);
    return {true,TEXT("一起沿江散步  ·  下次再来看看晚霞吧。")};
}

FItemResult FRelationSystem::Propose(FName Id)
{
    const auto* B=Get(Id);
    if (!B || !Romantic(Id) || B->Heart<CastRules().Story.Engage || !Life.Story.OwnsHome() || State.Assets.count("r4.engaged"))
        return {false,TEXT("需购房、恋心 90，且尚未订婚")};
    State.Assets["r4.engaged"]=1;
    State.Assets[Prefix(Id)+"partner"]=1;
    Life.Story.Notify();
    return {true,TEXT("订婚了  ·  要不要一起留在江岸？")};
}
}
