#include "RiverMode.h"
#include "Camera/CameraComponent.h"
#include "TownStage.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

namespace
{
using A=EQuayAction;
using P=EQuayPanel;
using D=JiangAn::EPierDeal;
// F05 dimensions and N09 coordinates from 02. Berth zero is the path in front of the kiosk.
const FVector Seats[]={
    {6150,-6910,0},{5690,-6845,0},{5940,-6845,0},{6650,-6845,0},{6900,-6845,0},
    {6145,-6650,0},{6455,-6650,0},{6145,-6320,0},{6455,-6320,0}
};
constexpr double PathY=-6910;
constexpr uint32 Ink=0x25394a,Teal=0x236963,Wood=0x884930,Gold=0xffba49,Red=0xd04732,Paper=0xffe7ba;
}

void AQuayWalker::BuildPier(FStagePart Mesh)
{
    auto Part=[&](uint32 C,FVector At,FVector Size,int Kind=0,FRotator Rot=FRotator::ZeroRotator) {
        Mesh(Kind,C,At,Size,Rot,nullptr);
    };
    Part(0x347b89,{6300,-6600,-83},{6000,4800,30});
    FRandomStream Stream(729);
    for (int I=0;I<240;++I)
        Part(I%3?0x8bc9c9:0x619fac,{Stream.FRandRange(4750,7850),Stream.FRandRange(-7900,-5200),-67},
            {Stream.FRandRange(20,115),4,1});
    for (int I=-9;I<=9;++I)
    {
        const double Top=Stream.FRandRange(180,530);
        Part(0x477d76,{6300.+I*210,-8250,-54},{680,580,Top*2},1);
        Part(I%2?0xc59165:0xe5cf9d,{6300.+I*210,-7850,Top*.28},{190,255,Top*.56});
        Part(Ink,{6300.+I*210,-7850,Top*.56},{207,277,20});
        for (int J=-1;J<=1;++J) Part(Teal,{6300.+I*210+J*50,-7720,Top*.38},{32,6,48});
    }
    for (int I=0;I<56;++I) Part(I%2?0xbb8358:0xc38c61,{5612.5+I*25,-6950,-9},{24,300,18});
    for (int I=0;I<24;++I) Part(I%2?0xb77952:0xb37d59,{6300,-6787.5+I*25,-9},{400,24,18});
    for (int S:{-1,1})
    {
        for (int I=0;I<4;++I)
        {
            const double X=6300.+S*197,Y=-6770+I*185.;
            Part(Wood,{X,Y,-28},{21,21,150},2);
            Part(Paper,{X,Y,42},{23,23,13},2);
        }
        Part(Wood,{6300.+S*451,-6810,-25},{500,17,31});
        for (int I=0;I<3;++I)
        {
            const double X=6300.+S*(213+233*I);
            Part(Ink,{X,-6810,-25},{24,24,143},2);
            Part(Gold,{X,-6810,43},{27,27,9},2);
        }
    }
    for (int I=1;I<9;++I)
    {
        const auto Box=Seats[I]+(I<5?FVector(54,-7,0):FVector(0,59,0));
        Part(Teal,Box+FVector(0,0,18),{40,37,36});
        Part(Paper,Box+FVector(0,0,37),{42,39,6});
        Part(Red,Box+FVector(0,0,41),{26,5,5});
    }
    // A staffed tackle counter with a sloping tiled roof, hanging lamps and rods.
    const FVector Shop(6150,-7050,0);
    auto At=[&](uint32 C,FVector Offset,FVector Scale,int Shape=0) {Part(C,Shop+Offset,Scale,Shape);};
    At(Teal,{0,-58,98},{340,10,196});
    At(Wood,{-43,39,42},{252,46,84});
    At(0xc99052,{-43,39,86},{262,50,8});
    At(Red,{-43,64,51},{116,3,44});
    At(Paper,{-43,67,51},{51,5,22},1);
    Part(Paper,Shop+FVector(-72,67,51),{6,4,23},0,FRotator(0,0,0));
    for (int S:{-1,1})
    {
        At(Wood,{S*164.,-2,97},{16,16,194});
        At(Ink,{S*142.,55,189},{3,3,48},2);
        At(Red,{S*142.,55,157},{36,36,46},1);
        for (int J:{-1,1}) At(Gold,{S*142.,55,157.+J*19},{23,23,5},2);
        At(Gold,{S*142.,55,126},{6,6,21},2);
    }
    for (int I=-10;I<=10;++I) Part(I%2?0x234952:0x31606a,Shop+FVector(I*19.,0,210),{19,159,13},0,FRotator(0,0,-9));
    for (int J=0;J<5;++J) At(J%2?Gold:Ink,{-152.+J*10,-13,91},{4,4,182.-J*10},2);
    At(Teal,{-99,38,102},{32,32,28},2);
    for (int I=0;I<3;++I) At(I%2?Red:Paper,{13.+I*18,43,99},{15,15,18},2);
    At(0x315d78,{0,-9,84},{61,53,86},1);
    At(0xe0a275,{0,-3,140},{54,51,58},1);
    At(0xd79548,{0,-6,162},{93,90,7},2);
    At(Gold,{0,-6,169},{57,54,21},1);
    At(0xe9ddd0,{0,20,133},{23,7,6},1);
    for (int S:{-1,1})
    {
        At(Ink,{S*10.,20,145},{5,6,6},1);
        At(0x315d78,{S*29.,3,101},{20,23,41},1);
        At(0xedb186,{S*30.,23,99},{18,26,17},1);
        At(Ink,{S*14.,-7,32},{23,27,64},2);
    }
    FishingPole=NewObject<USceneComponent>(this);
    FishingPole->SetupAttachment(Body);
    FishingPole->SetRelativeLocation({10,30,65});
    FishingPole->RegisterComponent();
    auto Line=[&](uint32 C,FVector Start,FVector End,double Width){
        Mesh(2,C,(Start+End)*.5,{Width,Width,(End-Start).Size()},FRotationMatrix::MakeFromZ(End-Start).Rotator(),FishingPole);
    };
    Line(Wood,{-10,0,-6},{34,0,21},5);
    Line(Ink,{34,0,21},{212,0,105},3);
    Line(Paper,{212,0,105},{252,0,-131},1);
    Mesh(1,Red,{252,0,-128},{12,12,18},FRotator::ZeroRotator,FishingPole);
    FishingPole->SetVisibility(false,true);
}

