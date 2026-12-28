#include "RiverMode.h"
#include "Camera/CameraComponent.h"
#include "QuayStops.h"
#include "Core/DataTable.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace Quay;
namespace
{
constexpr int EndCm=JiangAn::FAssetSystem::RoadLength;
constexpr int MaxLane=JiangAn::FAssetSystem::LaneLimit;
constexpr uint32 Ink=0x213141, Sand=0xffe4a7, White=0xfff3d1, Brass=0xe5ab4a, Jade=0x238076;
const FVector Stage(28000,0,0);

// Longitudinal coordinate and lateral offset on the two bridges and riverside.
// Both geometry and navigation use this centreline. No free movement into shops.
struct FSpan
{
    FVector Point;
    double Yaw,Pitch;
    FSpan(double S,double Offset=0)
    {
        constexpr double Radius=510;
        double X,Y;
        if (S<2600) { X=-S; Y=-2400; Yaw=180; }
        else if (S<3400)
        {
            const double T=(S-2600)*UE_DOUBLE_PI/1600.;
            X=-2600-Radius*FMath::Sin(T);
            Y=-1890-Radius*FMath::Cos(T);
            Yaw=180-(S-2600)*90/800.;
        }
        else if (S<7180) { X=-3110; Y=S-5290; Yaw=90; }
        else if (S<7980)
        {
            const double T=(S-7180)*UE_DOUBLE_PI/1600.;
            X=-2600-Radius*FMath::Cos(T);
            Y=1890+Radius*FMath::Sin(T);
            Yaw=90-(S-7180)*90/800.;
        }
        else { X=S-EndCm; Y=2400; Yaw=0; }
        const double T=FMath::Min(S,EndCm-S);
        const double Rise=FMath::Clamp(T-3500.,0.,1000.)*.148;
        Pitch=(T>=3500 && T<4500)?(S<5290?8.42:-8.42):0;
        Point=FVector(X,Y,Rise)+FRotator(0,Yaw,0).RotateVector(FVector(0,Offset,0));
    }
};

struct FKit
{
    AActor* Owner;
    TMap<uint64,UInstancedStaticMeshComponent*> Groups;
    const TArray<TObjectPtr<UStaticMesh>>& Shapes;
    UMaterialInterface* Surface;
    FKit(UWorld* World,const TArray<TObjectPtr<UStaticMesh>>& In,UMaterialInterface* Mat):
        Owner(World->SpawnActor<AActor>()),Shapes(In),Surface(Mat)
    {
        auto* Base=NewObject<USceneComponent>(Owner);
        Owner->SetRootComponent(Base);
        Base->RegisterComponent();
    }
    void Part(uint32 Tint,FVector Pos,FVector Size,int Shape=0,FRotator Rot=FRotator::ZeroRotator)
    {
        auto*& G=Groups.FindOrAdd(uint64(Tint)*4+Shape);
        if (!G)
        {
            G=NewObject<UInstancedStaticMeshComponent>(Owner);
            G->SetupAttachment(Owner->GetRootComponent());
            G->SetMobility(EComponentMobility::Movable);
            G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            G->SetStaticMesh(Shapes[Shape]);
            G->RegisterComponent();
            if (auto* M=G->CreateDynamicMaterialInstance(0,Surface))
                M->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(Tint>>16,Tint>>8,Tint)));
        }
        G->AddInstance(FTransform(Rot,Pos,Size/100.));
    }
};
}

