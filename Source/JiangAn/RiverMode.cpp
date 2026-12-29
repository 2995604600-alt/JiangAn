#include "RiverMode.h"
#include "TownStage.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Core/DataTable.h"
#include "QuayStops.h"
#include "UnrealClient.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "UObject/ConstructorHelpers.h"

using namespace Quay;
namespace
{
using JiangAn::EStatKind;
using JiangAn::FSaveSystem;
using JiangAn::FLifeSession;
constexpr double West = -294, East = 326, End = 1630;
bool NeedsLightShift(const JiangAn::FSaveGame& S)
{
    const auto& Rules=JiangAn::FDataTable::Get().Rules();
    return S.Vitals.Energy<Rules.PhysicalThreshold || S.Vitals.Food<Rules.HungerThreshold || S.Progress.SickDays>0;
}
bool ValidQuayState(const JiangAn::FSaveGame& State)
{
    auto Read=[&](const char* Key)
    {
        const auto It=State.Assets.find(Key);
        return It==State.Assets.end()?0:It->second;
    };
    if (!JiangAn::FItemSystem::Valid(State) || !JiangAn::FAssetSystem::Valid(State) || !JiangAn::FHomeSystem::Valid(State) ||
        !JiangAn::FActivitySystem::Valid(State) || !JiangAn::FRelationSystem::Valid(State) ||
        !JiangAn::FStorySystem::Valid(State)) return false;
    const int32 Area=Read("quay.room");
    const int Road=Read("quay.road"), Lane=Read("quay.lane"), Drive=Read("quay.drive");
    const int Wait=Read("quay.wait"), Side=Read("quay.side");
    if ((Wait || Side) && (!Drive || Wait<1 || Wait>JiangAn::FAssetSystem::RoadLength+1 || Side<1 || Side>477)) return false;
    if (Road || Lane || Drive)
    {
        if (Area || Road<1 || Road>JiangAn::FAssetSystem::RoadLength+1 || Lane<1 || Lane>477 || Drive>1 ||
            Read("quay.back")>1) return false;
        if (Drive)
        {
            FLifeSession Preview(State);
            const auto Car=Preview.Assets.Car();
            if (!Car.Ready(State.Meta.Day) || Car.Distance!=Road-1 || Car.Lane!=Lane-239 ||
                Car.Heading!=(Read("quay.back")?-1:1)) return false;
        }
    }
    else if (Read("quay.back")) return false;
    if (Area!=0)
    {
        if (Area!=10 && Area!=11)
        {
            if (!IsHome(Area)) return false;
            FLifeSession Preview(State);
            if (!Preview.Assets.CanEnter(UnitOf(Area))) return false;
        }
        const FVector Local(Read("quay.x")-2001,Read("quay.y")-2001,0);
        if (!Local.Equals(RoomFloor(Area==10?Gym:Area==11?Books:Area,Local))) return false;
    }
    return FMath::IsWithinInclusive(Read("quay.x")-2001,int32(West),int32(East)) &&
        FMath::Abs(Read("quay.y")-2001)<=End && FMath::IsWithinInclusive(Read("quay.chen"),1,101) &&
        FMath::IsWithinInclusive(Read("quay.chat")-1,0,State.Meta.Day);
}
int32 ShiftRate(int32 Day) { return Day % 2 ? 96 : 80; } // 原型 Life.cpp 的码头班价
int32 HalfTime(const JiangAn::FSaveGame& S) { return 2 * S.Meta.Hour + S.Progress.HalfHour; }
}

ARiverMode::ARiverMode()
{
    DefaultPawnClass = AQuayWalker::StaticClass();
    HUDClass = AQuayHUD::StaticClass();
    bStartPlayersAsSpectators = false;
}

AQuayWalker::AQuayWalker()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("WalkerRoot")));
    Body = CreateDefaultSubobject<USceneComponent>(TEXT("Walker"));
    Body->SetupAttachment(RootComponent);
    LeftLeg = CreateDefaultSubobject<USceneComponent>(TEXT("LeftHip"));
    RightLeg = CreateDefaultSubobject<USceneComponent>(TEXT("RightHip"));
    LeftLeg->SetupAttachment(Body);
    RightLeg->SetupAttachment(Body);
    LeftLeg->SetRelativeLocation(FVector(0,-12,52));
    RightLeg->SetRelativeLocation(FVector(0,12,52));
    View = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    View->SetupAttachment(RootComponent);
    View->SetFieldOfView(72);
    View->bConstrainAspectRatio = false;
    View->PostProcessSettings.bOverride_AutoExposureMethod = true;
    View->PostProcessSettings.AutoExposureMethod = AEM_Manual;
    View->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    View->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
    View->PostProcessSettings.bOverride_AutoExposureBias = true;
    View->PostProcessSettings.AutoExposureBias = 0;
    View->PostProcessSettings.bOverride_MotionBlurAmount = true;
    View->PostProcessSettings.MotionBlurAmount = 0;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Palette(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Surface = Palette.Object;
    for (const TCHAR* Name : {TEXT("Cube"), TEXT("Sphere"), TEXT("Cylinder")})
    {
        ConstructorHelpers::FObjectFinder<UStaticMesh> Asset(*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Name,Name));
        Shapes.Add(Asset.Object);
    }
}

void AQuayWalker::BeginPlay()
{
    Super::BeginPlay();
    bSmoke = FParse::Param(FCommandLine::Get(), TEXT("JiangAnSmoke"));
    Slot=SlotPath(0);
    SetActorLocationAndRotation(FVector(0,-850,0), FRotator::ZeroRotator);
    Life = MakeUnique<FLifeSession>();
    Street();
    Body->SetRelativeRotation(FRotator(0,110,0));
    UpdateView();
    RefreshSlots();
    if (!bSmoke && (Saves[0].Exists || Saves[1].Exists || Saves[2].Exists))
        Show(EQuayPanel::Slots);
    else
        Inform(TEXT("初到江岸，点地面行走，点地点牌前往。"));
    UE_LOG(LogTemp, Display, TEXT("JiangAn QUAY READY: pawn=%s stops=%d day=1"), *GetName(), int32(UE_ARRAY_COUNT(Stops)));
}

void AQuayWalker::Inform(const FString& Message)
{
    Record(Message);
    Notice = Message;
    NoticeTime = 4.f;
}

void AQuayWalker::Record(const FString& Message)
{
    // A journal-only result also clears any stale clickable notification.
    NoticeTime=0;
    Notice.Reset();
    const auto& S = Life->Snapshot();
    Journal.Insert(FString::Printf(TEXT("第%d天  %02d:%02d   %s"),S.Meta.Day,S.Meta.Hour,30*S.Progress.HalfHour,*Message),0);
    if (Journal.Num()>30) Journal.Pop();
    UE_LOG(LogTemp, Display, TEXT("Quay: %s"), *Message);
}

// The separate vertical-slice slot transports presentation state in namespaced
// JA9 extension entries. Remove them before handing the snapshot back to R2.
bool AQuayWalker::WriteSlot()
{
    return Store(Life->Snapshot(),Bond);
}

