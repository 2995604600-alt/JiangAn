#include "RiverMode.h"
#include "QuayStops.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace Quay;

TArray<int32> AQuayWalker::Available() const
{
    TArray<int32> Result;
    if (DecorTab==1)
    {
        for (int Id=1;Id<=(UnitOf(Room)==29?21:20);++Id) Result.Add(Id);
    }
    else if (DecorTab==2)
    {
        for (int Code=1;Code<=Life->Home.LastCode;++Code)
            if (Life->Items.Count(Life->Home.Exhibit(Code)->Key)) Result.Add(Code);
    }
    return Result;
}

void AQuayWalker::Decorate(EQuayAction Action,int32 Index)
{
    using A=EQuayAction;
    using P=EQuayPanel;
    auto& H=Life->Home;
    if (Panel==P::Action && Nearby()==Chen && (Action==A::Invite || Action==A::Dine))
    {
        Inform((Action==A::Invite?H.Invite():H.Dine()).Message);
        Show(P::Street);
        return;
    }
    if (Nearby()==Bazaar)
    {
        if (Action==A::Outing && Panel==P::Action) Show(P::Outing);
        else if (Panel==P::Outing && (Action==A::Movie || Action==A::Photo))
            Inform((Action==A::Movie?H.Watch(Index/10,Index%10):H.Photograph(Index)).Message);
        return;
    }
    if (!IsHome(Room)) return;
    const int R=UnitOf(Room);
    auto NextSlot=[&] {
        ShelfSlot=1;
        for (int I=1;I<=H.Slots(R);++I) if (!H.At(R,I)) { ShelfSlot=I; break; }
    };
    if (Action==A::Decor && Index>=0 && Index<3)
    {
        DecorTab=Index;
        DecorPage=0;
        PartId=0;
        if (!DecorTab && H.Level(R)<3) PartId=H.Level(R)+1;
        NextSlot();
        Show(P::Decor);
        NoticeTime=0;
        return;
    }
    if (Panel!=P::Decor) return;
    const int PerPage=DecorTab==1?8:4;
    if (Action==A::SelectPart)
    {
        if (DecorTab?Available().Contains(Index):Index>H.Level(R) && Index<=3) PartId=Index;
        return;
    }
    if (Action==A::SelectSlot && Index>=1 && Index<=H.Slots(R)) { ShelfSlot=Index; return; }
    if (Action==A::DecorPage)
    {
        const int Page=DecorPage+Index;
        if (Page>=0 && Page*PerPage<Available().Num()) { DecorPage=Page; PartId=0; }
        return;
    }
    if (Action==A::Style)
    {
        if (H.ChooseStyle(R,Index)) { Furnish(); Inform(TEXT("已切换配色，家具与加成不变")); }
        return;
    }
    JiangAn::FItemResult Result{false,TEXT("")};
    if (Action==A::TakeBack && DecorTab==2) Result=H.Collect(R,ShelfSlot);
    else if (Action==A::ApplyPart && PartId)
    {
        if (DecorTab==0) Result=H.Upgrade(R,PartId);
        else if (DecorTab==1)
        {
            const int State=H.Status(R,PartId);
            Result=State?H.Arrange(R,PartId,State==1):H.Buy(R,PartId);
        }
        else Result=H.Display(R,PartId,ShelfSlot);
    }
    else return;
    if (Result.Ok)
    {
        if (!DecorTab) PartId=0;
        if (DecorTab==2)
        {
            const auto List=Available();
            if (!List.Contains(PartId)) PartId=0;
            DecorPage=FMath::Min(DecorPage,FMath::Max(0,List.Num()-1)/PerPage);
            if (Action!=A::TakeBack) NextSlot();
        }
        Furnish();
    }
    Inform(Result.Message);
}