void AQuayWalker::BuildRoad()
{
    FKit K(GetWorld(),Shapes,Surface);
    for (int I=-200;I<=EndCm+200;I+=40)
    {
        const FSpan S(I);
        const FRotator Rot(S.Pitch,S.Yaw,0);
        const bool Curve=(I>=2600 && I<=3400) || (I>=7180 && I<=7980);
        K.Part(S.Pitch==0?0x46535a:0x596461,S.Point-FVector(0,0,13),{Curve?69.:43.,600,26},0,Rot);
        if (I%160<80) K.Part(Sand,S.Point+FVector(0,0,1),{41,8,2},0,Rot);
        for (int Sign:{-1,1})
        {
            const FVector Edge=FSpan(I,Sign*290).Point;
            K.Part(0x899495,Edge+FVector(0,0,10),{Curve?68.:44.,24,24},0,Rot);
            K.Part(White,FSpan(I,Sign*242).Point+FVector(0,0,1),{Curve?65.:44.,6,2},0,Rot);
            if (I%200==0)
            {
                K.Part(Ink,Edge+FVector(0,0,46),{12,12,92});
                K.Part(Brass,Edge+FVector(0,0,96),{18,18,12});
            }
            K.Part(Jade,Edge+FVector(0,0,82),{Curve?67.:44.,9,10},0,Rot);
        }
        if (I%480==0) K.Part(0x556777,S.Point-FVector(0,0,174),{88,382,310},0,FRotator(0,S.Yaw,0));
    }
    K.Part(0x73826c,{-3560,0,-160},{1460,3900,310});
    for (int I=-5;I<=5;++I)
    {
        const double Ht=310.+((I+6)*179)%290;
        K.Part(I%2?0x9e6445:0xe3ad69,{-3900,330.*I,Ht*.5},{460,312,Ht});
        K.Part(Ink,{-3900,330.*I,Ht},{540,334,36});
        for (int J=-1;J<=1;++J)
            K.Part(Jade,{-3664,330.*I+J*88,Ht-120},{16,61,110});
        K.Part(0x724735,{-3530,330.*I,103},{24,22,212});
        K.Part(I%2?0x4d9b62:0x347b56,{-3530,330.*I,236},{134,140,177},1);
    }
    for (int Sign:{-1,1})
    {
        K.Part(0xae9671,{0,Sign*1950.,-30},{650,660,58});
        K.Part(0x415767,{250,Sign*2400.,-56},{100,600,110});
        for (int I=-2;I<=2;++I)
            K.Part(I%2?Brass:Ink,{230,Sign*2400.+I*100,30},{42,98,62});
        // The quay continues behind the barriers. Keep the chase camera clear above the bridge.
        K.Part(0x887967,{835,Sign*2480.,-85},{1130,1390,162});
        K.Part(0x716e60,{-20,Sign*2940.,-85},{600,480,159});
        for (int I=-2;I<=2;++I)
        {
            const double Y=Sign*2400.+I*214;
            K.Part(I%2?0xbcaa91:0xcabb9d,{535,Y,-4},{503,212,7});
            K.Part(Ink,{790,Y,21},{14,210,42});
            if (I)
            {
                K.Part(0x865537,{573,Y,53},{107,115,107});
                for (int J:{-1,1}) K.Part(Brass,{573,Y+J*37,53},{110,7,110});
            }
        }
        for (int Side:{-1,1})
        {
            const double Y=Sign*2400.+Side*310;
            K.Part(0xb54a36,{-1090,Y,278},{52,54,660});
            for (int J=-4;J<=4;++J)
            {
                if (!J) continue;
                const double DX=J*235.;
                K.Part(Sand,{-1090+DX*.5,Y,305},{FMath::Sqrt(DX*DX+490.*490.),7,7},0,
                    FVector(DX,0,-490).Rotation());
            }
        }
    }
    FKit Plinth(GetWorld(),Shapes,Surface);
    Showcase=Plinth.Owner;
    Showcase->SetActorLocation(Stage);
    Plinth.Part(0x193542,{0,0,-44},{4000,4000,60});
    Plinth.Part(Brass,{0,0,-10},{482,482,5},2);
    Plinth.Part(0x507370,{0,0,-5},{476,476,10},2);
    for (int I=0;I<48;++I)
    {
        const FRotator R(0,I*7.5,0);
        Plinth.Part(I%6?0x91b7a5:Sand,R.RotateVector(FVector(220,0,1)),{I%6?7.:16.,3,1},0,R);
    }
}

