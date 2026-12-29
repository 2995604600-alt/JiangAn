#pragma once
#include "CoreMinimal.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;

// Visual state only. The life session owns date, weather and reputation.
struct FChongqing
{
    int32 Stage() const { return District; }
    void Enter(int32 Next);
    void Light(UDirectionalLightComponent& Sun,UExponentialHeightFogComponent& Mist,float Hour,bool Wet);
private:
    int32 District=0;
};
