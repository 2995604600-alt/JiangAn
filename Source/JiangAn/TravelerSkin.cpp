#include "TravelerSkin.h"
#include "Components/SceneComponent.h"

void FTravelerSkin::Build(USceneComponent& Body,USceneComponent& Left,USceneComponent& Right,FStagePart Mesh)
{
    auto Joint=[](USceneComponent* Parent,FVector Position)
    {
        auto* Node=NewObject<USceneComponent>(Parent->GetOwner());
        Node->SetupAttachment(Parent);
        Node->SetRelativeLocation(Position);
        Node->RegisterComponent();
        return Node;
    };
    auto Piece=[&](uint32 Color,FVector Position,FVector Size,int Shape=1,FRotator Rot=FRotator::ZeroRotator,USceneComponent* Base=nullptr)
    {
        Mesh(Shape,Color,Position,Size,Rot,Base?Base:&Body);
    };
    constexpr uint32 Ochre=0xf2ad33,Hood=0xc47521,Pants=0x334254,Boot=0x513837,Leather=0x935438;
    constexpr uint32 Hair=0x322427,Face=0xf3b482,Eye=0x211d24,White=0xffefc9;
    // Raincoat, folded hood, linen shirt and cross-body satchel.
    Piece(Ochre,{0,0,88},{40,52,68});
    Piece(Ochre,{0,0,76},{39,51,39},2);
    Piece(Hood,{-13,0,112},{37,54,30});
    Piece(Ochre,{-14,0,114},{38,55,24});
    Piece(Face,{0,0,119},{19,19,18},2);
    Piece(Pants,{18,0,89},{6,13,49},0);
    Piece(White,{21,0,90},{1,1,43},0);
    for (int I=0;I<4;++I) Piece(White,{21,3,74.+10*I},{2,2,2});
    Piece(Leather,{21.4,0,89},{3,5,69},0,FRotator(0,0,34));
    Piece(Boot,{16,-23,64},{18,26,24},0);
    Piece(Leather,{22,-23,66},{10,27,20},0);
    Piece(White,{27.6,-23,65},{2,6,5},0);
    // Rounded hairline, fringe, ears and brows.
    Piece(Face,{1,0,141},{47,49,47});
    Piece(Hair,{-6,0,149},{44,53,43});
    Piece(Hair,{4,0,158},{47,54,26});
    Piece(Hair,{20,-7,155},{14,28,13},1,FRotator(0,0,-24));
    Piece(Hair,{18,13,155},{15,21,12},1,FRotator(0,0,25));
    Piece(Leather,{23,0,132},{1.5,8,1.4});
    for (int I=0;I<2;++I)
    {
        const double D=I?1.:-1.;
        Piece(Face,{1,23*D,139},{9,8,13});
        Piece(Eye,{22.8,8*D,141},{4,4,7});
        Piece(White,{24.3,8*D,142.4},{1.5,1.6,1.7});
        Piece(Hair,{21,8*D,147.8},{3,8,2},1,FRotator(0,0,-D*8));
        Piece(0xe48c6a,{19.3,14*D,136},{3,6,2.5});
        Piece(White,{19,10*D,105},{2,2,15},2);
        auto& Limb=Legs[I];
        auto* Hip=I?&Right:&Left;
        Hip->SetRelativeLocation({0,10*D,66});
        auto* Knee=Joint(Hip,{0,0,-30});
        auto* Arm=Joint(&Body,{0,25*D,107});
        auto* Elbow=Joint(Arm,{0,2*D,-23});
        Limb.Hip=Hip;
        Limb.Knee=Knee;
        Limb.Shoulder=Arm;
        Limb.Elbow=Elbow;
        Piece(Pants,{0,0,-14},{19,18,40},1,{},Hip);
        Piece(Pants,{0,0,-10},{17,16,34},1,{},Knee);
        Piece(Boot,{0,0,-22},{18,17,16},2,{},Knee);
        Piece(Leather,{0,0,-16},{19,18,4},2,{},Knee);
        Piece(Boot,{5,0,-28},{30,18,15},1,{},Knee);
        Piece(Eye,{5,0,-33},{29,18,6},1,{},Knee);
        Piece(Ochre,{0,D,-10},{17,16,36},1,{},Arm);
        Piece(Ochre,{0,0,-8},{15,15,30},1,{},Elbow);
        Piece(Hood,{0,0,-18},{14,14,6},2,{},Elbow);
        Piece(Face,{0,0,-25},{12,12,16},1,{},Elbow);
        Piece(Face,{4,-4*D,-24},{6,6,10},1,{},Elbow);
    }
    Stride(0,0);
}

void FTravelerSkin::Stride(float Phase,float Amplitude)
{
    const float Weight=FMath::Clamp(Amplitude/40.f,0.f,1.f);
    for (int I=0;I<2;++I)
    {
        auto& L=Legs[I];
        if (!L.Hip.IsValid() || !L.Knee.IsValid() || !L.Shoulder.IsValid() || !L.Elbow.IsValid()) continue;
        const float T=Phase+I*PI;
        const float Swing=Amplitude*FMath::Sin(T);
        const float Bend=FMath::Max(0.f,FMath::Cos(T))*Weight*60.f;
        L.Hip->SetRelativeRotation(FRotator(Swing+Bend*.42f,0,0));
        L.Knee->SetRelativeRotation(FRotator(-Bend,0,0));
        L.Shoulder->SetRelativeRotation(FRotator(-Swing*.84f-6,0,I?6:-6));
        L.Elbow->SetRelativeRotation(FRotator(13+Weight*34,0,0));
    }
}