AActor* AQuayWalker::BuildModel(bool Car,int32 Id)
{
    FKit K(GetWorld(),Shapes,Surface);
    if (Car)
    {
        constexpr uint32 Paint[]={0xe9bf72,0x357c70,0xde5543,0x548ca9,0x9c563e,0xe2872f,0x343e55,0x344f61,0xc42d39};
        const uint32 Color=Paint[Id-1];
        const bool SUV=Id%3==2,Sport=Id%3==0;
        const double Top=Sport?108.:SUV?151.:130.,L=Id>6?182.:164.;
        const uint32 Glass=0x255060;
        K.Part(Ink,{0,0,37},{2*L,145,26});
        K.Part(Color,{0,0,64},{2*L,154,Sport?42.:57.});
        K.Part(Color,{4,0,84},{2*L-25,150,19});
        K.Part(Glass,{-22,0,(Top+84)/2},{SUV?205.:162.,131,Top-84});
        K.Part(Color,{-24,0,Top},{SUV?211.:154.,137,10});
        K.Part(Glass,{SUV?88.:63.,0,(Top+86)/2},{21,128,Top-80},0,FRotator(0,0,0));
        for (int Sign:{-1,1})
        {
            const double Y=Sign*68.;
            for (int J:{-1,1})
            {
                const double X=J*(L-52);
                K.Part(Ink,{X,Sign*73.,33},{66,66,23},2,FRotator(0,0,90));
                K.Part(0xb0c1bd,{X,Sign*86.,33},{41,41,4},2,FRotator(0,0,90));
                K.Part(Ink,{X,Sign*89.,33},{18,18,4},2,FRotator(0,0,90));
                K.Part(Color,{J*(SUV?100.:78.)-22,Y,(Top+88)/2},{8,6,Top-88});
            }
            K.Part(Color,{-24,Y,(Top+88)/2},{10,6,Top-88});
            K.Part(Ink,{54,Sign*83.,96},{18,23,13});
            K.Part(White,{L+1,Sign*53.,67},{8,34,14});
            K.Part(0xf04229,{-L-1,Sign*51.,66},{7,44,13});
            K.Part(Sand,{12,Sign*78.,77},{16,4,4});
            if (SUV) K.Part(Ink,{-28,Sign*54.,Top+9},{186,6,7});
        }
        K.Part(Ink,{L+1,0,55},{9,60,21});
        K.Part(Brass,{-L-2,0,55},{5,38,13});
        if (Sport)
        {
            for (int J:{-1,1}) K.Part(Ink,{-L+18,J*45.,94},{9,6,25});
            K.Part(Color,{-L+18,0,108},{24,168,7});
        }
        return K.Owner;
    }

    const bool Cat=Id>6;
    constexpr uint32 Coats[]={0xb16b37,0xe39b43,0xca6d34,0xebb25e,0x2c3740,0xa16242,
        0x8f8472,0xe28b32,0xf5d8ad,0x303941,0xdcb891,0xeae4d1};
    const uint32 Fur=Coats[Id-1],Mark=Id==11 || Id==12?0x4b3734:Id==9?0xbb6636:Fur;
    const double Leg=Id==2?10.:Cat?14.:20.;
    const double Head=Leg+25;
    for (int I:{-1,1}) for (int J:{-1,1})
    {
        K.Part(Fur,{I*16.,J*9.,Leg*.6},{11,11,Leg*1.32},1);
        K.Part(White,{I*16.+2,J*9.,4},{14,12,8},1);
    }
    K.Part(Fur,{0,0,Leg+7},{58,29,31},1);
    K.Part(White,{19,0,Leg+7},{24,28,27},1);
    K.Part(Mark,{22,0,Head},{36,38,35},1);
    K.Part(White,{36,0,Head-6},{Cat?12.:22.,21,16},1);
    K.Part(Ink,{Cat?42.:46.,0,Head-3},{6,8,5},1);
    for (int I:{-1,1})
    {
        if (Cat || Id==2 || Id==3 || Id==5)
        {
            K.Part(Id==9 && I<0?Ink:Mark,{20,I*12.,Head+14},{14,15,14},0,FRotator(0,0,I*43.));
            K.Part(0xeb9f90,{27,I*12.,Head+14},{2,8,9},0,FRotator(0,0,I*43.));
        }
        else K.Part(0x724637,{17,I*18.,Head+1},{18,10,29},1);
        K.Part(Ink,{37,I*9.,Head+2},{6,6,8},1);
        K.Part(White,{39.6,I*9.,Head+4},{2,2,2},1);
    }
    K.Part(0xc53e38,{21,0,Leg+14},{31,33,6},2);
    K.Part(Brass,{36,0,Leg+11},{6,7,7},1);
    K.Part(Fur,{-31,0,Leg+17},{11,11,34},1,FRotator(Cat?-17:-45,0,0));
    K.Part(White,{Cat?-35.:-41.,0,Leg+29},{12,12,12},1);
    if (Cat) for (int J=-1;J<=1;++J)
        K.Part(Id==9 && J>0?Ink:0x875540,{J*10.-5,0,Leg+13},{5,28,21},1);
    return K.Owner;
}
bool AQuayWalker::Raining() const
{
    // Weather is supplied by the world. A dry street remains the default.
    return Life->Snapshot().Assets.count("quay.rain")!=0;
}