bool AQuayWalker::Store(const JiangAn::FSaveGame& State,int32 Affinity)
{
    auto S=State;
    const FVector P=bRoad?FVector::ZeroVector:GetActorLocation()-Origin(Room);
    if (bRoad)
    {
        S.Assets["quay.road"]=FMath::RoundToInt(RoadAt)+1;
        S.Assets["quay.lane"]=FMath::RoundToInt(RoadLane)+239;
        if (bDriving)
        {
            S.Assets["quay.drive"]=1;
            S.Assets["quay.wait"]=WaitAt+1;
            S.Assets["quay.side"]=WaitLane+239;
        }
        if (RoadSign<0) S.Assets["quay.back"]=1;
    }
    // Keep old JA9 files unchanged outdoors. The room key uses the stable B10/B11 IDs.
    if (IsBuilding(Room)) S.Assets["quay.room"]=Room==Gym?10:Room==Books?11:Room;
    S.Assets["quay.x"] = FMath::RoundToInt(P.X) + 2001;
    S.Assets["quay.y"] = FMath::RoundToInt(P.Y) + 2001;
    S.Assets["quay.chen"] = Affinity + 1;
    S.Assets["quay.chat"] = LastChat + 1;
    if (!FSaveSystem::Save(Slot,S)) return false;
    bOwnSlot=true;
    return true;
}

bool AQuayWalker::ReadSlot()
{
    JiangAn::FSaveGame S;
    const auto Result = FSaveSystem::Resume(Slot,S);
    if (Result == JiangAn::EResume::Fresh || Result == JiangAn::EResume::Damaged)
    {
        Inform(Result == JiangAn::EResume::Fresh ? TEXT("还没有存档，按 F5 保存") : TEXT("存档无法读取，保留当前进度"));
        return false;
    }
    if (!ValidQuayState(S))
    {
        Inform(TEXT("非本街区存档，未替换进度"));
        return false;
    }
    auto Take = [&](const char* Key) {
        const int32 N = S.Assets[Key];
        S.Assets.erase(Key);
        return N;
    };
    RoadAt=Take("quay.road")-1;
    RoadLane=Take("quay.lane")-239;
    bRoad=RoadAt>=0;
    bDriving=Take("quay.drive")!=0;
    WaitAt=FMath::Max(0,Take("quay.wait")-1);
    WaitLane=FMath::Clamp(Take("quay.side")-239,-238,238);
    RoadSign=Take("quay.back")?-1:1;
    RoadSpeed=0;
    RoadGoal=-1;
    bCargo=false;
    const int32 Area=Take("quay.room");
    Room=Area==10?Gym:Area==11?Books:IsHome(Area)?Area:INDEX_NONE;
    const int32 X = Take("quay.x")-2001, Y = Take("quay.y")-2001;
    const int32 Score = Take("quay.chen")-1, Visit = Take("quay.chat")-1;
    Life = MakeUnique<FLifeSession>(MoveTemp(S));
    bOwnSlot=true;
    if (ActiveSlot!=Selected) Journal.Reset();
    Bond = Score;
    LastChat = Visit;
    bOvernight = false;
    SetActorLocation(Origin(Room)+FVector(X,Y,0));
    PlaceOnRoad();
    Furnish();
    SideOffset=0;
    Inform(Result == JiangAn::EResume::Current ? TEXT("已读取街区存档") : TEXT("已恢复备用存档"));
    return true;
}

int32 AQuayWalker::Nearby(bool WithinReach) const
{
    if (bRoad) return INDEX_NONE;
    if (IsHome(Room)) return Inn;
    if (IsBuilding(Room)) return Room;
    int32 Best = INDEX_NONE;
    double Distance = WithinReach ? 258. : TNumericLimits<double>::Max();
    for (int32 I=0; I<UE_ARRAY_COUNT(Stops); ++I)
    {
        const double D = FVector::Dist2D(GetActorLocation(),Stops[I].Pos);
        if (D < Distance) { Best = I; Distance = D; }
    }
    return Best;
}

JiangAn::FWorkDay AQuayWalker::EastOrder(bool Joint) const
{
    JiangAn::FWorkDay Work;
    Work.Bank=JiangAn::EBank::East;
    Work.Commission=JiangAn::ECommission::Physical;
    Work.Hours=Joint?8:4;
    if (Joint)
    {
        Work.BaseWage=ShiftRate(Life->Snapshot().Meta.Day);
        Work.EfficiencyPercent=Life->Items.CarryBonus();
    }
    return Work;
}

bool AQuayWalker::ShiftClosed() const
{
    const auto& State=Life->Snapshot();
    return HalfTime(State)>(NeedsLightShift(State)?40:36);
}

FString AQuayWalker::Prompt(int32 Stop) const
{
    const auto& S = Life->Snapshot();
    if (Stop!=Inn && HalfTime(S)>=46) return TEXT("夜深了，沿街去江湾旅社休息");

    switch (Stop)
    {
    case Bazaar: return TEXT("沿江逛集市  ·  选购装备和补给");
    case Gym: return Room==Gym?TEXT("健身 1 小时   ·   体力 -6   心情 +3"):TEXT("走进半坡健身房");
    case Books: return Room==Books?TEXT("读书 1 小时   ·   精力 -10"):TEXT("上二楼，去阅览区看看");
    case Dock:
        if (S.Progress.SettledDay==S.Meta.Day) return TEXT("今天已结工钱，明早再来");
        if (ShiftClosed()) return TEXT("今天已收工，明早再来");
        if (NeedsLightShift(S)) return TEXT("改接街头派单  ·  2 小时  /  底薪 32 元");
        return FString::Printf(TEXT("搬货  4 小时  ·  底薪 %d 元%s"),ShiftRate(S.Meta.Day),
            Life->Items.CarryBonus()?TEXT("  ·  工作服 +10%"):TEXT(""));
    case Chen: return FString::Printf(TEXT("和陈伯聊聊  ·  好感 %d"),Life->Relations.Get(TEXT("chen"))->Score());
    case Noodles: return FString::Printf(TEXT("吃碗面  ·  %d 元  /  半小时"),JiangAn::FDataTable::Get().FindItem(TEXT("I01"))->Price);
    case Park: return TEXT("沿江散步  ·  半小时  /  心情 +5");
    case Inn:
        if (IsHome(Room)) return TEXT("在家过夜  ·  不收房费");
        if (Life->Assets.Current()==0) return TEXT("长租过夜  ·  已付租金");
        return S.Economy.Cash < JiangAn::FDataTable::Get().Rules().InnPrice ?
        TEXT("免费借宿  ·  结束今天") : FString::Printf(TEXT("住店 %d 元  ·  结束今天"),JiangAn::FDataTable::Get().Rules().InnPrice);
    default: return TEXT("靠近街边地点互动");
    }
}

