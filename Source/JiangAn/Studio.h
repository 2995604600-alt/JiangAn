#pragma once
#include "CoreMinimal.h"

struct FStudio
{
    int32 StudioPose=0;
    float StudioCycle=0;
    void Pose(int32 Index);
    void Step(float Seconds);
    void MatchReference();
};