bool AQuayWalker::AtVehicle() const
{
    const auto C=Life->Assets.Car();
    return bRoad && C.Row && FVector::Dist(GetActorLocation(),FSpan(C.Distance,C.Lane).Point)<=150.;
}

bool AQuayWalker::OnRamp() const { return bRoad && FSpan(RoadAt).Pitch!=0; }

void AQuayWalker::PlaceOnRoad()
{
    if (!bRoad) return;
    const FSpan Spot(RoadAt,RoadLane);
    SetActorLocation(Spot.Point);
    Body->SetRelativeRotation(FRotator(0,Spot.Yaw+(RoadSign<0?180:0),0));
    if (bDriving)
        Life->Assets.Park(FMath::RoundToInt(RoadAt),FMath::RoundToInt(RoadLane),RoadSign);
}

void AQuayWalker::TransferToStreet()
{
    if (bDriving || !bRoad) return;
    bRoad=false;
    RoadGoal=-1;
    RoadSpeed=0;
    bCargo=false;
    SetActorLocation(Stops[RoadAt<EndCm/2?Bazaar:Inn].Pos);
    Show(EQuayPanel::Street);
    Inform(TEXT("回到步道  ·  车辆仍在原地"));
}

void AQuayWalker::RoadTick(float Dt,double Forward,double Side)
{
    if (Forward || Side) { RoadGoal=-1; bCargo=false; }
    if (!Forward && !Side && RoadGoal<0 && !RoadSpeed) return;
    const double Top=340.*Life->Assets.Pace(bDriving,OnRamp(),Raining());
    const bool Auto=RoadGoal>=0;
    if (Auto)
    {
        if (FMath::Abs(RoadAt-RoadGoal)<1)
        {
            RoadAt=RoadGoal;
            RoadGoal=-1;
            RoadSpeed=0;
            PlaceOnRoad();
            return;
        }
        RoadSign=RoadGoal>RoadAt?1:-1;
        Forward=1;
    }
    RoadSpeed=FMath::FInterpConstantTo(RoadSpeed,Forward*Top,double(Dt),bDriving?900.:2600.);
    RoadSpeed=FMath::Clamp(RoadSpeed,-Top,Top);
    const double Delta=RoadSpeed*Dt*RoadSign;
    double Next=RoadAt+Delta;
    if (Auto && (Next-RoadGoal)*RoadSign>=0)
    {
        Next=RoadGoal;
        RoadSpeed=0;
        RoadGoal=-1;
    }
    if (!Auto && bDriving && (Next<0 || Next>EndCm) && FMath::Abs(RoadSpeed)>270.)
    {
        RoadAt=FMath::Clamp(Next,0.,double(EndCm));
        PlaceOnRoad();
        Life->Assets.Crash();
        Travel(EQuayAction::Board,0);
        Inform(FString::Printf(TEXT("撞到尽头的拦车墩，修理费 %d 元，明天才能开车"),JiangAn::FDataTable::Get().Rules().CarRepair));
        return;
    }
    RoadAt=FMath::Clamp(Next,0.,double(EndCm));
    const double Limit=bDriving?MaxLane:238.;
    RoadLane=FMath::Clamp(RoadLane+Side*RoadSign*Dt*(bDriving?190.:245.),-Limit,Limit);
    if (!bDriving)
    {
        const auto C=Life->Assets.Car();
        if (C.Row && FMath::Abs(RoadAt-C.Distance)<207 && FMath::Abs(RoadLane-C.Lane)<108)
            RoadLane=C.Lane+(C.Lane>0?-115:115);
        Phase+=FMath::Abs(Delta)*.035;
        const float Swing=FMath::Abs(Delta)<.001?0.f:25.f*FMath::Sin(Phase);
        LeftLeg->SetRelativeRotation(FRotator(Swing,0,0));
        RightLeg->SetRelativeRotation(FRotator(-Swing,0,0));
    }
    PlaceOnRoad();
}