void AQuayWalker::Interact()
{
    const auto& S = Life->Snapshot();
    const int32 Stop = Nearby();
    const int32 Time = HalfTime(S);
    auto& V = Life->Vitals;
    auto& E = Life->Economy;
    if (Stop == INDEX_NONE) { Inform(TEXT("再走近一点")); return; }
    if (Stop!=Inn && Time>=46) { Inform(TEXT("夜深了，去江湾旅社休息吧")); return; }
    switch (Stop)
    {
    case Dock:
    {
        if (S.Progress.SettledDay==S.Meta.Day) { Inform(TEXT("今天的班已经结清")); return; }
        // 原型 Life.cpp 的街头派单是轻活，饱腹不足时仍可挣到饭钱。
        const bool Light=NeedsLightShift(S);
        if (ShiftClosed()) { Inform(TEXT("今天已收工，明天再来")); return; }
        const int32 Before = S.Economy.Cash;
        JiangAn::FWorkDay Work;
        Work.BaseWage = Light ? 32 : ShiftRate(S.Meta.Day);
        if (!Light) Work.EfficiencyPercent=Life->Items.CarryBonus();
        Work.Hours = Light ? 2 : 4;
        if (!E.Settle(Work)) { Inform(TEXT("未能接班，未扣状态")); return; }
        if (!Light) Life->Story.DockWork();
        V.Adjust(EStatKind::Stamina,Light?-12:-Life->Items.CarryCost(16));
        if (!Light) V.Adjust(EStatKind::Focus,-8);
        V.Adjust(EStatKind::Mood,Light?-3:-2);
        V.Adjust(EStatKind::Hunger,-12);
        Life->AdvanceHalfHours(2*Work.Hours);
        Inform(FString::Printf(TEXT("%s完工  ·  到手 %d 元，今天已结算"),Light?TEXT("派单"):TEXT("搬货"),S.Economy.Cash-Before));
        break;
    }
    case Chen:
    {
        if (LastChat==S.Meta.Day) { Inform(TEXT("陈伯：天色一变，江上的风就不一样了。明天见！")); return; }
        if (S.Vitals.Focus.GetValue()<2) { Inform(TEXT("精力不足，先歇一歇")); return; }
        int32 Gain = S.Vitals.Mood>=50 ? 2 : 1;
        if (S.Vitals.Focus.GetValue()<40) Gain/=2;
        if (S.Vitals.Mood<30) Gain/=2;
        const auto Pet=Life->Assets.Pet();
        const bool Companion=Pet.Outside(S.Meta.Hour,Raining(),false,false);
        const auto Reply=Life->Relations.Chat(TEXT("chen"));
        if (!Reply.Ok) { Inform(Reply.Message); return; }
        LastChat=S.Meta.Day;
        Bond=FMath::Min(100,Bond+Gain);
        const auto* Line=Companion?(Pet.Id==11?TEXT("你家暹罗又跟我说话咯！"):TEXT("小家伙也来吹江风啦？")):
            *Reply.Message;
        Inform(FString::Printf(TEXT("陈伯：%s   好感 %d"),Line,Life->Relations.Get(TEXT("chen"))->Score()));
        break;
    }
    case Noodles:
    {
        Inform(Life->Items.Buy("I01",JiangAn::ECounter::Noodles).Message);
        break;
    }
    case Bazaar: Act(EQuayAction::Shop); break;
    case Park:
        Life->AdvanceHalfHours(1);
        V.Adjust(EStatKind::Mood,5);
        Life->Story.RiverWalk();
        Inform(TEXT("江风拂面，心情舒畅。"));
        break;
    case Inn:
    {
        if (!bOvernight) { bOvernight=true; Inform(TEXT("再按 E 过夜并保存，按 Q 取消")); return; }
        bOvernight=false;
        const int32 Price=JiangAn::FDataTable::Get().Rules().InnPrice;
        const bool Prepaid=IsHome(Room) || Life->Assets.Current()==0;
        const bool Free=!Prepaid && S.Economy.Cash<Price;
        FLifeSession Next(S);
        if (Free) { Next.Vitals.Adjust(EStatKind::Stamina,16); Next.Vitals.Adjust(EStatKind::Focus,12); }
        else { if (!Prepaid && !Next.Economy.Spend(Price)) return; Next.Home.Sleep(IsHome(Room)?UnitOf(Room):0); }
        if (!IsHome(Room)) Next.Story.Rest();
        if (!Next.NextDay()) { Inform(TEXT("暂时无法换日，保留原进度")); return; }
        const int32 Decay=(Next.Snapshot().Meta.Day-LastChat)%14==0?5:0;
        const int32 NextBond=FMath::Clamp(Bond-Decay+Next.Assets.LastBill().Affinity,0,100);
        if (!Store(Next.Snapshot(),NextBond))
        {
            Inform(TEXT("存档写入失败，已取消过夜，未扣房费。"));
            return;
        }
        Life=MakeUnique<FLifeSession>(Next.Snapshot());
        Bond=NextBond;
        const auto& Bill=Next.Assets.LastBill();
        FString Morning=Free?TEXT("借宿一夜"):TEXT("一夜好眠");
        if (Bill.Rent || Bill.Payments || Bill.Outstanding)
            Morning+=FString::Printf(TEXT("  ·  收租 %d  还款 %d  欠 %d 期"),Bill.Rent,Bill.Payments,Bill.Outstanding);
        if (Bill.CarFee) Morning+=FString::Printf(TEXT("   车费 −%d"),Bill.CarFee);
        if (Bill.CompanionMood) Morning+=FString::Printf(TEXT("   陪伴 +%d"),Bill.CompanionMood);
        if (Bill.Found) Morning+=FString::Printf(TEXT("   叼回 %d 元"),Bill.Found);
        Morning+=TEXT("  ·  次日已保存");
        Inform(Morning);
        if (Life->Story.Reminder()) Act(EQuayAction::Chapter);
        if (Next.Assets.Car().Fees) Inform(TEXT("车辆维护欠费，补清后可以开车"));
        if (Bill.LostPet) Inform(TEXT("连续七天没喂食，伙伴已经离开，购入款不退。"));
        else if (Next.Assets.Pet().Missed>=JiangAn::FDataTable::Get().Rules().PetNeglectDays)
            Inform(FString::Printf(TEXT("伙伴已连续 %d 天没吃饭，请尽快喂食并陪它玩。"),Next.Assets.Pet().Missed));
        if (const auto* Rating=Next.Home.Review(Next.Home.VisitToday()))
        {
            Inform(TEXT("陈伯来访  ·  “")+Rating->Text+FString::Printf(TEXT("”    交情 %d / 5"),Next.Home.Friendship()));
        }
        Furnish();
        break;
    }
    }
}

FVector AQuayWalker::BoundPoint(FVector P) const
{
    if (IsBuilding(Room))
    {
        FVector Local=RoomFloor(Room,P-Origin(Room));
        if (IsHome(Room) && Contents)
        {
            Local.X=FMath::Clamp(Local.X,AisleMin.X,AisleMax.X);
            Local.Y=FMath::Clamp(Local.Y,AisleMin.Y,AisleMax.Y);
        }
        return Origin(Room)+Local;
    }
    P.X=FMath::Clamp(P.X,West,East);
    P.Y=FMath::Clamp(P.Y,-End,End);
    if (P.X < -210 && FMath::Abs(P.Y+480)<65) P.X=-210;
    P.Z=0;
    return P;
}

void AQuayWalker::ChangeRoom(int32 Next)
{
    if (Next==Room || (Next!=INDEX_NONE && !IsBuilding(Next))) return;
    const int32 Previous=IsHome(Room)?Inn:Room;
    const bool FromStreet=!IsHome(Room);
    Room=Next;
    if (FromStreet && IsHome(Room)) Life->Home.Enter(UnitOf(Room));
    Show(EQuayPanel::Street);
    SetActorLocation(IsBuilding(Room)?Origin(Room)+FVector(-75,0,0):Stops[Previous].Pos);
    Furnish();
    Body->SetRelativeRotation(FRotator(0,IsBuilding(Room)?20:160,0));
    SideOffset=0;
    UpdateView();
    if (IsHome(Room))
    {
        Inform(Life->Assets.Contract(UnitOf(Room)).Row->Name+
            (Room==Terrace?TEXT("   ·   二楼露台"):TEXT("   ·   点击住宅管理查看入住和休息选项")));
        return;
    }
    if (Room==Gym || Room==Books)
        Record(Room==Gym?TEXT("进入半坡健身房"):TEXT("进入索道书局二楼"));
    else Inform(TEXT("已回到滨江步道"));
}

namespace
{
JiangAn::EGrowth Exercise(int32 Stop)
{
    return Stop==Books?JiangAn::EGrowth::Read:Stop==Gym?JiangAn::EGrowth::Gym:JiangAn::EGrowth::Morning;
}
}