// Rebuild only the currently visible interior. Fixed perimeter positions keep
// the central aisle accessible even in the 400 cm house.
void AQuayWalker::Furnish()
{
    if (Contents) { Contents->Destroy(); Contents=nullptr; }
    ClockStamp=-1;
    if (!IsHome(Room)) return;
    const auto& H=Life->Home;
    const int R=UnitOf(Room);
    const bool Upper=Room==Terrace;
    const auto Has=[&](int Id){return H.Placed(R,Id);};
    const double D=R==27?200.:R==28?225.:250., W=R==27?200.:225.;
    const double Back=D-58,Right=W-47;
    const uint32 Woods[]={0x92502e,0x7d3831,0x68737a,0x542d22};
    const uint32 Fabrics[]={0x327f79,0x185442,0x90abbc,0xc18435};
    const uint32 Wood=Woods[H.Style(R)],Textile=Fabrics[H.Style(R)];
    constexpr uint32 Cream=0xffebc6,Brass=0xe3a54c,Dark=0x293b48,Red=0xc8533e;
    Contents=GetWorld()->SpawnActor<AActor>();
    auto* Base=NewObject<USceneComponent>(Contents);
    Contents->SetRootComponent(Base);
    Base->RegisterComponent();
    Contents->SetActorLocation(Origin(Room));
    const bool Lounge=Upper || R!=29;
    AisleMin=FVector2D(-D+(Lounge && (Has(2) || Has(3) || Has(6))?97.:Has(9)?90.:52.),
        -W+(Lounge && Has(12)?162.:Lounge && Has(11)?108.:R==29 && !Upper?100.:86.));
    AisleMax=FVector2D(D-((!Upper && (H.Level(R) || Has(4) || Has(7))) || (Lounge && Has(8))?120.:65.),
        W-(!Upper && Has(1)?118.:Room==28 || Upper?93.:78.));
    SetActorLocation(BoundPoint(GetActorLocation()));
    TMap<uint64,UInstancedStaticMeshComponent*> All;
    auto Piece=[&](uint32 Color,double X,double Y,double Z,double A,double B,double C,int Shape=0,FRotator Rot=FRotator::ZeroRotator)
    {
        auto*& Mesh=All.FindOrAdd(uint64(Color)*4+Shape);
        if (!Mesh)
        {
            Mesh=NewObject<UInstancedStaticMeshComponent>(Contents);
            Mesh->SetupAttachment(Base);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetStaticMesh(Shapes[Shape]);
            Mesh->RegisterComponent();
            auto* Mat=Mesh->CreateDynamicMaterialInstance(0,Surface);
            if (Mat) Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(Color>>16,Color>>8,Color)));
        }
        Mesh->AddInstance(FTransform(Rot,FVector(X,Y,Z),FVector(A,B,C)/100.));
    };
    if (H.Level(R))
    {
        for (int I=0;I<18;++I) Piece(I%2?Wood:0x915939,-D+(I+.5)*D/9,0,.4,D/9-.7,2*W-15,1);
        Piece(Textile,D-14,0,51,5,2*W-30,98);
        Piece(Brass,D-18,0,102,6,2*W-32,4);
    }
    auto Drawers=[&](double X,double Y,double Height,double Width)
    {
        Piece(Wood,X,Y,Height*.5,44,Width,Height);
        for (int I=0;I<3;++I)
        {
            const double Z=Height*(.18+.32*I);
            Piece(Textile,X-23,Y,Z,3,Width-5,Height*.28);
            Piece(Brass,X-26,Y,Z,3,15,3);
        }
    };
    if (Upper || R!=29)
    {
        const double Side=-(W-39);
        if (Has(11))
        {
            Piece(Textile,-40,Side,27,141,63,45);
            Piece(Textile,-40,Side-23,61,142,19,64);
            for (int Sign:{-1,1})
            {
                Piece(Cream,-40+Sign*29,Side+5,48,54,47,14);
                Piece(Textile,-40+Sign*66,Side,42,12,65,42);
            }
        }
        if (Has(12))
        {
            Piece(Wood,-43,Side+76,35,95,40,7);
            for (int I:{-1,1}) Piece(Brass,-43+I*39,Side+76,18,6,33,36);
        }
        if (Has(15))
        {
            Piece(Brass,36,-W+8,170,91,6,83);
            Piece(Cream,36,-W+12,170,81,4,74);
            Piece(Red,49,-W+15,181,28,3,28,1);
            for (int I=-3;I<=3;++I) Piece(Textile,36+I*11,-W+16,147,11,4,11+(I*I%5)*5);
        }
        if (Has(5)) Drawers(77,Side,147,58);
        if (Has(6))
        {
            Drawers(-D+34,Side,52,59);
            for (int I=-3;I<=3;++I)
                Piece(I%2?Red:Brass,-D+34,Side+7*I,64,23,6,24+I*2);
        }
        if (Has(8))
        {
            Piece(Cream,D-51,Side,40,52,53,80);
            Piece(Dark,D-78,Side,37,4,38,38,1);
            Piece(Brass,D-78,Side+12,70,4,10,8);
        }
        if (Has(2))
        {
            Piece(Wood,-D+36,83,63,56,76,6);
            Piece(Brass,-D+36,83,32,12,12,62,2);
        }
        if (Has(3))
            for (int Sign:{-1,1})
            {
                Piece(Wood,-D+36,83+Sign*56,21,34,32,42);
                Piece(Textile,-D+36,83+Sign*56,44,35,34,5);
            }
    }
    if (Upper) return;
    if (H.Level(R)) Drawers(Back,0,66,64);
    if (Has(4))
    {
        Piece(Dark,Back,0,71,48,67,7);
        for (int Sign:{-1,1}) Piece(Brass,Back,Sign*16,76,22,22,3,2);
        if (!H.Level(R)) Piece(Wood,Back,0,33,45,64,66);
    }
    if (Has(7))
    {
        Piece(Cream,D-50,Right,69,55,54,138);
        Piece(Dark,D-78,Right,86,3,54,4);
        Piece(Brass,D-80,Right-16,65,4,4,27);
    }
    if (Has(1))
    {
        Piece(Wood,-30,Right,23,168,78,38);
        Piece(Cream,-30,Right,46,166,76,14);
        Piece(Textile,-57,Right,55,109,77,10);
        Piece(Brass,-18,Right,61,6,76,2);
        Piece(Cream,26,Right,58,38,64,13,1);
        Piece(Wood,56,Right,45,9,81,84);
    }
    if (Has(9)) Drawers(-D+33,-87,46,50);
    if (Has(10))
    {
        Piece(Brass,104,Right,63,5,5,125,2);
        Piece(Brass,104,Right,5,32,32,8,2);
        Piece(0xffcb6a,104,Right,126,35,35,39,2);
    }
    if (Has(13))
        for (int Sign:{-1,1})
            for (int I=0;I<6;++I) Piece(I%2?Textile:Wood,D-33,Sign*(99+7*I),181,9,7,139);
    if (Has(14))
    {
        Piece(Brass,0,0,1.6,209,161,1);
        Piece(Textile,0,0,2.3,201,153,.8);
        for (int I:{-1,1}) Piece(Cream,89*I,0,3,3,140,.8);
    }
    if (Has(20))
    {
        ClockStamp=2*Life->Snapshot().Meta.Hour+Life->Snapshot().Progress.HalfHour;
        Piece(Brass,D-47,0,242,6,43,43,1);
        Piece(Cream,D-50,0,242,4,38,38,1);
        for (int I:{0,1})
        {
            const double A=PI*(I?Life->Snapshot().Progress.HalfHour:Life->Snapshot().Meta.Hour/6.);
            const double Len=I?16.:11.;
            Piece(Dark,D-53,Len*.5*FMath::Sin(A),242+Len*.5*FMath::Cos(A),2,2,Len,0,FRotator(0,0,A*180/PI));
        }
    }
    for (int I=0;I<2;++I)
    {
        if (!Has(I?21:16)) continue;
        const double Y=I?87:-87;
        Piece(Dark,Back+14,Y,72,6,93,142);
        for (int Side:{-1,1}) Piece(Wood,Back,Y+Side*45,72,38,5,144);
        for (int J=0;J<4;++J) Piece(Wood,Back,Y,7+J*45,39,94,6);
        for (int J=0;J<6;++J)
        {
            const int Code=H.At(R,I*6+J+1);
            if (!Code) continue;
            const double B=Y+(J%2?21:-21),Z=100-45*(J/2);
            constexpr uint32 Palette[]={0xeeb449,0x62b6b0,0xeb7a62,0xc399d2,0xcad069,0xffe9bb};
            const uint32 Tint=Palette[(Code-1)%6];
            if (Code<=10)
            {
                Piece(Brass,Back-7,B,Z+13,6,31,26);
                Piece(Tint,Back-11,B,Z+13,3,25,21);
                Piece(Cream,Back-13,B,Z+16,2,10,10,1);
            }
            else if (Code<=16)
            {
                Piece(Cream,Back,B,Z+7,15,15,16,2);
                for (int K=-1;K<=1;++K) Piece(Tint,Back,B+7*K,Z+22-K*K*4,14,14,14,1);
            }
            else if (Code<=20)
            {
                Piece(Tint,Back,B,Z+15,19,12,30);
                Piece(Brass,Back-10,B,Z+21,2,11,3);
            }
            else Piece(Tint,Back,B,Z+14,19,26,25,1);
        }
    }
    if (Has(17) || Has(18) || Has(19))
    {
        Piece(Wood,Back,0,104,43,72,5);
        if (Has(17)) Piece(0x52a79b,Back,-25,121,16,16,29,1);
        if (Has(18)) { Piece(0x287693,Back,0,117,28,29,21); Piece(Brass,Back,0,130,31,31,5); }
        if (Has(19)) { Piece(Brass,Back,25,120,5,17,28); Piece(Cream,Back-3,25,120,2,12,23); }
    }
}
