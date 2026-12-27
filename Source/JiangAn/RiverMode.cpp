#include "RiverMode.h"
#include "Core/DataTable.h"
#include "UnrealClient.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
enum EQuay { Dock, Chen, Noodles, Park, Inn };
struct FQuayPoint { const TCHAR* Title; FVector Pos; };
const FQuayPoint Stops[] = {
    {TEXT("码头货栈"), {270,-1170,0}},
    {TEXT("陈伯"), {-215,-480,0}},
    {TEXT("兰姨面馆"), {270,0,0}},
    {TEXT("滨江公园"), {-215,520,0}},
    {TEXT("江湾旅社"), {270,1210,0}}
};

using JiangAn::EStatKind;
using JiangAn::FSaveSystem;
using JiangAn::FLifeSession;
constexpr double West = -294, East = 326, End = 1630;
bool NeedsLightShift(const JiangAn::FSaveGame& S)
{
    const auto& Rules=JiangAn::FDataTable::Get().Rules();
    return S.Vitals.Energy<Rules.PhysicalThreshold || S.Vitals.Food<Rules.HungerThreshold || S.Progress.SickDays>0;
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
    const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames"));
    Slot = FSaveSystem::FPath(*Folder) / (bSmoke ? "QuaySmoke.ja9" : "Quay.ja9");
    SetActorLocationAndRotation(FVector(0,-850,0), FRotator::ZeroRotator);
    Life = MakeUnique<FLifeSession>();
    Street();
    Body->SetRelativeRotation(FRotator(0,110,0));
    UpdateView();
    Inform(TEXT("初到江岸  ·  去货栈接班，或按 F9 继续上次旅程"));
    UE_LOG(LogTemp, Display, TEXT("JiangAn QUAY READY: pawn=%s stops=5 day=1"), *GetName());
}

void AQuayWalker::Inform(const FString& Message)
{
    Notice = Message;
    NoticeTime = 5.f;
    UE_LOG(LogTemp, Display, TEXT("Quay: %s"), *Message);
}

// The separate vertical-slice slot transports presentation state in namespaced
// JA9 extension entries. Remove them before handing the snapshot back to R2.
bool AQuayWalker::WriteSlot()
{
    auto S = Life->Snapshot();
    const FVector P = GetActorLocation();
    S.Assets["quay.x"] = FMath::RoundToInt(P.X) + 2001;
    S.Assets["quay.y"] = FMath::RoundToInt(P.Y) + 2001;
    S.Assets["quay.chen"] = Bond + 1;
    S.Assets["quay.chat"] = LastChat + 1;
    return FSaveSystem::Save(Slot,S);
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
    auto Take = [&](const char* Key) {
        const int32 N = S.Assets[Key];
        S.Assets.erase(Key);
        return N;
    };
    const int32 X = Take("quay.x")-2001, Y = Take("quay.y")-2001;
    const int32 Score = Take("quay.chen")-1, Visit = Take("quay.chat")-1;
    if (X < West || X > East || FMath::Abs(Y)>End || Score<0 || Score>100 || Visit<0 || Visit>S.Meta.Day)
    {
        Inform(TEXT("非本街区存档，未替换进度"));
        return false;
    }
    Life = MakeUnique<FLifeSession>(MoveTemp(S));
    Bond = Score;
    LastChat = Visit;
    bOvernight = false;
    SetActorLocation(FVector(X,Y,0));
    Inform(Result == JiangAn::EResume::Current ? TEXT("已读取街区存档") : TEXT("已恢复备用存档"));
    return true;
}

int32 AQuayWalker::Nearby() const
{
    int32 Best = INDEX_NONE;
    double Distance = 258;
    for (int32 I=0; I<UE_ARRAY_COUNT(Stops); ++I)
    {
        const double D = FVector::Dist2D(GetActorLocation(),Stops[I].Pos);
        if (D < Distance) { Best = I; Distance = D; }
    }
    return Best;
}