int32 AQuayWalker::PreviewTraining(int32 Stop,FString& Summary) const
{
    const auto& S=Life->Snapshot();
    const bool Read=Stop==Books;
    const auto Kind=Read?EStatKind::Focus:EStatKind::Stamina;
    const auto Source=Exercise(Stop);
    const auto& Row=*JiangAn::FDataTable::Get().FindCap(Read?TEXT("focus"):TEXT("stamina"));
    const auto& Entry=Row.Sources[Read?0:static_cast<int32>(Source)];
    const int Count=S.Progress.Training[static_cast<int32>(Source)];
    const int Week=Read?S.Progress.FocusGain:S.Progress.EnergyGain;
    // Run the existing R2 rules once on opening. The preview never touches the live clock.
    FLifeSession Trial(S);
    const int Gain=Trial.Vitals.AddCap(Kind,Source);
    if (Gain>0)
        Summary=FString::Printf(TEXT("%s上限 +%d   ·   本周已用 %d/%d 次   ·   周成长 %d/%d"),
            Read?TEXT("精力"):TEXT("体力"),Gain,Count,Entry.PerWeek,Week,Row.WeeklyGain);
    else if (Life->Vitals.Get(Kind).Cap>=Row.Max) Summary=TEXT("已达到上限，今天可以做点别的。");
    else if (Week>=Row.WeeklyGain) Summary=TEXT("本周成长额度已用完，下周再来。");
    else if (Count>=Entry.PerWeek) Summary=TEXT("本周次数已用完，下周再来。");
    else if (HalfTime(S)+(Stop==Park?1:2)>46) Summary=TEXT("今天剩余时间不够，明天再来。");
    else Summary=Read?TEXT("精力不足，休息后再来。"):TEXT("体力不足，休息后再来。");
    return Gain;
}

void AQuayWalker::Train(int32 Stop)
{
    if (Panel!=EQuayPanel::Action || (Stop!=Park && Room!=Gym && Room!=Books)) return;
    const bool Read=Stop==Books;
    const auto Kind=Read?EStatKind::Focus:EStatKind::Stamina;
    const int Gain=Life->Vitals.AddCap(Kind,Exercise(Stop));
    if (Gain<=0)
    {
        TrainingGain=PreviewTraining(Stop,TrainingInfo);
        NoticeTime=0;
        return;
    }
    Show(EQuayPanel::Street);
    const auto Stat=Life->Vitals.Get(Kind);
    const auto Result=FString::Printf(TEXT("%s结束   ·   %s上限 +%d    当前 %d / %d"),
        Read?TEXT("阅读"):Stop==Gym?TEXT("健身"):TEXT("晨练"),Read?TEXT("精力"):TEXT("体力"),Gain,Stat.Value,Stat.Cap);
    if (Stop==Park) Inform(Result);
    else Record(Result);
}

void AQuayWalker::Walk(FVector Delta)
{
    const FVector P=BoundPoint(GetActorLocation()+Delta);
    if (!Delta.IsNearlyZero()) Body->SetRelativeRotation(Delta.Rotation());
    Phase+=FVector::Dist(P,GetActorLocation())*.035f;
    Traveler.Stride(Phase,Delta.IsNearlyZero()?0.f:25.f);
    SetActorLocation(P);
    if (Nearby()!=Inn) bOvernight=false;
}

void AQuayWalker::UpdateView()
{
    if (Panel==EQuayPanel::Portrait) { StudioView(); return; }
    if (Panel==EQuayPanel::Pier) { PierView(); return; }
    const FVector Player=GetActorLocation();
    const bool NearMarket=!bRoad && !IsBuilding(Room) && Player.X<130 && FMath::Abs(Player.Y+1240)<405;
    if (MarketRoof && MarketRoof->IsVisible()==NearMarket) MarketRoof->SetVisibility(!NearMarket,true);
    UpdateTravel();
    if (Panel==EQuayPanel::Travel) { UpdateShowcase(); return; }
    const bool Inside=IsBuilding(Room);
    const FRotator Look=bRoad?FRotator(-46,Body->GetRelativeRotation().Yaw,0):Inside?FRotator(-31,-8,0):FRotator(-39,Yaw,0);
    const float Distance=bRoad?(bDriving?1260.f:930.f):Inside?(Room==Books?710.f:880.f):Zoom;
    SideOffset=FMath::FInterpTo(SideOffset,Panel==EQuayPanel::Street?0.f:.26f,GetWorld()->GetDeltaSeconds(),12.f);
    const FVector Target=Inside?Origin(Room)+FVector(0,0,90):GetActorLocation()+FVector(0,0,85);
    const FVector Right=FRotator(0,Look.Yaw,0).RotateVector(FVector::RightVector);
    View->SetWorldLocationAndRotation(Target+Distance*(SideOffset*Right-Look.Vector()),Look);
    const float T=HalfTime(Life->Snapshot())*.5f;
    Town->EnterChongqing(bRoad?2:Inside?1:0);
    Town->Community.Light(*Sun,*Mist,T,Raining());
}

FSaveSystem::FPath AQuayWalker::SlotPath(int32 Index) const
{
    const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames"));
    FString Name=bSmoke ? TEXT("QuaySmoke") : TEXT("Quay");
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayStoryTest"))) Name=TEXT("QuayStoryTest");
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayUITest"))) Name=TEXT("QuayUITest");
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayHomesTest"))) Name=TEXT("QuayHomesTest");
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayDecorTest"))) Name=TEXT("QuayDecorTest");
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayPierTest"))) Name=TEXT("QuayPierTest");
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayStageTest"))) Name=TEXT("QuayStageTest");
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayActivityTest"))) Name=TEXT("QuayActivityTest");
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayTravelTest"))) Name=TEXT("QuayTravelTest");
    if (FParse::Param(FCommandLine::Get(),TEXT("QuayR3Test"))) Name=TEXT("QuayR3Test");
    if (Index>0) Name+=FString::FromInt(Index+1);
    return FSaveSystem::FPath(*Folder) / *(Name+TEXT(".ja9"));
}

void AQuayWalker::RefreshSlots()
{
    for (int32 I=0;I<3;++I)
    {
        auto& Info=Saves[I];
        Info={};
        JiangAn::FSaveGame S;
        const auto Status=FSaveSystem::Resume(SlotPath(I),S);
        Info.Exists=Status!=JiangAn::EResume::Fresh;
        if (!Info.Exists) { Info.Summary=TEXT("空位  ·  可以在这里保存"); continue; }
        Info.CanRead=Status!=JiangAn::EResume::Damaged && ValidQuayState(S);
        Info.CanWrite=Info.CanRead;
        if (!Info.CanRead) { Info.Summary=TEXT("无法读取，原文件已保护"); continue; }
        Info.Summary=FString::Printf(TEXT("%d 周目  第 %d 天   %02d:%02d     %d 元%s"),S.Meta.Playthrough,S.Meta.Day,S.Meta.Hour,
            30*S.Progress.HalfHour,S.Economy.Cash,Status==JiangAn::EResume::Current?TEXT(""):TEXT("  ·  备用档"));
    }
}

