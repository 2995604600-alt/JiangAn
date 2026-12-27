#include "RiverMode.h"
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
