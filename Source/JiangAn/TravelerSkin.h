#pragma once
#include "CoreMinimal.h"

using FStagePart=TFunctionRef<void(int32,uint32,FVector,FVector,FRotator,USceneComponent*)>;

// Joint nodes are owned by the pawn. The same joints serve the street and portrait view.
struct FTravelerSkin
{
    void Build(USceneComponent& Body,USceneComponent& Left,USceneComponent& Right,FStagePart Mesh);
    void Stride(float Phase,float Amplitude);
private:
    struct FLimb
    {
        TWeakObjectPtr<USceneComponent> Hip,Knee,Shoulder,Elbow;
    };
    FLimb Legs[2];
};