void AQuayWalker::Show(EQuayPanel Screen)
{
    if (Panel==EQuayPanel::Portrait && Screen!=EQuayPanel::Portrait)
    {
        Body->SetRelativeTransform(StreetBody);
        Traveler.Stride(Phase,0);
        View->SetFieldOfView(72);
        Town->ExitPhoto();
        bTakingShot=bShotQueued=false;
    }
    if (Panel==EQuayPanel::Pier && Screen!=Panel)
    {
        FishingPole->SetVisibility(false,true);
        Body->SetRelativeTransform(StreetBody);
        Traveler.Stride(0,0);
        bCasting=false;
        PlaceOnRoad();
    }
    Arrival=EQuayPanel::Action;
    Panel=Screen;
    if (bRoad) { RoadSpeed=0; RoadGoal=-1; bCargo=false; }
    if (Panel==EQuayPanel::Journal) JournalPage=0;
    Destination=INDEX_NONE;
    bWalking=false;
    bOvernight=false;
    if (Screen==EQuayPanel::Slots) RefreshSlots();
    if (Screen==EQuayPanel::Action && Nearby()==Inn)
    {
        FLifeSession Preview(Life->Snapshot());
        const auto Fee=JiangAn::FDataTable::Get().Rules().InnPrice;
        if (!IsHome(Room) && Preview.Assets.Current()!=0 && Preview.Snapshot().Economy.Cash>=Fee)
            Preview.Economy.Spend(Fee);
        NightInfo=Preview.NextDay()?FString::Printf(TEXT("次日 07:00    余额 %d 元    存档 0%d"),
            Preview.Snapshot().Economy.Cash,ActiveSlot+1):TEXT("暂时无法换日");
    }
    if (Screen==EQuayPanel::Action && IsHome(Room))
    {
        HomeChoice=UnitOf(Room);
        HomePending=EQuayAction::None;
        Panel=EQuayPanel::Housing;
    }
    if (Screen==EQuayPanel::Action && (Nearby()==Park || Room==Gym || Room==Books))
    {
        TrainingGain=PreviewTraining(Nearby(),TrainingInfo);
        if (Room==Gym || Room==Books) NoticeTime=0;
    }
    Traveler.Stride(0,0);
}

void AQuayWalker::Approach(int32 Stop,EQuayPanel After)
{
    Act(EQuayAction::Go,Stop);
    if (bWalking) Arrival=After;
    else if (Nearby()==Stop && Panel==EQuayPanel::Action) Show(After);
}

void AQuayWalker::StartWalk(FVector To,int32 Index)
{
    Show(EQuayPanel::Street);
    Goal=BoundPoint(To);
    Destination=Index;
    bWalking=true;
    NoticeTime=0;
}

void AQuayWalker::PointAt(float X,float Y)
{
    if (bRoad) { RoadGoal=-1; RoadSpeed=0; return; }
    FVector From,Dir;
    auto* PC=Cast<APlayerController>(GetController());
    if (PC && PC->DeprojectScreenPositionToWorld(X,Y,From,Dir) && Dir.Z<-.01)
    {
        const FVector Point=From-Dir*(From.Z/Dir.Z);
        StartWalk(Point);
    }
}