void AQuayWalker::UpdateShowcase()
{
    const bool IsCar=TravelTab==0;
    const int Id=TravelTab==2?Life->Assets.Pet().Id:TravelPick;
    const int Code=IsCar?Id:-Id;
    if (Code!=PreviewCode)
    {
        if (DisplayModel) DisplayModel->Destroy();
        DisplayModel=Id?BuildModel(IsCar,Id):nullptr;
        PreviewCode=Code;
    }
    if (DisplayModel)
    {
        DisplayModel->SetActorLocation(Stage);
        DisplayModel->SetActorRotation(FRotator(0,132+16*FMath::Sin(GetWorld()->GetTimeSeconds()*.6),0));
    }
    const float Distance=IsCar?628.f:172.f;
    const FRotator Angle(-22,0,0);
    const FVector Target=Stage+FVector(0,Distance*.31,IsCar?73.:31.);
    View->SetWorldLocationAndRotation(Target-Distance*Angle.Vector(),Angle);
}

void AQuayWalker::UpdateTravel()
{
    const auto C=Life->Assets.Car();
    const auto P=Life->Assets.Pet();
    if (ShownCar!=C.Id)
    {
        if (Vehicle) Vehicle->Destroy();
        Vehicle=C.Row?BuildModel(true,C.Id):nullptr;
        ShownCar=C.Id;
    }
    if (Vehicle)
    {
        const FSpan S(C.Distance,C.Lane);
        Vehicle->SetActorLocationAndRotation(S.Point,FRotator(S.Pitch*C.Heading,S.Yaw+(C.Heading<0?180:0),0));
    }
    if (Body->IsVisible()==bDriving) Body->SetVisibility(!bDriving,true);
    if (ShownPet!=P.Id)
    {
        if (Buddy) Buddy->Destroy();
        Buddy=P.Row?BuildModel(false,P.Id):nullptr;
        ShownPet=P.Id;
    }
    if (!Buddy) return;
    const bool Following=P.Outside(Life->Snapshot().Meta.Hour,Raining(),IsBuilding(Room),bDriving);
    FVector To;
    const FVector Facing=Body->GetForwardVector();
    if (Following)
    {
        To=GetActorLocation()-Facing*87.;
        if (!bRoad)
        {
            // Keep a companion behind the player but out of their silhouette.
            const FVector Right=FRotator(0,Yaw,0).RotateVector(FVector::RightVector);
            const FVector Side(-Facing.Y,Facing.X,0);
            const FVector Here=GetActorLocation();
            double Best=-1.;
            for (double Shift:{0.,75.,-75.})
            {
                const FVector Spot=BoundPoint(Here-Facing*87.+Side*Shift);
                if (FVector::Dist2D(Spot,Here)<60) continue;
                const double Separation=FMath::Abs(FVector::DotProduct(Spot-Here,Right));
                if (Separation>Best) { Best=Separation; To=Spot; }
                if (Best>69.) break;
            }
            if (Best<0)
            {
                To=BoundPoint(Here+Side*84.);
                if (FVector::Dist2D(To,Here)<60) To=BoundPoint(Here-Side*84.);
            }
        }
    }
    else if (bDriving && P.Following && P.Mood && !Raining() && Life->Snapshot().Meta.Hour<23)
        To=FSpan(WaitAt,WaitLane).Point;
    else if (IsBuilding(Room) && !IsHome(Room) && P.Following && !Raining() && Life->Snapshot().Meta.Hour<23)
        To=Stops[Room].Pos+FVector(-44,55,0);
    else To=Stops[Inn].Pos+FVector(-51,71,0);
    const double T=GetWorld()->GetTimeSeconds();
    const bool Moving=Following && FVector::Dist2D(Buddy->GetActorLocation(),To)>2;
    FVector Pos=To;
    if (Following && FVector::Dist2D(To,Buddy->GetActorLocation())<140)
    {
        Pos=FMath::VInterpTo(Buddy->GetActorLocation(),To,GetWorld()->GetDeltaSeconds(),17);
        const double D=FVector::Dist2D(Pos,GetActorLocation());
        if (D<60 || D>120) Pos=To;
    }
    Pos.Z=To.Z+(Moving?2.5*FMath::Abs(FMath::Sin(T*14)):0);
    Buddy->SetActorLocationAndRotation(Pos,FRotator(0,Following?Facing.Rotation().Yaw:176,Moving?3*FMath::Sin(T*14):0));
}