int32 AQuayWalker::Pointer() const
{
    return FMath::Min(99,int32(FMath::Abs(1.f-FMath::Fmod(ReelTime,2.f))*100));
}

void AQuayWalker::PierView()
{
    const float Dt=FMath::Min(GetWorld()->GetDeltaSeconds(),.1f);
    const bool Moving=Berth!=TargetBerth;
    const FVector Dest=Seats[TargetBerth];
    FVector Way=Dest;
    if (Moving)
    {
        // Walk the central aisle first, even when crossing between opposite platform wings.
        if (PierPosition.Y>PathY && PierPosition.X!=Dest.X) Way={PierPosition.X,PathY,0};
        else if (PierPosition.X!=Dest.X) Way={Dest.X,PathY,0};
        const FVector Delta=Way-PierPosition;
        const double Length=FMath::Min(Delta.Size(),Dt*370.);
        PierPosition=Length>=Delta.Size()?Way:PierPosition+Delta.GetSafeNormal()*Length;
        if (PierPosition.Equals(Dest)) Berth=TargetBerth;
        Phase+=Length*.035;
        if (!Delta.IsNearlyZero()) Body->SetWorldRotation(Delta.Rotation());
    }
    if (bCasting) ReelTime+=Dt*.84f;
    const double Facing=!Berth?-90:Berth<5?90:Berth%2?180:0;
    if (TargetBerth==Berth) Body->SetWorldRotation(FRotator(0,Facing,0));
    Body->SetWorldLocation(PierPosition);
    Traveler.Stride(Phase,Moving?25.f:0.f);
    FishingPole->SetRelativeRotation(FRotator(bCasting?2*FMath::Sin(ReelTime*6):0,0,0));
    const FRotator Look(-31,-103,0);
    const FVector Center=PierPosition+FVector(172,-54,67);
    View->SetWorldLocationAndRotation(Center-Look.Vector()*870,Look);
    Town->Community.Light(*Sun,*Mist,Life->Snapshot().Meta.Hour+Life->Snapshot().Progress.HalfHour*.5f,Raining());
}

