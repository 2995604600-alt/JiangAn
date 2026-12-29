#include "ActivitySystem.h"
#include "LifeSession.h"
#include "../Core/DataTable.h"
#include <algorithm>

namespace JiangAn
{
namespace
{
using LineId=EActivity;
int32 SavedValue(const FSaveGame& S,const std::string& Key)
{
    const auto I=S.Assets.find(Key);
    return I==S.Assets.end()?0:I->second;
}
std::string GardenKey(int32 Room,int32 Slot)
{
    return "r4.plot."+std::to_string(Room)+"."+std::to_string(Slot)+".";
}
FPlot ReadPlot(const FSaveGame& S,const std::string& K)
{
    return {SavedValue(S,K+"seed"),SavedValue(S,K+"growth"),SavedValue(S,K+"dry"),SavedValue(S,K+"water")!=0};
}
void ClearPlot(FSaveGame& S,const std::string& K)
{
    for (auto Field:{"seed","growth","dry","water"}) S.Assets.erase(K+Field);
}
FItemResult Blocked(const FString& Why) { return {false,Why}; }
}

const FGameplayRow& FActivitySystem::Line(EActivity Type)
{
    static const TCHAR* Ids[]={TEXT("G-COOK"),TEXT("G-FARM"),TEXT("G-FISH"),TEXT("G-GATHER"),TEXT("G-FIX")};
    return *FDataTable::Get().FindGameplay(Ids[static_cast<int32>(Type)]);
}

int32 FActivitySystem::Plots(int32 Room)
{
    if (Room!=28 && Room!=29) return 0;
    return FDataTable::Get().FindInterior(Room==28?TEXT("room28"):TEXT("room29"))->Garden;
}

FPlot FActivitySystem::Plot(int32 Room,int32 Slot) const
{
    return ReadPlot(State,GardenKey(Room,Slot));
}

bool FActivitySystem::Valid(const FSaveGame& S)
{
    const auto& G=Line(LineId::Farm);
    const auto& F=Line(LineId::Fish).Fishery;
    const auto Ticket=SavedValue(S,"r4.pier.ticket");
    const auto First=SavedValue(S,"r4.pier.first");
    if (First<0 || First>Ticket || (First && !S.Assets.count("r4.pier.catch"))) return false;
    if (Ticket<0 || Ticket>S.Meta.Day || SavedValue(S,"r4.pier.rented")>1 ||
        SavedValue(S,"r4.pier.bait")>F.Uses || SavedValue(S,"r4.fishing.seed")>=2147483647) return false;
    int32 Fields=0;
    for (const auto& Entry:S.Assets)
        if (Entry.first.rfind("r4.plot.",0)==0) ++Fields;
    for (int32 R:{28,29})
        for (int32 I=1;I<=Plots(R);++I)
        {
            const auto K=GardenKey(R,I);
            const auto P=ReadPlot(S,K);
            if (!P.Seed) continue;
            if (P.Seed<1 || P.Seed>G.Actions.Num() || P.Growth<0 || P.Growth>G.Actions[P.Seed-1].Days ||
                P.Dry<0 || P.Dry>=G.WiltDays || SavedValue(S,K+"water")!=int32(P.Watered)) return false;
            Fields-=1+(P.Growth>0)+(P.Dry>0)+P.Watered;
        }
    return Fields==0;
}

void FActivitySystem::OnDay()
{
    const auto& G=Line(LineId::Farm);
    std::vector<std::string> Growing;
    for (int32 R:{28,29})
        for (int32 I=1;I<=Plots(R);++I)
        {
            const auto K=GardenKey(R,I);
            const auto P=ReadPlot(State,K);
            if (P.Seed<=0 || P.Seed>G.Actions.Num()) continue;
            State.Assets.erase(K+"water");
            if (P.Growth>=G.Actions[P.Seed-1].Days) continue;
            if (P.Watered || State.Assets.count("quay.rain"))
            {
                State.Assets[K+"growth"]=P.Growth+1;
                State.Assets.erase(K+"dry");
            }
            else if (P.Dry+1>=G.WiltDays) { ClearPlot(State,K); continue; }
            else State.Assets[K+"dry"]=P.Dry+1;
            Growing.push_back(K);
        }
    if (State.Assets.erase("quay.typhoon") && !Growing.empty())
        ClearPlot(State,Growing[(State.Meta.Day*7919u)%Growing.size()]);
}

int32 FActivitySystem::FishCount() const
{
    int32 Total=0;
    for (int32 Id=21;Id<=24;++Id) Total+=int32(State.Assets.count("r4.fish."+std::to_string(Id)));
    return Total;
}

int32 FActivitySystem::Income(const FActivityOption& A) const
{
    const auto* Tool=Life.Items.Find(TCHAR_TO_UTF8(*A.Tool));
    const int32 Amount=Tool?Life.Items.ToolIncome(Tool->Row->UseWhen,A.Base):0;
    return SavedValue(State,"r4.branch")==2?(Amount*FDataTable::Get().Contacts().Story.KeepPercent+50)/100:Amount;
}

FString FActivitySystem::Effects(const FActivityOption& A)
{
    FString Text=A.Cure?TEXT("解除生病和疲劳  "):TEXT("");
    if (A.Food) Text+=FString::Printf(TEXT("饱腹 +%d  "),A.Food);
    if (A.Energy) Text+=FString::Printf(TEXT("体力 +%d  "),A.Energy);
    if (A.Focus) Text+=FString::Printf(TEXT("精力 +%d  "),A.Focus);
    if (A.Mood) Text+=FString::Printf(TEXT("心情 +%d"),A.Mood);
    return Text;
}

FItemResult FActivitySystem::Consume(const std::string& Key)
{
    for (auto Type:{LineId::Cook,LineId::Gather})
        for (const auto& A:Line(Type).Actions)
        {
            if (!A.Inputs.Num() || Key!=TCHAR_TO_UTF8(*A.Output)) continue;
            if (!Life.Items.Discard(Key).Ok) break;
            Life.Vitals.Adjust(EStatKind::Hunger,A.Food);
            Life.Vitals.Adjust(EStatKind::Stamina,A.Energy);
            Life.Vitals.Adjust(EStatKind::Focus,A.Focus);
            Life.Vitals.Adjust(EStatKind::Mood,A.Mood);
            if (A.Cure) State.Progress.SickDays=State.Progress.TiredDays=0;
            return {true,A.Name+TEXT("  ·  ")+Effects(A)};
        }
    return Blocked(TEXT("没有这件成品"));
}

FItemResult FActivitySystem::Perform(EActivity Type,int32 Pick,int32 Room,int32 Slot)
{
    if (Type<LineId::Cook || Type>LineId::Fix) return Blocked(TEXT("没有这项活动"));
    const auto& G=Line(Type);
    if (Type==LineId::Fish) return CastLine(Pick,false,0);
    const bool Farm=Type==LineId::Farm, Fix=Type==LineId::Fix;
    const auto P=Plot(Room,Slot);
    if (Farm && P.Seed) Pick=P.Seed-1;
    if (!G.Actions.IsValidIndex(Pick)) return Blocked(TEXT("请选择一项"));
    const auto& A=G.Actions[Pick];
    const bool Brew=Type==LineId::Gather && A.Inputs.Num();
    const bool Rain=State.Assets.count("quay.rain")!=0;
    if (Type==LineId::Cook && (!Life.Assets.CanEnter(Room) || (Room && !Life.Home.Kitchen(Room))))
        return Blocked(TEXT("需要旅社长租，或在精装住宅摆好厨房"));
    if (Farm && (Slot<1 || Slot>Plots(Room) || !Life.Assets.CanEnter(Room)))
        return Blocked(TEXT("需要可进入的小院或阁楼露台"));
    if (!Brew && !G.Permit.IsEmpty() && !Life.Items.HasPermit(TCHAR_TO_UTF8(*G.Permit)))
        return Blocked(G.Unlock+TEXT(" 元  ·  请先办证"));
    if (Type==LineId::Gather && !Brew && Rain) return Blocked(TEXT("雨天步道封闭，可以制药"));
    if (Fix && State.Economy.Skill<G.Skill) return Blocked(TEXT("需要手艺达到 3"));
    const auto& Rules=FDataTable::Get().Rules();
    if (Fix && (State.Vitals.Energy<Rules.PhysicalThreshold || State.Vitals.Food<Rules.HungerThreshold || State.Progress.SickDays))
        return Blocked(TEXT("体力或饱腹不足，生病时请先休息"));
    if (Fix && State.Progress.SettledDay==State.Meta.Day) return Blocked(TEXT("今日已结算，明天再来"));
    const bool Harvest=Farm && P.Seed && P.Growth>=A.Days;
    if (Farm && P.Seed && !Harvest && (Rain || P.Watered)) return Blocked(TEXT("今天已浇过水"));
    const int32 Time=Brew?G.BrewHalfHours:G.HalfHours;
    if (Time>(FCalendar::LastHour-State.Meta.Hour)*2-State.Progress.HalfHour)
        return Blocked(TEXT("今天剩余时间不足"));
    if (State.Vitals.Energy<G.Stamina) return Blocked(TEXT("体力不足，请先休息"));
    const int32 Fee=(Farm && P.Seed?0:A.Fee)+(A.Purchase.IsEmpty()?0:
        FDataTable::Get().FindItem(FName(*A.Purchase))->Price);
    if (State.Economy.Cash<Fee) return Blocked(TEXT("现金不足"));

    // 在副本上先扣材料再检查剩余格数。多份收成不能只装一半。
    FLifeSession Trial(State);
    for (const auto& Input:A.Inputs)
    {
        const std::string Key=TCHAR_TO_UTF8(*Input);
        if (!Trial.Items.Discard(Key).Ok) return Blocked(TEXT("缺少材料  ·  ")+Life.Items.Find(Key)->Name);
    }
    const std::string Output=TCHAR_TO_UTF8(*A.Output);
    const int32 Qty=Farm?(Harvest?A.Quantity+int32(State.Assets.count("r3.read.C14.2")):0):(Fix?0:1);
    for (int32 I=0;I<Qty;++I)
    {
        auto Result=Trial.Items.Take(Output);
        if (!Result.Ok) return Result;
    }
    FString Note;
    if (Fix)
    {
        FWorkDay Work;
        const int32 Quote=Income(A);
        Work.AssetIncome=State.Vitals.Mood<Rules.LowMoodThreshold?
            static_cast<int32>(Quote*Rules.LowMoodCommission+0.5):Quote;
        Work.Hours=Time/2;
        const int32 Before=State.Economy.Cash;
        if (!Life.Economy.Settle(Work)) return Blocked(TEXT("今日无法结算，请检查摊位维护费"));
        Life.Story.Work(TEXT("repair"));
        Life.Story.Discover(TEXT("M20"));
        Note=FString::Printf(TEXT("%s完工  ·  日结净额 %d 元"),*A.Name,State.Economy.Cash-Before);
    }
    else
    {
        if (Fee && !Life.Economy.Spend(Fee)) return Blocked(TEXT("付款失败"));
        State.Inventory=Trial.Snapshot().Inventory;
        if (Qty) Note=FString::Printf(TEXT("%s × %d  ·  已放入背包"),*Life.Items.Find(Output)->Name,Qty);
    }
    if (Farm)
    {
        const auto K=GardenKey(Room,Slot);
        if (Harvest) ClearPlot(State,K);
        else
        {
            State.Assets[K+"seed"]=Pick+1;
            State.Assets[K+"water"]=1;
            Note=A.Name+(P.Seed?TEXT("  ·  已浇水"):TEXT("  ·  已播种并浇水"));
        }
    }
    if (Type==LineId::Gather && !Brew)
    {
        auto& Gathered=State.Assets["r4.gather"];
        const auto Goal=FDataTable::Get().Contacts().Story.GatherGoal;
        if (Gathered<Goal && ++Gathered==Goal) Note+=TEXT("  ·  发现野茶园");
    }
    if (Type==LineId::Cook) Life.Story.Work(TEXT("cook"));
    if (Farm || Type==LineId::Gather) Life.Story.Work(TEXT("produce"));
    if (Qty) Life.Story.Discover(Life.Items.Find(Output)->Row->Id);
    Life.Vitals.Adjust(EStatKind::Stamina,-G.Stamina);
    Life.AdvanceHalfHours(Time);
    return {true,Note};
}
}
