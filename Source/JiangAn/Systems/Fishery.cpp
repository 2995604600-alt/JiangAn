#include "ActivitySystem.h"
#include "LifeSession.h"
#include "../Core/DataTable.h"

namespace JiangAn
{
namespace
{
constexpr const char* DayPass="r4.pier.ticket";
constexpr const char* Rental="r4.pier.rented";
constexpr const char* Bait="r4.pier.bait";
constexpr const char* SeedKey="r4.fishing.seed";

int32 ValueOf(const FSaveGame& S,const char* Key)
{
    const auto I=S.Assets.find(Key);
    return I==S.Assets.end()?0:I->second;
}
FItemResult NoCast(const TCHAR* Why) { return {false,Why}; }
}

void FActivitySystem::SeedFishing(int32 Seed)
{
    if (Seed>0 && Seed<2147483647 && !State.Assets.count(SeedKey)) State.Assets[SeedKey]=Seed;
}

FPierStatus FActivitySystem::PierStatus() const
{
    const auto& R=Line(EActivity::Fish).Fishery;
    const auto* Owner=Life.Relations.Get(TEXT("angler"));
    // The fifth scene is the durable rod award, including saves from before the pier existed.
    return {ValueOf(State,DayPass)==State.Meta.Day,ValueOf(State,Rental)>0,Owner && Owner->Stage>=5,
            ValueOf(State,Bait),R.Chance+(State.Assets.count("r3.read.C14.3")?R.BookBonus:0)};
}

FItemResult FActivitySystem::Trade(EPierDeal Deal,int32 Id)
{
    const auto& R=Line(EActivity::Fish).Fishery;
    const auto P=PierStatus();
    auto& Cash=State.Economy.Cash;
    if (Deal==EPierDeal::Rod && P.Rented)
    {
        if (Cash>1000000000-R.Deposit) return NoCast(TEXT("现金将超上限"));
        State.Assets.erase(Rental);
        Cash+=R.Deposit;
        return {true,FString::Printf(TEXT("已还竿  ·  退押金 %d 元"),R.Deposit)};
    }
    if (Deal==EPierDeal::Sell)
    {
        if (Id<21 || Id>25 || !R.Buyback[Id-21]) return NoCast(TEXT("亭里不收这种鱼"));
        const auto Price=R.Buyback[Id-21];
        if (Cash>1000000000-Price) return NoCast(TEXT("现金将超上限"));
        const auto& Key=FHomeSystem::Exhibit(Id)->Key;
        if (!Life.Items.Discard(Key).Ok) return NoCast(TEXT("背包里没有这条鱼"));
        Cash+=Price;
        return {true,Life.Items.Find(Key)->Name+FString::Printf(TEXT("  ·  收款 %d 元"),Price)};
    }
    if (Deal==EPierDeal::Ticket)
    {
        if (P.Ticket) return NoCast(TEXT("已有今日日票"));
        if (!Life.Economy.Spend(R.Ticket)) return NoCast(TEXT("买票余额不足"));
        State.Assets[DayPass]=State.Meta.Day;
        return {true,TEXT("日票已生效  ·  当天可重复进场")};
    }
    if (!P.Ticket) return NoCast(TEXT("请先买今日日票"));
    if (Deal==EPierDeal::Rod)
    {
        if (P.OldRod) return NoCast(TEXT("已有旧竿，无需租用"));
        if (!Life.Economy.Spend(R.Rental+R.Deposit)) return NoCast(TEXT("租竿余额不足"));
        State.Assets[Rental]=1;
        return {true,TEXT("租竿已领取  ·  还竿退押金")};
    }
    if (Deal!=EPierDeal::Bait || P.Bait) return NoCast(TEXT("请先用完手中的普通饵"));
    if (!Life.Economy.Spend(R.Pack)) return NoCast(TEXT("买饵余额不足"));
    State.Assets[Bait]=R.Uses;
    return {true,FString::Printf(TEXT("普通饵可用 %d 次"),R.Uses)};
}

FItemResult FActivitySystem::Reel(bool Shrimp,int32 Pointer)
{
    if (Pointer<0 || Pointer>=100) return NoCast(TEXT("起竿时机无效"));
    return CastLine(Shrimp?3:0,true,Pointer);
}

FItemResult FActivitySystem::CastLine(int32 Pick,bool East,int32 Pointer)
{
    const auto& G=Line(EActivity::Fish);
    if (!G.Actions.IsValidIndex(Pick)) return NoCast(TEXT("请选择鱼饵"));
    const auto& A=G.Actions[Pick];
    const auto P=PierStatus();
    const bool Shrimp=Pick==3, Wet=State.Assets.count("quay.rain")!=0;
    const int32 Hour=State.Meta.Hour;
    const auto& Time=FDataTable::Get().Contacts().Story;
    const bool Night=Hour>=Time.NightStart;
    const int32 Price=East && !Shrimp?0:A.Fee;
    if (!Life.Items.HasPermit(TCHAR_TO_UTF8(*G.Permit))) return NoCast(TEXT("请在滨江公园办理钓鱼证"));
    if (G.HalfHours>(FCalendar::LastHour-Hour)*2-State.Progress.HalfHour) return NoCast(TEXT("今天剩余时间不足"));
    if (East && !P.Ticket) return NoCast(TEXT("今天还没买日票"));
    if (East && !P.Rented && !P.OldRod) return NoCast(TEXT("请先到渔具亭租竿"));
    if (East && !Shrimp && !P.Bait) return NoCast(TEXT("普通饵已用完"));
    if (East && Shrimp && !Night && !Wet) return NoCast(TEXT("东翼活虾适合雨天或夜间"));
    if (State.Economy.Cash<Price) return NoCast(TEXT("买饵余额不足"));

    // Draw on a local copy. A failed precondition or a full bag never advances the stream.
    int32 Seed=ValueOf(State,SeedKey);
    if (!Seed) Seed=State.Meta.Day*100+Hour;
    auto Roll=[&](int32 Range) {
        Seed=int32((int64(Seed)*48271)%2147483647);
        return int32(int64(Seed)*Range/2147483647);
    };
    const int32 Start=(100-P.Chance)/2;
    const bool Hit=East?(Pointer>=Start && Pointer<Start+P.Chance):Roll(100)<P.Chance;
    int32 Id=0;
    if (!East) Id=A.CatchIds[Roll(A.CatchIds.Num())];
    else if (Shrimp) Id=Wet && P.OldRod && Roll(100)<G.Fishery.RareChance?25:24;
    else
    {
        int32 Options[4]={21,23,0,0};
        int32 N=2;
        if (Hour<Time.EarlyEnd || (Hour>=Time.EveningStart && Hour<Time.EveningEnd)) Options[N++]=22;
        if (Night || Wet) Options[N++]=24;
        Id=Options[Roll(N)];
    }
    const auto& Key=FHomeSystem::Exhibit(Id)->Key;
    FString Note=TEXT("空竿  ·  这次没钓到鱼");
    if (Hit)
    {
        const auto Result=Life.Items.Take(Key);
        if (!Result.Ok) return Result;
        if (State.Assets.emplace("r4.fish."+std::to_string(Id),1).second && Life.Story.AlbumCount()==Time.AlbumSize) Life.Story.Notify();
        if (East) { State.Assets["r4.pier.catch"]=1; Life.Story.EastCatch(); }
        if (Id==24 && Night) State.Assets[East?"r4.pier.night":"r4.night.catfish"]=1;
        Note=Life.Items.Find(Key)->Name+TEXT(" × 1  ·  已放入背包");
        if (East && ValueOf(State,"r4.pier.first")!=State.Meta.Day)
        {
            // The first catch consumes the opportunity even when other interactions used the cap.
            State.Assets["r4.pier.first"]=State.Meta.Day;
            const int32 Gain=Life.Relations.Change(TEXT("angler"),0,G.Fishery.Respect);
            if (Gain) Note+=FString::Printf(TEXT("  ·  敬重 +%d"),Gain);
        }
    }
    if (Price) Life.Economy.Spend(Price);
    if (East && !Shrimp && --State.Assets[Bait]==0) State.Assets.erase(Bait);
    State.Assets[SeedKey]=Seed;
    Life.Vitals.Adjust(EStatKind::Mood,A.Mood);
    Life.AdvanceHalfHours(G.HalfHours);
    return {true,Note};
}
}