void AQuayWalker::Act(EQuayAction Action,int32 Index)
{
    using A=EQuayAction;
    using P=EQuayPanel;
    switch (Action)
    {
    case A::Pier: case A::Berth: case A::Ticket: case A::Rod: case A::Bait: case A::SellFish:
    case A::Shrimp: case A::CastRod: case A::PierChat: case A::PierStory: case A::PierHelp:
        PierControl(Action,Index); break;
    case A::Portrait: case A::Scene: case A::Pose: case A::Rotate: case A::Lens: case A::Snap:
        PortraitControl(Action,Index); break;
    case A::Routes:
        if (bRoad) return;
        StoryNote.Empty();
        Show(P::Routes);
        break;
    case A::Lookout: case A::Crossing: case A::MarketBatch: case A::HiddenLine:
    {
        if (Panel!=P::Routes) return;
        auto& Story=Life->Story;
        const int32 Stop=Action==A::Lookout?int32(Inn):Action==A::HiddenLine?Story.HiddenStop(Index):Action==A::Crossing?Park:Bazaar;
        if (Stop<0) return;
        if (Nearby()!=Stop) { Approach(Stop,P::Routes); return; }
        const auto R=Action==A::Lookout?Story.Lookout():Action==A::Crossing?Story.Cross(Index):Action==A::MarketBatch?Story.Market(Index):Story.Hidden(Index,Stop);
        StoryNote=R.Message;
        if (R.Ok) Record(StoryNote);
        break;
    }
    case A::SecondRun:
        if (Panel!=P::Chapter || Index<0 || Index>=3 || Index==ActiveSlot ||
            Life->Story.Ending()==JiangAn::EEnding::None || Life->Snapshot().Meta.Playthrough!=1) return;
        RefreshSlots();
        if (!Saves[Index].CanWrite) return;
        Pending=Action;
        Selected=Index;
        Show(P::Confirm);
        break;
    case A::Chapter:
        if (bRoad) return;
        Life->Story.Acknowledge();
        RefreshSlots();
        EndingPick=0;
        StoryNote.Empty();
        NoticeTime=0;
        Show(P::Chapter);
        break;
    case A::ContinueQuest:
    {
        if (Panel!=P::Chapter || EndingPick) return;
        auto& Story=Life->Story;
        if (Nearby()!=Story.Target()) { Approach(Story.Target(),P::Chapter); break; }
        const auto Step=Life->Snapshot().Story.Story;
        const auto Chapter=Story.Chapter();
        if (Chapter==6 || (Chapter==7 && !Story.Flag("r4.market.done") && !Story.Flag("r4.nightmarket")))
        {
            Act(A::Routes);
            break;
        }
        if (Chapter==1 || Chapter==9 || (Chapter==7 && Story.Flag("r4.nightmarket")) ||
            (Chapter==8 && Story.EastStep()==2) ||
            (Chapter==3 && !Life->Snapshot().Assets.count("r4.cross")) ||
            (Chapter==2 && (Step==1 || Step==4 || Step==13 || Step==16)))
        {
            Show(P::Action);
            break;
        }
        const auto Result=Story.Advance(Nearby(),Index);
        StoryNote=Result.Message;
        if (Result.Ok) Record(StoryNote);
        break;
    }
    case A::SelectEnding:
        if (Panel==P::Chapter && Index>=1 && Index<=7 && Life->Story.Available(static_cast<JiangAn::EEnding>(Index)))
            EndingPick=Index;
        break;
    case A::EndStory:
        if (Panel!=P::Chapter || !EndingPick) return;
        if (Life->Story.Enter(static_cast<JiangAn::EEnding>(EndingPick),true))
        { Record(TEXT("这一章已写完，可以继续生活")); RefreshSlots(); }
        EndingPick=0;
        break;
    case A::People:
        if (!bRoad && JiangAn::FDataTable::Get().Contacts().People.IsValidIndex(Index))
        {
            Contact=Index;
            Conversation.Empty();
            NoticeTime=0;
            Show(P::People);
        }
        break;
    case A::GoDate: case A::Propose:
    {
        if (Panel!=P::People) return;
        const auto& Person=JiangAn::FDataTable::Get().Contacts().People[Contact];
        const int32 Stop=Action==A::GoDate?int32(Park):Person.Stop;
        if (Nearby()!=Stop) { Approach(Stop,P::People); return; }
        const auto R=Action==A::GoDate?Life->Relations.Date(Person.Id):Life->Relations.Propose(Person.Id);
        Conversation=R.Message;
        if (R.Ok) Record(Conversation);
        break;
    }
    case A::Chat: case A::SideStory: case A::Assist: case A::Host:
    {
        if (Panel!=P::People) return;
        const auto& Person=JiangAn::FDataTable::Get().Contacts().People[Contact];
        if (Nearby()!=Person.Stop) { Approach(Person.Stop,P::People); return; }
        if (Action==A::SideStory && Person.Id==FName(TEXT("angler")))
        {
            Conversation=TEXT("从车与宠物步行到南桥头，进入东翼钓场继续。");
            break;
        }
        if (Action==A::Chat && Person.Stop==Chen)
        {
            if (LastChat==Life->Snapshot().Meta.Day) { Conversation=TEXT("今天聊过了，明天再来"); break; }
            Interact();
            Conversation=Notice;
            NoticeTime=0;
            break;
        }
        const auto Answer=Action==A::Chat?Life->Relations.Chat(Person.Id):Action==A::Assist?
            Life->Relations.Help(Person.Id):Action==A::Host?Life->Home.Dine(Person.Id):Life->Relations.NextEvent(Person.Id,Index==0);
        Conversation=Answer.Message;
        if (Answer.Ok) Record(Person.Name+TEXT("  ·  ")+Conversation);
        break;
    }
    case A::Activities: case A::Recipe: case A::GardenPlot: case A::Produce:
        Activity(Action,Index); break;
    case A::Travel: case A::Inspect: case A::Deal: case A::ConfirmDeal: case A::PetCare:
    case A::PayCar: case A::Access: case A::Board: case A::HeadTo: case A::BackToStreet:
    case A::Freight: case A::Cargo: case A::DropOff: case A::UTurn:
        Travel(Action,Index); break;
    case A::Decor: case A::SelectPart: case A::DecorPage: case A::ApplyPart:
    case A::Style: case A::SelectSlot: case A::TakeBack: case A::Outing: case A::Photo:
    case A::Movie: case A::Invite: case A::Dine:
        Decorate(Action,Index); break;
    case A::EastJob: Delivery(Index==1,Index==2); break;
    case A::Housing: case A::Unit: case A::Lease: case A::Downpayment: case A::Outright:
    case A::MoveIn: case A::Let: case A::PayDue: case A::HomeConfirm: case A::Visit:
    case A::Rest: case A::Stairs: case A::Locker: case A::Transfer:
        ManageHome(Action,Index);
        break;
    case A::Close:
        if (Panel==P::Portrait) { Show(PortraitReturn); break; }
        if (Panel==P::Routes || (Panel==P::Confirm && Pending==A::SecondRun)) { Act(A::Chapter); break; }
        if (Panel==P::Chapter && EndingPick) { EndingPick=0; break; }
        if (Panel==P::Chapter) Life->Story.Defer();
        if (Panel==P::Travel && bConfirmDeal) { bConfirmDeal=false; break; }
        if (Panel==P::Outing) { Show(P::Action); break; }
        if (Panel==P::Locker && IsHome(Room)) { Act(A::Decor); break; }
        if (Panel==P::Locker || Panel==P::Decor) { Show(P::Action); if (!IsHome(Room)) Act(A::Housing); break; }
        if (Panel==P::Housing && HomePending!=A::None) { HomePending=A::None; break; }
        if (Browsing() && bConfirmDrop) bConfirmDrop=false;
        else if (Panel==P::Catalog) Act(A::Bag);
        else if (Panel==P::Shop) Show(P::Action);
        else Show(Panel==P::Confirm && Pending!=A::Quit ? P::Slots : P::Street);
        break;
    case A::Bag: case A::Shop: case A::Catalog: case A::Category: case A::Pick:
    case A::Page: case A::Transact: case A::Drop: case A::Expand:
        Trade(Action,Index);
        break;
    case A::Slots: Show(P::Slots); break;
    case A::Journal: Show(P::Journal); break;
    case A::JournalPage:
        JournalPage=FMath::Clamp(JournalPage+Index,0,FMath::Max(0,(Journal.Num()-1)/7));
        break;
    case A::Train: Train(Nearby()); break;
    case A::LeaveRoom: ChangeRoom(INDEX_NONE); break;
    case A::Places:
        if (bRoad) { Show(P::Street); Inform(TEXT("请先在桥头下车并返回街区")); break; }
        if (IsBuilding(Room)) ChangeRoom(INDEX_NONE);
        else Show(P::Places);
        break;
    case A::Menu: Show(P::Menu); break;
    case A::Go:
        if (bRoad) return;
        if (Index<0 || Index>=UE_ARRAY_COUNT(Stops)) return;
        if (IsBuilding(Room) && Index!=Room && !(IsHome(Room) && Index==Inn)) ChangeRoom(INDEX_NONE);
        if (Nearby()==Index) Show(P::Action);
        else StartWalk(Stops[Index].Pos,Index);
        break;
    case A::Talk:
        Act(A::Go,Nearby(false));
        break;
    case A::Ask:
        StartWalk(Stops[Index].Pos,Index);
        Inform(Index==Dock?TEXT("陈伯：沿江往货栈走，到门前问问。"):TEXT("陈伯：兰姨的面馆就在前头。"));
        break;
    case A::Do:
    {
        if (Panel==P::Housing)
        {
            if (!IsHome(Room) || Life->Assets.Current()!=UnitOf(Room)) return;
        }
        else if (Panel!=P::Action || Nearby()==INDEX_NONE) return;
        if (IsBuilding(Nearby()))
        {
            if (IsBuilding(Room)) Train(Room);
            else if (Life->Snapshot().Meta.Hour<23) ChangeRoom(Nearby());
            else Inform(TEXT("已经打烊，明天再来。"));
            return;
        }
        const bool InnVisit=Nearby()==Inn;
        if (Nearby()==Chen && (LastChat==Life->Snapshot().Meta.Day || Life->Snapshot().Vitals.Focus.Get(0)<2))
        {
            Inform(TEXT("今天先歇歇，改天再聊。"));
            return;
        }
        if (InnVisit && !bOwnSlot)
        {
            RefreshSlots();
            if (Saves[ActiveSlot].Exists)
            {
                Show(P::Slots);
                Inform(TEXT("请先保存到一个空位，或读取已有旅程。"));
                return;
            }
        }
        Show(P::Street);
        bOvernight=InnVisit;
        Interact();
        break;
    }
    case A::Wait:
        Show(P::Street);
        if (Life->AdvanceHalfHours(1)) Inform(TEXT("歇了半小时。"));
        else Inform(TEXT("已到 23:00，请回旅社。"));
        break;
    case A::Load:
    case A::Save:
        if (Index<0 || Index>=3) return;
        RefreshSlots();
        if (Action==A::Load ? !Saves[Index].CanRead : !Saves[Index].CanWrite)
        {
            Inform(TEXT("此存档不可用，请选择其他位置。"));
            Show(P::Slots);
            return;
        }
        Pending=Action;
        Selected=Index;
        Show(P::Confirm);
        break;
    case A::Quit: Pending=A::Quit; Show(P::Confirm); break;
    case A::Confirm:
    {
        if (Panel!=P::Confirm) return;
        if (Pending==A::Quit)
        {
            if (auto* PC=Cast<APlayerController>(GetController())) PC->ConsoleCommand(TEXT("quit"));
            return;
        }
        const FQuaySlot Preview=Saves[Selected];
        RefreshSlots();
        if (Preview.Summary!=Saves[Selected].Summary || !Saves[Selected].CanWrite)
        {
            Show(P::Slots);
            Inform(TEXT("存档已变化，请重新选择。"));
            return;
        }
        if (Pending==A::SecondRun)
        {
            JiangAn::FSaveGame Fresh;
            if (Selected==ActiveSlot || !Life->Story.NextRun(Fresh)) return;
            Fresh.Assets["quay.x"]=2001;
            Fresh.Assets["quay.y"]=1151;
            Fresh.Assets["quay.chen"]=1;
            Fresh.Assets["quay.chat"]=1;
            Slot=SlotPath(Selected);
            if (!ValidQuayState(Fresh) || !FSaveSystem::Save(Slot,Fresh) || !ReadSlot())
            {
                Slot=SlotPath(ActiveSlot);
                Show(P::Slots);
                Inform(TEXT("二周目创建失败，保留当前进度。"));
                return;
            }
            ActiveSlot=Selected;
            EndingPick=0;
            Contact=0;
            StoryNote.Empty();
            Conversation.Empty();
            Show(P::Street);
            Inform(TEXT("第二次来到江岸  ·  交情与图鉴已继承"));
            break;
        }
        Slot=SlotPath(Selected);
        const bool Ok=Pending==A::Load ? ReadSlot() : WriteSlot();
        if (Pending==A::Save) Inform(Ok?TEXT("街区进度已保存。"):TEXT("无法写入，请检查存储空间。"));
        if (Ok) ActiveSlot=Selected;
        else Slot=SlotPath(ActiveSlot);
        Show(Ok?P::Street:P::Slots);
        break;
    }
    default: break;
    }
}