FString AQuayWalker::Prompt(int32 Stop) const
{
    const auto& S = Life->Snapshot();
    if (Stop!=Inn && HalfTime(S)>=46) return TEXT("夜深了，沿街去江湾旅社休息");
    if (Stop==Inn && bOvernight) return TEXT("再按 E 过夜并保存，按 Q 取消");
    switch (Stop)
    {
    case Dock:
        if (S.Progress.SettledDay==S.Meta.Day) return TEXT("今天已结工钱，明早再来");
        if (NeedsLightShift(S)) return TEXT("改接街头派单  ·  2 小时  /  底薪 32 元");
        return FString::Printf(TEXT("搬货  4 小时  ·  底薪 %d 元"),ShiftRate(S.Meta.Day));
    case Chen: return FString::Printf(TEXT("和陈伯聊聊  ·  好感 %d"),Bond);
    case Noodles: return FString::Printf(TEXT("吃碗面  ·  %d 元  /  半小时"),JiangAn::FDataTable::Get().FindItem(TEXT("I01"))->Price);
    case Park: return TEXT("沿江散步  ·  半小时  /  心情 +5");
    case Inn: return S.Economy.Cash < JiangAn::FDataTable::Get().Rules().InnPrice ?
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
        if (Time>(Light?40:36)) { Inform(TEXT("今天已收工，明天再来")); return; }
        const int32 Before = S.Economy.Cash;
        JiangAn::FWorkDay Work;
        Work.BaseWage = Light ? 32 : ShiftRate(S.Meta.Day);
        Work.Hours = Light ? 2 : 4;
        if (!E.Settle(Work)) { Inform(TEXT("未能接班，未扣状态")); return; }
        V.Adjust(EStatKind::Stamina,Light?-12:-16);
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
        LastChat=S.Meta.Day;
        Bond=FMath::Min(100,Bond+Gain);
        V.Adjust(EStatKind::Focus,-2);
        V.Adjust(EStatKind::Mood,5);
        Inform(FString::Printf(TEXT("陈伯：%s   好感 %d"),Bond>=20?TEXT("老地方给你留着呢。"):TEXT("新来的？码头有活，饿了就去找兰姨。"),Bond));
        break;
    }
    case Noodles:
    {
        const int32 Price = JiangAn::FDataTable::Get().FindItem(TEXT("I01"))->Price;
        if (!E.Spend(Price)) { Inform(TEXT("钱不够，去码头看看有没活儿")); return; }
        Life->AdvanceHalfHours(1);
        V.Adjust(EStatKind::Hunger,30);
        Inform(FString::Printf(TEXT("兰姨：趁热吃！  ·  花费 %d 元，饱腹 %d"),Price,S.Vitals.Food));
        break;
    }
    case Park:
        Life->AdvanceHalfHours(1);
        V.Adjust(EStatKind::Mood,5);
        Inform(TEXT("江风拂面，心情舒畅。"));
        break;
    case Inn:
    {
        if (!bOvernight) { bOvernight=true; Inform(TEXT("再按 E 过夜并保存，按 Q 取消")); return; }
        bOvernight=false;
        const int32 Price=JiangAn::FDataTable::Get().Rules().InnPrice;
        const bool Free=S.Economy.Cash<Price;
        FLifeSession Next(S);
        if (Free) { Next.Vitals.Adjust(EStatKind::Stamina,16); Next.Vitals.Adjust(EStatKind::Focus,12); }
        else { if (!Next.Economy.Spend(Price)) return; Next.Vitals.Sleep(); }
        if (!Next.NextDay()) { Inform(TEXT("暂时无法换日，保留原进度")); return; }
        Life=MakeUnique<FLifeSession>(Next.Snapshot());
        if ((Life->Snapshot().Meta.Day-LastChat)%14==0) Bond=FMath::Max(0,Bond-5);
        if (!WriteSlot()) Inform(TEXT("已到次日，保存失败，请按 F5 重试"));
        else Inform(Free?TEXT("借宿一夜  ·  次日清晨，进度已保存"):TEXT("一夜好眠  ·  次日清晨，进度已保存"));
        break;
    }
    }
}

void AQuayWalker::Walk(FVector Delta)
{
    FVector P=GetActorLocation()+Delta;
    P.X=FMath::Clamp(P.X,West,East);
    P.Y=FMath::Clamp(P.Y,-End,End);
    if (P.X < -210 && FMath::Abs(P.Y+480)<65) P.X=-210;
    if (!Delta.IsNearlyZero()) Body->SetRelativeRotation(Delta.Rotation());
    Phase+=FVector::Dist(P,GetActorLocation())*.035f;
    const float Swing=Delta.IsNearlyZero()?0.f:25.f*FMath::Sin(Phase);
    LeftLeg->SetRelativeRotation(FRotator(Swing,0,0));
    RightLeg->SetRelativeRotation(FRotator(-Swing,0,0));
    SetActorLocation(P);
    if (Nearby()!=Inn) bOvernight=false;
}

void AQuayWalker::UpdateView()
{
    const FRotator Look(-39,Yaw,0);
    View->SetRelativeLocationAndRotation(FVector(0,0,85)-Zoom*Look.Vector(),Look);
    const float T=HalfTime(Life->Snapshot())*.5f;
    const float Daylight=FMath::Clamp((20.f-T)/3.f,0.f,1.f);
    Sun->SetIntensity(1.4f+Daylight*4.6f);
    Sun->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(.26f,.46f,1.f),FLinearColor(1,.83f,.65f),Daylight));
    Sun->SetWorldRotation(FRotator(-52+FMath::Abs(13-T)*2,-38+(T-13)*6,0));
}

