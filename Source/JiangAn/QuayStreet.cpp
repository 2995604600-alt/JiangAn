#include "RiverMode.h"
#include "QuayStops.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

void AQuayWalker::Street()
{
    // One stationary anchor per play world. Only the travelling figure follows the pawn.
    auto* Anchor=GetWorld()->SpawnActor<AActor>();
    auto* Ground=NewObject<USceneComponent>(Anchor);
    Anchor->SetRootComponent(Ground);
    Ground->RegisterComponent();
    Sun=NewObject<UDirectionalLightComponent>(Anchor);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->RegisterComponent();
    auto* Fill=NewObject<UDirectionalLightComponent>(Anchor);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetWorldRotation(FRotator(-42,165,0));
    Fill->SetIntensity(1.65f);
    Fill->SetLightColor(FLinearColor(.69f,.84f,1));
    Fill->SetCastShadows(false);
    Fill->RegisterComponent();
    auto* Bounce=NewObject<UDirectionalLightComponent>(Anchor);
    Bounce->SetMobility(EComponentMobility::Movable);
    Bounce->SetWorldRotation(FRotator(-28,22,0));
    Bounce->SetIntensity(2.1f);
    Bounce->SetLightColor(FLinearColor(.84f,.91f,1));
    Bounce->SetCastShadows(false);
    Bounce->RegisterComponent();
    auto* Fog=NewObject<UExponentialHeightFogComponent>(Anchor);
    Fog->SetFogDensity(.035f);
    Fog->SetFogInscatteringColor(FLinearColor(.35f,.62f,.74f));
    Fog->RegisterComponent();

    TMap<FString,UInstancedStaticMeshComponent*> Batches;
    auto Part=[&](int32 Shape,uint32 RGB,FVector P,FVector Size,FRotator R=FRotator::ZeroRotator,USceneComponent* Parent=nullptr)
    {
        if (!Parent) Parent=Ground;
        const FString Key=FString::Printf(TEXT("%s_%d_%u"),*Parent->GetName(),Shape,RGB);
        auto*& C=Batches.FindOrAdd(Key);
        if (!C)
        {
            C=NewObject<UInstancedStaticMeshComponent>(Parent->GetOwner());
            C->SetupAttachment(Parent);
            C->SetMobility(EComponentMobility::Movable);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetStaticMesh(Shapes[Shape]);
            C->RegisterComponent();
            auto* Material=C->CreateDynamicMaterialInstance(0,Surface);
            if (Material)
                Material->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(RGB>>16,(RGB>>8)&255,RGB&255)));
        }
        C->AddInstance(FTransform(R,P,Size/100.));
    };
    const uint32 Ink=0x293845, Jade=0x21655d, Timber=0x774239, Paper=0xffe7b3, Red=0xc44b34;
    Part(0,0x438993,{-4000,0,-133},{7200,24000,80});
    Part(0,0x726965,{0,0,-118},{800,3600,220});
    Part(0,0x867868,{850,0,-100},{1000,3600,198});
    for (int J=-9;J<=9;++J)
        for (int I=-2;I<=2;++I)
            Part(0,(I+J)%2?0xd4c6af:0xcbbfa9,{I*154.,J*180.,-6},{152,178,12});
    for (int Side : {-1,1}) Part(0,0xb09979,{Side*286.,0,1},{16,3410,3});
    for (int J=-10;J<=10;++J)
    {
        Part(0,Ink,{-354,J*170.,56},{15,15,112});
        Part(1,Paper,{-354,J*170.,116},{22,22,18});
        for (double H : {48.,96.}) Part(0,Timber,{-354,J*170.,H},{9,175,7});
    }
    // Pop-up counters stand beyond the walkway, leaving both ends clear.
    const double MarketY=-1240;
    for (int J=-1; J<=1; ++J)
    {
        const double Y=MarketY+J*154.;
        const uint32 Color=J==0?Jade:Red;
        Part(0,Timber,{-343,Y,43},{69,146,86});
        Part(0,Paper,{-342,Y,87},{78,150,8});
        for (double Edge:{-69.,69.}) Part(0,Timber,{-364,Y+Edge,154},{6,6,171});
        for (int N=-3;N<=3;++N)
        {
            const double At=Y+N*21.;
            Part(0,N%2?Paper:Color,{-340,At,230},{134,21,7},FRotator(-9,0,0));
            Part(0,N%2?Paper:Color,{-274,At,210},{5,21,21});
            Part(0,Color,{-307,At,61},{5,20,39});
            Part(J==0?0:1,N%2?0xed9c45:0x87ba70,{-331,At,103},{24,18,24});
        }
    }
    // Terraced silhouettes, ripples, stone piers and a moored skiff.
    FRandomStream Rand(427);
    for (int I=-12;I<=12;++I)
    {
        double H=Rand.FRandRange(460,1550);
        Part(0,I%2?0x7b9594:0x73908d,{1650,I*430.,H*.5-30},{740,424,H});
        Part(1,0x527875,{2700,I*880.,0},{2800,2300,H*2.4});
        Part(1,0x567779,{-5500,I*820.,-100},{3000,2800,H*1.8});
        for (int K=0;K<6;++K)
            Part(0,0x93c6b8,{-Rand.FRandRange(520,3650),I*295.+Rand.FRandRange(-130,130),-92},{8,Rand.FRandRange(45,230),2});
    }
    for (int Side : {-1,1})
    {
        Part(0,0x69797d,{-1000,Side*2400.,72},{4200,420,90});
        for (int K=0;K<6;++K) Part(0,0x576970,{700.-K*650.,Side*2400.,-55},{110,260,220});
    }
    Part(1,Timber,{-715,-580,-60},{224,670,96});
    Part(0,Paper,{-715,-560,-7},{148,320,38});
    Part(0,Jade,{-715,-560,46},{170,282,28});
    for (int A : {-1,1}) for (int B : {-1,1}) Part(0,Ink,{-715.+A*58,-560.+B*117,25},{8,8,64});

    for (int I=-2;I<=2;++I)
    {
        double Y=I*605.;
        uint32 Accent=I==-2?0x365674:I==0?Red:I==2?Jade:Timber;
        Part(0,I%2?0xddb987:0xf4dcb5,{735,Y,320},{680,590,640});
        for (int J=-2;J<=2;++J)
        {
            Part(0,Timber,{390,Y+J*135,305},{18,16,610});
            if (J!=2) for (double Z : {145.,454.})
            {
                Part(0,Ink,{382,Y+J*135+67,Z},{16,116,195});
                Part(0,Z>300?0xd1a76e:0x624a39,{370,Y+J*135+67,Z},{10,96,164});
                Part(0,Timber,{360,Y+J*135+67,Z},{12,9,171});
                Part(0,Timber,{360,Y+J*135+67,Z+25},{12,104,10});
            }
        }
        for (double Z : {313.,630.})
        {
            Part(0,Ink,{430,Y,Z},{360,603,30},FRotator(14,0,0));
            Part(0,Accent,{358,Y,Z-38},{22,578,40});
            for (int K=-9;K<=9;++K) Part(0,0x47505a,{430,Y+K*32,Z+18},{367,6,9},FRotator(14,0,0));
        }
        if (I==-1 || I==1)
        {
            const bool Books=I==1;
            const uint32 Band=Books?0x206454:0x375d86;
            Part(0,Ink,{360,Y,117},{12,179,234});
            Part(0,Band,{352,Y,114},{7,161,223});
            for (int Sign : {-1,1})
            {
                Part(0,0xa3cfc1,{347,Y+Sign*39,147},{6,60,124});
                Part(0,Timber,{342,Y+Sign*39,152},{8,66,7});
                Part(1,0xefbd60,{340,Y+Sign*11,91},{8,9,9});
            }
            Part(0,Band,{326,Y,251},{24,207,58});
            if (Books)
            {
                for (int K=-4;K<5;++K)
                    Part(0,K%2?0xeabe6d:Paper,{311,Y+K*12,251},{5,8,31.-FMath::Abs(K)*2},FRotator(0,0,K>2?16:0));
            }
            else
            {
                Part(0,Paper,{311,Y,251},{5,136,7});
                for (int Sign : {-1,1}) for (int J=0;J<2;++J)
                    Part(0,Paper,{311,Y+Sign*(42.+J*14),251},{5,10,37.-J*11});
            }
        }
        if (I%2==0)
        {
            Part(0,Accent,{335,Y,227},{20,266,61});
            for (int J=-2;J<=2;++J) Part(0,Paper,{322,Y+J*48,221},{7,3,45});
            for (int Sign : {-1,1})
            {
                double L=Y+Sign*207;
                Part(2,Ink,{285,L,251},{7,7,78});
                Part(1,Red,{285,L,204},{47,47,65});
                Part(2,0xe3a149,{285,L,168},{6,6,28});
                auto* Lamp=NewObject<UPointLightComponent>(Anchor);
                Lamp->SetMobility(EComponentMobility::Movable);
                Lamp->SetWorldLocation(FVector(225,L,192));
                Lamp->SetLightColor(FLinearColor(1,.45f,.14f));
                Lamp->SetIntensity(7100);
                Lamp->SetAttenuationRadius(410);
                Lamp->SetCastShadows(false);
                Lamp->RegisterComponent();
            }
        }
    }
    for (double Y : {-1550.,-75.,845.,1550.})
    {
        Part(2,Timber,{-343,Y,42},{24,24,84});
        for (int I=-1;I<=1;++I) Part(1,I?0x53835d:0x83a460,{-366.,Y+I*62,99.-FMath::Abs(I)*20},{116,140,106});
    }
    for (int J=0;J<3;++J) Part(0,0xb97d47,{374,-1470.+J*99,45},{82,90,90});
    // Open-front rooms. Props sit beyond the walking rectangle used by RoomFloor.
    for (const int32 RoomId : {int32(Quay::Gym),int32(Quay::Books),27,28,29,Quay::Terrace})
    {
        const bool Library=RoomId==Quay::Books;
        const FVector Center=Quay::Origin(RoomId);
        const bool House=Quay::IsHome(RoomId);
        const double X=House?(RoomId==27?200.:RoomId==28?225.:250.):Library?150:265;
        const double Y=House?(RoomId==27?200.:225.):Library?175:320;
        const uint32 Oak=0x90543a, Honey=0xd79754, Green=0x21685e, Sand=0xffe4aa;
        auto Piece=[&](int Shape,uint32 C,double A,double B,double H,double D,double W,double Height,FRotator R=FRotator::ZeroRotator)
        {
            Part(Shape,C,Center+FVector(A,B,H),FVector(D,W,Height),R);
        };
        auto Box=[&](uint32 Color,double A,double B,double H,double D,double W,double Height)
        { Piece(0,Color,A,B,H,D,W,Height); };
        auto Glow=[&](double A,double B,double H)
        {
            auto* Light=NewObject<UPointLightComponent>(Anchor);
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetWorldLocation(Center+FVector(A,B,H));
            Light->SetIntensity(4800);
            Light->SetAttenuationRadius(375);
            Light->SetLightColor(FLinearColor(1,.69f,.35f));
            Light->SetCastShadows(false);
            Light->RegisterComponent();
        };
        Box(0x233541,0,0,-36,7600,4850,18);
        Box(Oak,0,0,-10,2*X+8,2*Y+8,18);
        for (int I=0;I<20;++I)
            Box(Library?(I%3?0xcb945f:0xdca96f):(I%2?0x989c95:0x929b97),
                -X+(I+.5)*X/10,0,-1,X/10-.45,2*Y,2);
        Box(Library?0xf5cc94:0xd9deca,X+5,0,141,10,2*Y,282);
        Box(Library?Green:0x226079,X-1,0,53,4,2*Y,106);
        for (double Z : {10.,106.,265.}) Box(Oak,X-4,0,Z,9,2*Y,8);
        for (int Side : {-1,1})
        {
            const double B=Y*Side;
            Box(Library?0xeed5a4:0xccc5ae,47,B,125,2*X-94,9,250);
            Box(Oak,47,B,252,2*X-87,13,9);
            Box(Oak,-X+94,B,125,9,12,250);
            Box(Oak,-X+45,B,17,92,12,34);
            Box(Green,X-18,B*.88,195,22,24,90);
            Piece(1,0xffc966,X-34,B*.88,206,16,22,26);
            Glow(X-72,B*.82,190);
        }
        // Slatted high window with the skyline and river in different depths.
        const double Width=Library?135:238;
        Box(Ink,X-8,0,183,9,Width+18,126);
        Box(0x89cbd4,X-14,0,183,5,Width,113);
        Piece(1,Sand,X-17,Width*.22,209,3,34,34);
        for (int I=-5;I<=5;++I)
        {
            double Ht=17.+((I+7)*23)%47;
            Box(I%2?0x577a7a:0x729a92,X-19,I*Width/11,136+Ht*.5,3,Width/11,Ht);
        }
        Box(0x4197a2,X-21,0,134,4,Width,15);
        for (int I : {-1,1}) Box(Oak,X-24,I*Width*.245,183,6,5,114);
        Box(Honey,X-22,0,121,20,Width+24,6);
        Box(Oak,X-22,0,237,16,Width+18,9);
        if (House)
        {
            const bool Yard=RoomId==28, Upper=RoomId==Quay::Terrace;
            const uint32 Tone=RoomId==27?0xb96039:Yard?0x427455:0x29516c;
            // Bare shell, not placed furniture. Keep circulation on both floors.
            Box(Tone,X-7,0,48,6,2*Y,84);
            for (int Side:{-1,1})
            {
                Box(Oak,X-15,Side*(Y-33),131,18,17,261);
                Box(Tone,X-25,Side*(Y-50),160,11,44,156);
                Box(Honey,X-32,Side*(Y-50),105,8,47,7);
                Box(Oak,0,Side*Y,20,2*X,14,26);
            }
            Box(Tone,-X+36,0,1.5,66,122,3);
            for (int J=-3;J<=3;++J) Box(Sand,-X+36,14.*J,3.5,46,2,1);
            if (Yard || Upper)
            {
                for (int I=-4;I<=4;++I)
                    Box(Upper?0xb67842:0x83a464,I*38.,Y+52,0,37,100,8);
                for (int I=-2;I<=2;++I)
                    Box(Timber,84.*I,Y+103,36,8,8,83);
                Box(Honey,0,Y+103,79,345,10,9);
                for (int I=-1;I<=1;++I)
                {
                    const double A=I*108.;
                    Box(Timber,A,Y-32,19,88,49,38);
                    for (int J=-2;J<=2;++J)
                        Piece(1,J%2?0x508849:0x87ad56,A+J*15,Y-32,48,25,35,32);
                }
            }
            if (RoomId==29)
            {
                for (int I=0;I<9;++I)
                    Box(I%2?Honey:Oak,164-I*32.,-Y+32,8+I*8.,32,64,16+I*16.);
                Box(Oak,36,-Y+65,145,305,6,8);
            }
            continue;
        }
        if (Library)
        {
            // Reading alcove, bindings and gold spine details.
            const uint32 Covers[]={0x9d3f32,0x245d59,0xc8853e,0x353e5b,0xe8c88c,0x6b4133};
            for (int Side : {-1,1})
            {
                double B=Side*148.;
                Box(Timber,42,B+Side*14,111,158,6,222);
                for (int J=0;J<=6;++J)
                {
                    double Z=9+34.*J;
                    Box(Oak,42,B,Z,160,36,4);
                    if (J==6) break;
                    for (int K=0;K<20;++K)
                    {
                        double A=-25+K*7.,Ht=20+((K*13+J*3)%11);
                        Box(Covers[(K+J*5)%6],A,B,Z+2+Ht/2.,6,22,Ht);
                        Box(Sand,A,B-Side*11.2,Z+Ht-3,5,1,1.6);
                    }
                }
                for (double A : {-37.,121.}) Box(Timber,A,B,110,6,36,219);
            }
            Box(0x27685d,-35,0,.7,180,204,1);
            for (int I : {-1,1})
            {
                Box(0xe6bd77,-35,I*93,1.4,164,2,1);
                Box(0xe6bd77,-35+I*82.,0,1.4,2,188,1);
                for (double A : {85.,125.}) Box(Oak,A,I*91.,36,8,8,72);
            }
            Box(Oak,105,0,73,62,206,8);
            Box(Honey,105,0,78,64,209,3);
            for (int I : {-1,1}) Piece(0,Paper,97,I*10,82,25,20,3,FRotator(0,0,6.*I));
            for (int I=0;I<3;++I) Box(Covers[I],105,65,82+5*I,28,37,5);
            Piece(2,Ink,102,-65,81,21,21,4);
            Piece(2,Honey,102,-65,101,3,3,38);
            Piece(1,Green,102,-65,122,31,39,18);
            Piece(1,Sand,102,-65,117,29,36,8);
            Glow(88,-65,114);
            Box(0x924733,-70,145,28,64,41,56);
            Piece(2,Paper,-70,145,68,34,34,25);
            for (int I=-2;I<=2;++I)
                Piece(1,0x46814a,-70+I*9,145,97-FMath::Abs(I)*4,15,21,54,FRotator(I*23,0,0));
        }
        else
        {
            // Weight rack, two sets of plates, training mat and hanging bag.
            Box(0x285766,-43,0,1,240,342,2);
            for (int Side : {-1,1})
            {
                Box(Paper,-43,Side*157.,2.3,211,3,1);
                Box(Paper,-43+Side*106.,0,2.3,3,317,1);
                const double B=Side*86.;
                Box(Ink,177,B,75,12,10,150);
                Box(Ink,177,B,6,87,20,11);
                Box(0x879caa,171,B,116,24,16,10);
                Box(Ink,177,Side*35.,25,17,11,50);
                for (int J=0;J<3;++J)
                    Piece(2,J==0?Red:Ink,167,Side*(107.+J*11.),128,64-J*8,64-J*8,10,FRotator(0,0,90));
            }
            Box(0xac5435,177,0,53,53,124,14);
            Piece(2,0xc0cacf,167,0,128,6,6,291,FRotator(0,0,90));
            Box(Ink,100,-280,134,18,18,268);
            Box(Ink,0,-280,263,218,20,13);
            Piece(2,Ink,-87,-280,231,6,6,62);
            Piece(2,Red,-87,-280,134,61,61,138);
            for (double Z : {71.,169.,195.}) Piece(2,Ink,-87,-280,Z,63,63,13);
            for (int J=0;J<4;++J)
            {
                double A=-132.+J*84;
                Piece(2,0x879caa,A,266,26,9,9,62,FRotator(0,0,90));
                for (int Side : {-1,1}) Piece(2,J%2?Ink:Green,A,266+Side*25.,26,48,48,18,FRotator(0,0,90));
            }
            Glow(-115,130,214);
        }
    }
    // Low planters frame the park entrance without blocking the camera.
    for (int Side : {-1,1})
    {
        const double Y=520+Side*134.;
        Part(0,Timber,{-331,Y,20},{48,138,40});
        Part(0,0xc68a50,{-331,Y,42},{52,142,6});
        for (int K=-3;K<=3;++K)
        {
            Part(1,0x437650,{-331,Y+K*18.,55},{43,30,28});
            Part(1,K%2?0xfb8e60:0xffdd92,{-323,Y+K*18.,73},{16,17,19});
        }
    }
    auto Figure=[&](bool Hero)
    {
        auto* Parent=Hero?Body.Get():Ground;
        FVector Base=Hero?FVector::ZeroVector:FVector(-278,-480,0);
        uint32 Coat=Hero?0xec9b32:0x336794;
        Part(1,Coat,Base+FVector(0,0,75),{54,65,78},{0,0,0},Parent);
        Part(1,0xf2b687,Base+FVector(0,0,132),{64,66,65},{0,0,0},Parent);
        Part(1,Ink,Base+FVector(0,0,151),{69,70,36},{0,0,0},Parent);
        Part(2,Hero?Red:0xd9ae66,Base+FVector(6,0,152),{Hero?70.:96.,Hero?70.:96.,7},{0,0,0},Parent);
        for (int Sign : {-1,1})
        {
            Part(1,Ink,Base+FVector(30,Sign*12,133),{5,6,8},{0,0,0},Parent);
            Part(1,Coat,Base+FVector(0,Sign*32,75),{20,20,53},{0,0,0},Parent);
            Part(1,0xffc19a,Base+FVector(0,Sign*32,50),{17,17,18},{0,0,0},Parent);
            auto* Leg=Hero?(Sign<0?LeftLeg.Get():RightLeg.Get()):Ground;
            const FVector Hip=Hero?FVector::ZeroVector:Base+FVector(0,Sign*12,52);
            Part(2,Ink,Hip+FVector(0,0,-22),{21,21,48},{0,0,0},Leg);
            Part(1,Timber,Hip+FVector(5,0,-44),{35,24,17},{0,0,0},Leg);
        }
        if (Hero) Part(0,Jade,{-26,0,79},{24,46,44},{0,0,0},Parent);
    };
    Figure(false);
    Figure(true);
}