void AQuayWalker::PierControl(EQuayAction Action,int32 Index)
{
    if (Action==A::Pier)
    {
        if (Panel!=P::Street || !bRoad || bDriving || RoadAt<Life->Assets.RoadLength-150) return;
        StreetBody=Body->GetRelativeTransform();
        Show(P::Pier);
        Berth=TargetBerth=0;
        PierPosition=Seats[0];
        bShrimp=bCasting=false;
        PierNote=TEXT("先办日票，备好竿和饵，再选钓位。");
        return;
    }
    if (Panel!=P::Pier || TargetBerth!=Berth || (bCasting && Action!=A::CastRod)) return;
    auto& Jobs=Life->Activities;
    const auto& G=Jobs.Line(JiangAn::EActivity::Fish);
    const auto Status=Jobs.PierStatus();
    const auto* Angler=Life->Relations.Get(TEXT("angler"));
    const bool Jetty=Angler->Stage==1 || Angler->Stage==3;
    JiangAn::FItemResult Result{};
    if (Action==A::Berth)
    {
        if (Index<0 || Index>=int32(UE_ARRAY_COUNT(Seats))) return;
        TargetBerth=Index;
        PierNote.Empty();
        return;
    }
    if (Action==A::PierStory)
    {
        if (Jetty && Berth<5) { PierNote=TEXT("到栈桥 5–8 号位继续故事"); return; }
        if (!Jetty && Berth) { PierNote=TEXT("回渔具亭找老板"); return; }
        Result=Life->Relations.NextEvent(TEXT("angler"),true);
    }
    else if (Action==A::Shrimp && Berth)
    {
        bShrimp=!bShrimp;
        PierNote.Empty();
        return;
    }
    else if (Action==A::CastRod && Berth)
    {
        if (!bCasting)
        {
            if (!Life->Items.HasPermit(TCHAR_TO_UTF8(*G.Permit))) { PierNote=TEXT("先去滨江公园办钓鱼证"); return; }
            if (!Status.Ticket || (!Status.Rented && !Status.OldRod)) { PierNote=TEXT("请回亭里办日票、领竿"); return; }
            if (!bShrimp && !Status.Bait) { PierNote=TEXT("请回亭里买普通饵，或切换活虾"); return; }
            if (bShrimp && !Raining() && Life->Snapshot().Meta.Hour<18) { PierNote=TEXT("东翼活虾适合雨天或夜间"); return; }
            bCasting=true;
            ReelTime=0;
            FishingPole->SetVisibility(true,true);
            PierNote=TEXT("指针进入绿色区域时按 F 或点起竿");
            return;
        }
        Jobs.SeedFishing(FMath::RandRange(1,1000000000));
        Result=Jobs.Reel(bShrimp,Pointer());
        bCasting=false;
        FishingPole->SetVisibility(false,true);
    }
    else if (!Berth)
    {
        switch (Action)
        {
        case A::PierChat: Result=Life->Relations.Chat(TEXT("angler")); break;
        case A::PierHelp: Result=Life->Relations.Help(TEXT("angler")); break;
        case A::Ticket: Result=Jobs.Trade(D::Ticket); break;
        case A::Rod: Result=Jobs.Trade(D::Rod); break;
        case A::Bait: Result=Jobs.Trade(D::Bait); break;
        case A::SellFish:
            if (!Index)
            {
                for (int I:{21,22,24,25})
                    if (Life->Items.Count(JiangAn::FHomeSystem::Exhibit(I)->Key)) { Index=I; break; }
                // Selling is always an explicit choice, including rare catches.
                if (!Index) { PierNote=TEXT("没有可出售的鱼"); return; }
                PierNote=TEXT("点鱼名出售一条，留在背包可带回家");
                return;
            }
            Result=Jobs.Trade(D::Sell,Index); break;
        default: return;
        }
    }
    else return;
    PierNote=Result.Message;
    if (Result.Ok) Record(TEXT("东翼钓场  ·  ")+PierNote);
}