void AQuayWalker::Tick(float Seconds)
{
    Super::Tick(Seconds);
    if (!Life) return;
    NoticeTime-=Seconds;
    if (ClockStamp>=0 && ClockStamp!=HalfTime(Life->Snapshot())) Furnish();
    if (bSmoke) { SmokeStep(); UpdateView(); return; }
    auto* PC=Cast<APlayerController>(GetController());
    if (!PC) return;
    if (!bCursorReady)
    {
        PC->SetShowMouseCursor(true);
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        bCursorReady=true;
    }
    using A=EQuayAction;
    using P=EQuayPanel;
    auto Key=[&](FKey K){return PC->WasInputKeyJustPressed(K);};
    auto Held=[&](FKey K){return PC->IsInputKeyDown(K)?1.f:0.f;};
    const FKey Numbers[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
    int32 Choice=INDEX_NONE;
    for (int I=0;I<5;++I) if (Key(Numbers[I])) Choice=I;
    const bool Accept=Key(EKeys::E) || Key(EKeys::Enter);
    if (Key(EKeys::LeftMouseButton))
    {
        float X,Y;
        if (auto* HUD=Cast<AQuayHUD>(PC->GetHUD()); HUD && PC->GetMousePosition(X,Y)) HUD->Click(X,Y);
    }
    else if (Key(EKeys::Q) || Key(EKeys::RightMouseButton) || Key(EKeys::Escape))
        Act(Panel==P::Street && Key(EKeys::Escape) ? A::Menu : A::Close);
    else if (Panel==P::Pier)
    {
        if (Key(EKeys::F)) Act(A::CastRod);
        else if (Accept) Act(Berth?A::Berth:A::PierChat);
        else if (Choice==0) Act(A::Ticket);
        else if (Choice==1) Act(A::Rod);
        else if (Choice==2) Act(A::Bait);
        else if (Choice==3) Act(A::SellFish);
        else if (Key(EKeys::Left)) Act(A::Berth,(Berth+8)%9);
        else if (Key(EKeys::Right)) Act(A::Berth,(Berth+1)%9);
    }
    else if (Panel==P::Confirm)
    {
        if (Accept) Act(A::Confirm);
    }
    else if (Panel==P::Portrait)
    {
        if (Key(EKeys::P)) Act(A::Close);
        else if (Key(EKeys::K)) Act(A::Pose,(Town->Studio.StudioPose+1)%3);
        else if (Key(EKeys::H)) Act(A::Pose,3);
        else if (Choice>=0 && Choice<3) Act(A::Scene,Choice);
        else if (Key(EKeys::F) || Key(EKeys::SpaceBar)) Act(A::Snap);
        else if (Key(EKeys::MouseScrollUp) || Key(EKeys::Equals)) Act(A::Lens,1);
        else if (Key(EKeys::MouseScrollDown) || Key(EKeys::Hyphen)) Act(A::Lens,-1);
        else if (Held(EKeys::Z) || Held(EKeys::C))
            Town->PhotoCamera(Town->Photo.Yaw+(Held(EKeys::C)-Held(EKeys::Z))*48.f*Seconds,Town->Photo.Zoom);
    }
    else if (Key(EKeys::P) && (Panel==P::Street || Panel==P::Menu || Panel==P::Outing) && !bRoad)
        Act(A::Portrait);
    else if (Key(EKeys::F5)) Act(A::Save,ActiveSlot);
    else if (Key(EKeys::F9)) Act(A::Load,ActiveSlot);
    else if (Key(EKeys::N) && !bRoad) Act(Panel==P::People?A::Close:A::People,Contact);
    else if (Key(EKeys::G) && !bRoad) Act(A::Activities,INDEX_NONE);
    else if (Key(EKeys::V)) Act(A::Travel,Life->Assets.Pet().Row?2:0);
    else if (Panel==P::Street && bRoad)
    {
        if (Key(EKeys::F)) Act(A::Pier);
        else if (Accept) Act(A::Board);
        else if (Key(EKeys::SpaceBar)) Act(A::HeadTo,0);
        else if (Key(EKeys::R) && bDriving) Act(A::UTurn);
    }
    else if (Key(EKeys::Tab) && !bRoad) Act(Panel==P::Bag?A::Close:A::Bag);
    else if (Panel==P::People)
    {
        if (Key(EKeys::Left)) Act(A::People,Contact-1);
        else if (Key(EKeys::Right)) Act(A::People,Contact+1);
        else if (Accept) Act(A::Chat);
    }
    else if (Panel==P::Activities)
    {
        if (Choice>=0 && Choice<5) Act(A::Activities,Choice);
        else if (Key(EKeys::Right) || Key(EKeys::Down)) Act(A::Recipe,RecipeIndex+1);
        else if (Key(EKeys::Left) || Key(EKeys::Up)) Act(A::Recipe,RecipeIndex-1);
        else if (Accept) Act(A::Produce);
    }
    else if (Panel==P::Travel)
    {
        if (Choice>=0 && Choice<3) Act(A::Travel,Choice);
        else if (Accept && bConfirmDeal) Act(A::ConfirmDeal);
    }
    else if (Panel==P::Decor)
    {
        if (Key(EKeys::MouseScrollDown) || Key(EKeys::Right)) Act(A::DecorPage,1);
        else if (Key(EKeys::MouseScrollUp) || Key(EKeys::Left)) Act(A::DecorPage,-1);
        else if (Choice>=0 && Choice<3) Act(A::Decor,Choice);
        else if (Accept) Act(A::ApplyPart);
    }
    else if (Browsing())
    {
        if (Key(EKeys::MouseScrollDown)) Act(A::Page,1);
        else if (Key(EKeys::MouseScrollUp)) Act(A::Page,-1);
        else if (Key(EKeys::Left)) Act(A::Pick,Cursor-1);
        else if (Key(EKeys::Right)) Act(A::Pick,Cursor+1);
        else if (Key(EKeys::Up)) Act(A::Pick,Cursor-4);
        else if (Key(EKeys::Down)) Act(A::Pick,Cursor+4);
        else if (Accept) Act(A::Transact);
    }
    else if (Key(EKeys::J)) Act(Panel==P::Journal?A::Close:A::Journal);
    else if (Panel==P::Housing)
    {
        if (Accept && HomePending!=A::None) Act(A::HomeConfirm);
        else if (Choice>=0 && Choice<=3 && !IsHome(Room)) Act(A::Unit,Choice==0?0:26+Choice);
        else if (Choice==0 && IsHome(Room)) Act(A::Do);
        else if (Choice==1 && IsHome(Room)) Act(A::Decor);
    }
    else if (Panel==P::Journal)
    {
        if (Key(EKeys::MouseScrollDown) || Key(EKeys::Down)) Act(A::JournalPage,1);
        if (Key(EKeys::MouseScrollUp) || Key(EKeys::Up)) Act(A::JournalPage,-1);
    }
    else if (Panel==P::Menu && Choice>=0 && Choice<4)
    {
        const A Menu[]={A::Close,A::Slots,A::Journal,A::Quit};
        Act(Menu[Choice]);
    }
    else if (Panel==P::Places)
    {
        if (Choice>=0) Act(A::Go,Choice);
        else if (Key(EKeys::Six)) Act(A::Go,Gym);
        else if (Key(EKeys::Seven)) Act(A::Go,Books);
        else if (Key(EKeys::Eight)) Act(A::Go,Bazaar);
    }
    else if (Panel==P::Slots)
    {
        if (Choice>=0 && Choice<3) Act(A::Load,Choice);
        else if (Choice>=3) Act(A::Save,Choice-3);
        else if (Key(EKeys::Six)) Act(A::Save,2);
    }
    else if (Panel==P::Action)
    {
        if (Accept || Choice==0) Act(A::Do);
        else if (Choice==1 || Key(EKeys::T)) Act(A::Wait);
        else if (Choice==2 && Nearby()==Inn) Act(A::Housing);
        else if (Choice==2 && Nearby()==Dock) Act(A::EastJob);
        else if (Choice==3 && Nearby()==Dock) Act(A::EastJob,1);
        else if (Choice==3 && Nearby()!=Chen) Act(A::Shop);
        else if (Nearby()==Park && Choice==2) Act(A::Train);
        else if (IsBuilding(Room) && Choice==2) Act(A::LeaveRoom);
        else if (Nearby()==Chen && (Choice==2 || Choice==3)) Act(A::Ask,Choice==2?Dock:Noodles);
    }
    else if (Panel==P::Street)
    {
        const A Actions[]={A::Talk,A::Places,A::Wait,A::Journal,A::Slots};
        if (Choice>=0) Act(Actions[Choice]);
        else if (Accept) Act(A::Talk);
        else if (Key(EKeys::T)) Act(A::Wait);
    }
    if (Panel!=P::Street) { UpdateView(); return; }
    const float Dt=FMath::Min(Seconds,.1f);
    if (bRoad)
    {
        RoadTick(Dt,Held(EKeys::W)-Held(EKeys::S),Held(EKeys::D)-Held(EKeys::A));
        UpdateView();
        return;
    }
    float MX=0,MY=0;
    if (PC->IsInputKeyDown(EKeys::MiddleMouseButton)) PC->GetInputMouseDelta(MX,MY);
    if (!IsBuilding(Room)) Yaw=FMath::Clamp(Yaw+(Held(EKeys::Right)-Held(EKeys::Left))*90*Dt+MX*.35f,-82.f,82.f);
    if (!IsBuilding(Room)) Zoom=FMath::Clamp(Zoom+(Held(EKeys::Down)-Held(EKeys::Up))*650*Dt+
        (int(Key(EKeys::MouseScrollDown))-int(Key(EKeys::MouseScrollUp)))*100.f,600.f,1600.f);
    const FVector Input(Held(EKeys::W)-Held(EKeys::S),Held(EKeys::D)-Held(EKeys::A),0);
    if (!Input.IsNearlyZero()) { bWalking=false; Destination=INDEX_NONE; }
    const float Pace=static_cast<float>(Life->Assets.Pace(false,false,Raining(),IsBuilding(Room)));
    if (bWalking)
    {
        const FVector Delta=Goal-GetActorLocation();
        if ((Destination!=INDEX_NONE && Nearby()==Destination && Delta.Size2D()<140) || Delta.Size2D()<4)
            Show(Destination==INDEX_NONE ? P::Street : Arrival);
        else Walk(Delta.GetClampedToMaxSize(Dt*440*Pace));
    }
    else Walk(FRotator(0,IsBuilding(Room)?-8:Yaw,0).RotateVector(Input.GetSafeNormal())*Dt*Pace*(IsBuilding(Room)?180.f:Held(EKeys::LeftShift)?560.f:340.f));
    UpdateView();
}

// Development smoke route uses the actual pawn, proximity checks, session and disk slot.
void AQuayWalker::SmokeStep()
{
    bool Ok=true;
    auto Go=[&](int32 Index){
        Walk(Stops[Index].Pos-GetActorLocation());
        Ok=Ok && Nearby()==Index;
        if (Ok) Interact();
    };
    const auto State=[&]() -> const JiangAn::FSaveGame& { return Life->Snapshot(); };
    // Optional renderer check. Never write images during ordinary play.
    if (FParse::Param(FCommandLine::Get(), TEXT("QuayCapture")) && (TestStep==1 || TestStep==8))
    {
        if (++CaptureFrames==45)
            FScreenshotRequest::RequestScreenshot(TestStep==1?TEXT("QuayMorning"):TEXT("QuayNight"),false,false);
        if (CaptureFrames<50) return;
        CaptureFrames=0;
    }
    switch (++TestStep)
    {
    case 1: Ok=Controller!=nullptr && State().Economy.Cash==40; break;
    case 3: Go(Dock); Interact(); Ok=Ok && State().Economy.Cash==136 && State().Meta.Hour==11 && State().Vitals.Energy==84; break;
    case 4: Go(Chen); Interact(); Ok=Ok && Bond==2 && State().Vitals.Focus.GetValue()==90; break;
    case 5: Go(Noodles); Ok=Ok && State().Economy.Cash==124 && HalfTime(State())==23 && State().Vitals.Food==93 && WriteSlot(); break;
    case 6: Go(Park); Ok=Ok && HalfTime(State())==24 && ReadSlot() && Nearby()==Noodles && HalfTime(State())==23 && Bond==2; break;
    case 7: Go(Chen); Ok=Ok && Bond==2; break;
    case 8: Go(Park); Ok=Ok && State().Vitals.Mood==78 && Life->AdvanceHalfHours(22) && !Life->AdvanceHalfHours(1); break;
    case 9: Go(Inn); Ok=Ok && bOvernight && State().Meta.Day==1; break;
    case 10: Interact(); Ok=State().Meta.Day==2 && HalfTime(State())==14 && State().Economy.Cash==104 && State().Vitals.Food==73 && ReadSlot() && State().Meta.Day==2; break;
    case 11: Go(Dock); Ok=Ok && State().Economy.Cash==184; break;
    case 12:
    {
        // Isolated edge case: no food, no cash, no hotel fee, then a light job and a meal.
        JiangAn::FSaveGame Empty;
        Empty.Economy.Cash=0;
        Empty.Vitals.Food=0;
        Life=MakeUnique<FLifeSession>(Empty);
        LastChat=Bond=0;
        Go(Noodles);
        Ok=Ok && HalfTime(State())==14 && State().Vitals.Food==0;
        Go(Inn);
        Interact();
        Ok=Ok && State().Meta.Day==2 && State().Economy.Cash==0 && State().Vitals.Food==0;
        Go(Dock);
        Ok=Ok && State().Economy.Cash==32 && State().Meta.Hour==9;
        Go(Noodles);
        Ok=Ok && State().Economy.Cash==20 && State().Vitals.Food==30;
        break;
    }
    case 13: UE_LOG(LogTemp,Display,TEXT("QUAY SMOKE PASS: day 2 second shift cash=184, free night + light shift + meal OK")); FPlatformMisc::RequestExit(false); return;
    }
    if (!Ok)
    {
        UE_LOG(LogTemp,Error,TEXT("QUAY SMOKE FAIL step=%d"),TestStep);
        FPlatformMisc::RequestExitWithStatus(false,1);
    }
}
