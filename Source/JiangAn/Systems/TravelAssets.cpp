#include "LifeSession.h"
#include "../Core/DataTable.h"
#include <algorithm>

namespace JiangAn
{
namespace
{
constexpr const char* Garage="r3.car.";
constexpr const char* Companion="r3.pet.";
constexpr int32 MaxCash=1000000000;
const FGameRules& Rules() { return FDataTable::Get().Rules(); }
int32 Field(const FSaveGame& S,const std::string& Key)
{
    const auto It=S.Assets.find(Key);
    return It==S.Assets.end()?0:It->second;
}
void Set(FSaveGame& S,const std::string& Key,int32 Value)
{
    if (Value>0) S.Assets[Key]=Value;
    else S.Assets.erase(Key);
}
void Clear(FSaveGame& S,const std::string& Prefix)
{
    auto It=S.Assets.lower_bound(Prefix);
    while (It!=S.Assets.end() && It->first.rfind(Prefix,0)==0) It=S.Assets.erase(It);
}
FItemResult Refuse(const FString& Why) { return {false,Why}; }
FItemResult Success(const FString& Note) { return {true,Note}; }
void Reputation(FSaveGame& S,int32 Gain)
{
    auto& P=S.Progress;
    P.Reputation[0]=std::min(FDataTable::Get().Rules().ReputationCap,P.Reputation[0]+Gain);
    P.LastContact[0]=S.Meta.Day;
}
}

const FCarRow* FAssetSystem::Model(int32 Id)
{
    static const FName Keys[]={TEXT("CAR-L1"),TEXT("CAR-L2"),TEXT("CAR-L3"),
        TEXT("CAR-M1"),TEXT("CAR-M2"),TEXT("CAR-M3"),TEXT("CAR-H1"),TEXT("CAR-H2"),TEXT("CAR-H3")};
    return Id>=1 && Id<=9?FDataTable::Get().FindCar(Keys[Id-1]):nullptr;
}

const FPetRow* FAssetSystem::Breed(int32 Id)
{
    static const FName Keys[]={TEXT("PET-D1"),TEXT("PET-D2"),TEXT("PET-D3"),TEXT("PET-D4"),TEXT("PET-D5"),TEXT("PET-D6"),
        TEXT("PET-C1"),TEXT("PET-C2"),TEXT("PET-C3"),TEXT("PET-C4"),TEXT("PET-C5"),TEXT("PET-C6")};
    return Id>=1 && Id<=12?FDataTable::Get().FindPet(Keys[Id-1]):nullptr;
}

int32 FCarState::Capacity() const { return Row?Rules().BaseCargo+Row->CargoBonus:0; }

FCarState FAssetSystem::Car() const
{
    FCarState C;
    C.Id=Field(State,"r3.car.id");
    C.Row=Model(C.Id);
    if (C.Row)
    {
        C.Distance=Field(State,"r3.car.cm")-1;
        C.Lane=Field(State,"r3.car.lane")-LaneLimit-1;
        C.Heading=Field(State,"r3.car.back")?-1:1;
        C.Fees=Field(State,"r3.car.due");
        C.RepairDay=Field(State,"r3.car.repair");
        C.Cargo=Field(State,"r3.car.cargo");
    }
    return C;
}

FPetState FAssetSystem::Pet() const
{
    FPetState P;
    P.Id=Field(State,"r3.pet.id");
    P.Row=Breed(P.Id);
    if (P.Row)
    {
        P.Trust=Field(State,"r3.pet.trust");
        P.Food=Field(State,"r3.pet.food");
        P.Mood=Field(State,"r3.pet.mood");
        P.Missed=Field(State,"r3.pet.missed");
        P.Pats=Field(State,"r3.pet.pats");
        P.Fed=Field(State,"r3.pet.fed")!=0;
        P.Played=Field(State,"r3.pet.play")!=0;
        P.Following=Field(State,"r3.pet.follow")!=0;
    }
    return P;
}

bool FAssetSystem::Met(int32 Id) const
{
    return Breed(Id) && Field(State,"r3.met."+std::to_string(Id));
}

bool FAssetSystem::Park(int32 Distance,int32 Lane,int32 Heading)
{
    if (!Car().Ready(State.Meta.Day) || Distance<0 || Distance>RoadLength ||
        Lane < -LaneLimit || Lane>LaneLimit || (Heading!=1 && Heading!=-1)) return false;
    Set(State,"r3.car.cm",Distance+1);
    Set(State,"r3.car.lane",Lane+LaneLimit+1);
    Set(State,"r3.car.back",Heading<0);
    return true;
}

FItemResult FAssetSystem::BuyCar(int32 Id)
{
    const auto* Row=Model(Id);
    if (!Row || State.Meta.Hour>=23) return Refuse(TEXT("车行已打烊"));
    if (Car().Row) return Refuse(TEXT("请先处理当前车辆"));
    if (!Life.Economy.Spend(Row->Price)) return Refuse(TEXT("钱不够，未付款"));
    Set(State,"r3.car.id",Id);
    Park(0,0,1);
    if (!Life.Items.Count("V04")) Life.Items.Take("V04");
    if (Id==6 || Id==7) Reputation(State,Id==6?1:2);
    return Success(Row->Name+TEXT("已停在北桥头，钥匙已放入凭证栏"));
}

FItemResult FAssetSystem::SellCar()
{
    const auto C=Car();
    if (!C.Row || C.Cargo) return Refuse(TEXT("请先卸货或完成送货"));
    const int32 Net=C.Row->Price/2-C.Fees;
    if (State.Economy.Cash>MaxCash-Net || (Net<0 && !Life.Economy.Spend(-Net)))
        return Refuse(TEXT("无法结清费用，保留车辆"));
    if (Net>0) State.Economy.Cash+=Net;
    Clear(State,Garage);
    State.Inventory.erase("r3.bag.V04");
    return Success(FString::Printf(TEXT("已售出  ·  扣除欠费后结算 %d 元"),Net));
}

FItemResult FAssetSystem::PayFees()
{
    const auto Due=Car().Fees;
    if (!Due || !Life.Economy.Spend(Due)) return Refuse(TEXT("余额不足或没有欠费"));
    State.Assets.erase("r3.car.due");
    return Success(TEXT("车辆费用已结清"));
}

bool FAssetSystem::Crash()
{
    if (!Car().Ready(State.Meta.Day)) return false;
    Set(State,"r3.car.repair",State.Meta.Day);
    if (!Life.Economy.Spend(Rules().CarRepair)) Set(State,"r3.car.due",Rules().CarRepair);
    return true;
}

FItemResult FAssetSystem::LoadCargo(int32 Count)
{
    const auto C=Car();
    if (!C.Ready(State.Meta.Day) || C.Distance>ParkingRadius) return Refuse(TEXT("请将可用车辆停到北桥头"));
    if (Count<0 || Count>C.Capacity()) return Refuse(FString::Printf(TEXT("超载  ·  本车最多 %d 箱"),C.Capacity()));
    if (Count && State.Progress.SettledDay==State.Meta.Day) return Refuse(TEXT("当天已经结过工钱"));
    Set(State,"r3.car.cargo",Count);
    return Success(Count?FString::Printf(TEXT("已装 %d 箱  ·  开往南桥头交货"),Count):TEXT("已退回货物"));
}

int32 FAssetSystem::DeliveryTime(int32 HalfHours) const
{
    return Pet().Id==5?std::max(1,(HalfHours*9+5)/10):HalfHours;
}

FItemResult FAssetSystem::Deliver()
{
    const auto C=Car();
    if (!C.Ready(State.Meta.Day) || C.Distance<RoadLength-ParkingRadius || !C.Cargo)
        return Refuse(TEXT("请先载货抵达南桥头"));
    const auto Duration=DeliveryTime(Rules().DeliveryHalfHours);
    if ((23-State.Meta.Hour)*2-State.Progress.HalfHour<Duration) return Refuse(TEXT("今天剩余时间不足，货物保留"));
    FWorkDay Work;
    Work.Bank=EBank::East;
    Work.Hours=(Duration+1)/2;
    Work.Commission=ECommission::Physical;
    Work.AssetIncome=std::max(0,C.Cargo-Rules().BaseCargo)*Rules().ExtraBoxPay;
    const int32 Before=State.Economy.Cash;
    if (!Life.Economy.Settle(Work)) return Refuse(TEXT("状态不足或已经结算，保留货物"));
    State.Assets.erase("r3.car.cargo");
    Life.AdvanceHalfHours(Duration);
    Life.Vitals.Adjust(EStatKind::Stamina,-Life.Items.CarryCost(16));
    Life.Vitals.Adjust(EStatKind::Focus,-8);
    Life.Vitals.Adjust(EStatKind::Mood,-2);
    Life.Vitals.Adjust(EStatKind::Hunger,-12);
    return Success(FString::Printf(TEXT("交付 %d 箱  ·  到手 %d 元"),C.Cargo,State.Economy.Cash-Before));
}

int32 FPetState::FeedPrice() const { return Row?Row->FoodPerDay+(Id==8?Rules().OrangeExtra:0):0; }
int32 FPetState::DailyMood() const
{
    if (!Row) return 0;
    const auto& R=Rules();
    const auto Bonus=Trust<R.PetTrustMid?R.PetMoodLow:Trust<R.PetTrustHigh?R.PetMoodMid:R.PetMoodHigh;
    return Row->MoodBonus+Bonus+(Id==8?R.OrangeExtra:0);
}

bool FPetState::Outside(int32 Hour,bool Rain,bool Indoor,bool Driving) const
{
    return Row && Following && Mood>0 && Hour<23 && !Rain && !Indoor && !Driving;
}

double FAssetSystem::Pace(bool Driving,bool Ramp,bool Rain,bool Indoor) const
{
    if (Driving)
    {
        const auto C=Car();
        return !Indoor && C.Ready(State.Meta.Day)?(1.+C.Row->SpeedBonus)*(Ramp?.5:1.):0.;
    }
    const auto P=Pet();
    return Life.Items.WalkSpeed()*(P.Outside(State.Meta.Hour,Rain,Indoor,false)?(P.Id==2?.93:.95):1.);
}

FItemResult FAssetSystem::BuyPet(int32 Id)
{
    const auto* Row=Breed(Id);
    if (!Row || State.Meta.Hour>=23) return Refuse(TEXT("宠物店已打烊"));
    if (Pet().Row) return Refuse(TEXT("请先安顿当前伙伴"));
    if (!Life.Economy.Spend(Row->Price)) return Refuse(TEXT("钱不够，未付款"));
    Set(State,"r3.pet.id",Id);
    Set(State,"r3.met."+std::to_string(Id),1);
    Set(State,"r3.pet.food",70);
    Set(State,"r3.pet.mood",70);
    Set(State,"r3.pet.follow",1);
    return Success(Row->Name+TEXT("跟你回家啦，记得每天喂食"));
}

FItemResult FAssetSystem::Rehome()
{
    const auto P=Pet();
    if (!P.Row || State.Economy.Cash>MaxCash-P.Row->Price/2) return Refuse(TEXT("暂时无法办理送养"));
    State.Economy.Cash+=P.Row->Price/2;
    Clear(State,Companion);
    return Success(FString::Printf(TEXT("已交给方嫂照料  ·  返还 %d 元"),P.Row->Price/2));
}

FItemResult FAssetSystem::Care(EPetCare Action)
{
    const auto P=Pet();
    if (!P.Row) return Refuse(TEXT("没有宠物"));
    switch (Action)
    {
    case EPetCare::Pat:
        if (P.Pats>=Rules().PetPats || P.Trust>=100) return Refuse(TEXT("今天已经摸够啦"));
        Set(State,"r3.pet.trust",std::min(100,P.Trust+Rules().PetPatTrust));
        Set(State,"r3.pet.pats",P.Pats+1);
        return Success(TEXT("轻轻摸头  ·  亲密度上升"));
    case EPetCare::Feed:
        if (P.Food>=100) return Refuse(TEXT("已经吃饱了"));
        if (!Life.Economy.Spend(P.FeedPrice())) return Refuse(TEXT("口粮钱不足"));
        Set(State,"r3.pet.food",std::min(100,P.Food+Rules().PetMeal));
        Set(State,"r3.pet.fed",1);
        Set(State,"r3.pet.missed",0);
        return Success(FString::Printf(TEXT("喂食成功  ·  口粮 %d 元"),P.FeedPrice()));
    case EPetCare::Play:
        if (P.Played || !Life.AdvanceHalfHours(1)) return Refuse(TEXT("每天可玩一次，需半小时"));
        Set(State,"r3.pet.mood",std::min(100,P.Mood+Rules().PetPlayMood));
        Set(State,"r3.pet.play",1);
        return Success(FString::Printf(TEXT("一起玩了半小时  ·  宠物心情 +%d"),Rules().PetPlayMood));
    case EPetCare::Follow:
        if (!P.Following && (!P.Mood || State.Meta.Hour>=23)) return Refuse(TEXT("心情太低或太晚，暂时不能出门"));
        Set(State,"r3.pet.follow",!P.Following);
        return Success(P.Following?TEXT("已让伙伴回住处等你"):TEXT("出门时跟随，进屋和乘车时等候"));
    }
    return Refuse(TEXT("无法互动"));
}

void FAssetSystem::TravelDay()
{
    const auto C=Car();
    if (C.Row)
    {
        const int32 Due=C.Fees+C.Row->MaintPerDay;
        if (Life.Economy.Spend(Due))
        {
            Bill.CarFee=Due;
            State.Assets.erase("r3.car.due");
            if (C.Id==4 || C.Id==9) Life.Vitals.Adjust(EStatKind::Mood,C.Id==4?2:5);
        }
        else Set(State,"r3.car.due",Due);
        State.Assets.erase("r3.car.repair");
    }
    const auto P=Pet();
    if (!P.Row) return;
    const int32 Days=P.Fed?0:P.Missed+1;
    if (Days>=Rules().PetLostDays)
    {
        Clear(State,Companion);
        Bill.LostPet=true;
        return;
    }
    const int32 Food=std::max(0,P.Food-Rules().PetMeal);
    Set(State,"r3.pet.missed",Days);
    Set(State,"r3.pet.food",Food);
    Set(State,"r3.pet.trust",P.Trust-(Food<Rules().PetHungerLimit?Rules().PetHungerLoss:0)-(Days==Rules().PetNeglectDays?Rules().PetTrustLoss:0));
    if (Days>=Rules().PetNeglectDays) Set(State,"r3.pet.mood",0);
    for (const auto* K:{"r3.pet.pats","r3.pet.play","r3.pet.fed"}) State.Assets.erase(K);
    const auto Morning=Pet();
    if (Morning.Mood==0) return;
    Bill.CompanionMood=Morning.DailyMood();
    Life.Vitals.Adjust(EStatKind::Mood,Bill.CompanionMood);
    if (P.Id==1)
    {
        // Same preview and reload must give the same amount.
        const int32 Amount=1+(uint32(State.Meta.Day)*2654435761u >> 16)%5;
        Bill.Found=std::min(Amount,MaxCash-State.Economy.Cash);
        State.Economy.Cash+=Bill.Found;
    }
    if (P.Id==4) Bill.Affinity=1;
    if (P.Id==6) Reputation(State,1);
}

bool FAssetSystem::ValidTravel(const FSaveGame& S)
{
    const int32 Id=Field(S,"r3.car.id"), PetId=Field(S,"r3.pet.id");
    const auto* C=Model(Id);
    if ((Id && !C) || (PetId && !Breed(PetId))) return false;
    if (C && (!Field(S,"r3.car.cm") || !Field(S,"r3.car.lane") || !S.Inventory.count("r3.bag.V04"))) return false;
    if (PetId && Field(S,"r3.met."+std::to_string(PetId))!=1) return false;
    if (Field(S,"r3.pet.fed") && Field(S,"r3.pet.missed")) return false;
    for (const auto& Pair:S.Assets)
    {
        const auto& Key=Pair.first;
        const auto V=Pair.second;
        if (Key.rfind(Garage,0)==0)
        {
            if (!C || V<=0) return false;
            if (Key=="r3.car.id") continue;
            if (Key=="r3.car.cm" && V<=RoadLength+1) continue;
            if (Key=="r3.car.lane" && V<=LaneLimit*2+1) continue;
            if (Key=="r3.car.repair" && V==S.Meta.Day) continue;
            if (Key=="r3.car.back" && V==1) continue;
            if (Key=="r3.car.due" && V<=S.Meta.Day*C->MaintPerDay+Rules().CarRepair) continue;
            if (Key=="r3.car.cargo" && V<=Rules().BaseCargo+C->CargoBonus) continue;
            return false;
        }
        if (Key.rfind(Companion,0)==0)
        {
            if (!PetId || V<=0) return false;
            if (Key=="r3.pet.id") continue;
            if ((Key=="r3.pet.food" || Key=="r3.pet.trust" || Key=="r3.pet.mood") && V<=100) continue;
            if (Key=="r3.pet.pats" && V<=Rules().PetPats) continue;
            if (Key=="r3.pet.missed" && V<Rules().PetLostDays) continue;
            if ((Key=="r3.pet.follow" || Key=="r3.pet.fed" || Key=="r3.pet.play") && V==1) continue;
            return false;
        }
        if (Key.rfind("r3.met.",0)==0)
        {
            bool Known=false;
            for (int32 N=1;N<=12;++N) if (Key=="r3.met."+std::to_string(N)) Known=true;
            if (!Known || V!=1) return false;
        }
    }
    return true;
}
}