void AQuayWalker::Tick(float Seconds)
{
    Super::Tick(Seconds);
    if (!Life) return;
    NoticeTime-=Seconds;
    if (bSmoke) { SmokeStep(); UpdateView(); return; }
    auto* PC=Cast<APlayerController>(GetController());
    if (!PC) return;
    auto Key=[&](FKey K){return PC->WasInputKeyJustPressed(K);};
    auto Held=[&](FKey K){return PC->IsInputKeyDown(K)?1.f:0.f;};
    if (Key(EKeys::F9)) ReadSlot();
    else if (Key(EKeys::F5)) Inform(WriteSlot()?TEXT("街区进度已保存"):TEXT("保存失败，检查存储空间"));
    else if (Key(EKeys::Q)) { bOvernight=false; NoticeTime=0; }
    else if (Key(EKeys::E)) Interact();
    else if (Key(EKeys::T) && !bOvernight)
    {
        if (!Life->AdvanceHalfHours(1)) Inform(TEXT("已到 23:00，请回旅社"));
    }
    const float Dt=FMath::Min(Seconds,.1f);
    Yaw=FMath::Clamp(Yaw+(Held(EKeys::Right)-Held(EKeys::Left))*90*Dt,-82.f,82.f);
    Zoom=FMath::Clamp(Zoom+(Held(EKeys::Down)-Held(EKeys::Up))*650*Dt,600.f,1600.f);
    const FVector Input(Held(EKeys::W)-Held(EKeys::S),Held(EKeys::D)-Held(EKeys::A),0);
    Walk(FRotator(0,Yaw,0).RotateVector(Input.GetSafeNormal())*Dt*(Held(EKeys::LeftShift)?560.f:340.f));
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

void AQuayHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* P=Cast<AQuayWalker>(GetOwningPawn());
    if (!Canvas || !P || !P->Life) return;
    const auto& S=P->Life->Snapshot();
    const float W=Canvas->SizeX, H=Canvas->SizeY, K=FMath::Min(W/1280.f,H/720.f);
    const FLinearColor Ink(.012f,.045f,.061f,.92f), Paper(.98f,.94f,.82f), Mint(.32f,.91f,.78f), Gold(1,.66f,.22f);
    auto Label=[&](const FString& Text,float X,float Y,FLinearColor C,float Scale=1.15f) {
        DrawText(Text,C,X,Y,GEngine->GetMediumFont(),K*Scale);
    };
    DrawRect(Ink,22*K,20*K,332*K,152*K);
    DrawRect(Gold,22*K,20*K,5*K,152*K);
    Label(FString::Printf(TEXT("江岸   /   第 %d 天    %02d:%02d"),S.Meta.Day,S.Meta.Hour,S.Progress.HalfHour*30),42*K,33*K,Paper,1.32f);
    Label(FString::Printf(TEXT("%d 元"),S.Economy.Cash),253*K,34*K,Gold,1.25f);
    const TCHAR* Names[]={TEXT("体力"),TEXT("精力"),TEXT("心情"),TEXT("饱腹")};
    for (int32 I=0;I<4;++I)
    {
        const auto Stat=P->Life->Vitals.Get(static_cast<EStatKind>(I));
        const float X=(43+I%2*152)*K, Y=(71+I/2*44)*K;
        Label(FString::Printf(TEXT("%s    %d"),Names[I],Stat.Value),X,Y,Paper);
        DrawRect(FLinearColor(.1f,.18f,.18f),X,Y+26*K,126*K,5*K);
        DrawRect(Stat.IsWarning()?FLinearColor(1,.18f,.12f):Mint,X,Y+26*K,126*K*Stat.Value/Stat.Cap,5*K);
    }
    const int32 Focus=P->Nearby();
    for (int32 I=0;I<UE_ARRAY_COUNT(Stops);++I)
    {
        const FVector At=Project(Stops[I].Pos+FVector(0,0,I==Focus?254:(I==Chen?205:172)));
        if (At.X<65*K || At.X>W-65*K || At.Y<80*K || At.Y>H-169*K || (At.X<417*K && At.Y<205*K)) continue;
        DrawRect(Focus==I?Gold:Ink,At.X-58*K,At.Y-18*K,116*K,36*K);
        Label(Stops[I].Title,At.X-(I==Chen?19:38)*K,At.Y-11*K,Focus==I?Ink:Paper);
    }
    DrawRect(Ink,W-362*K,20*K,340*K,81*K);
    Label(TEXT("江边新客   /   滨江步道"),W-344*K,33*K,Mint);
    Label(TEXT("货栈  ·  陈伯  ·  面馆  ·  公园  ·  旅社"),W-344*K,64*K,Paper,1.f);
    if (P->NoticeTime>0)
    {
        DrawRect(Ink,W*.5f-315*K,H-161*K,630*K,41*K);
        Label(P->Notice,W*.5f-300*K,H-152*K,Paper);
    }
    DrawRect(Ink,0,H-100*K,W,100*K);
    Label(Focus==INDEX_NONE?TEXT("沿街探索    向左去货栈，向右去旅社"):FString::Printf(TEXT("[E]  %s    %s"),Stops[Focus].Title,*P->Prompt(Focus)),32*K,H-86*K,Gold,1.32f);
    Label(TEXT("WASD 移动    Shift 快走    方向键 转镜头 / 缩放    E 互动    Q 取消    T 等半小时    F5 保存    F9 读档    Alt+F4 退出"),32*K,H-43*K,Paper,1.f);
}
