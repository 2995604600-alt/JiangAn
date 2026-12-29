#include "Chongqing.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"

void FChongqing::Enter(int32 Next) { District=Next; }
void FChongqing::Light(UDirectionalLightComponent& Sun,UExponentialHeightFogComponent& Mist,float Hour,bool Wet)
{
    const float Daylight=FMath::Clamp((20.f-Hour)/3.f,0.f,1.f);
    Sun.SetIntensity(1.4f+Daylight*4.6f);
    Sun.SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(.26f,.46f,1.f),FLinearColor(1,.83f,.65f),Daylight));
    Sun.SetWorldRotation(FRotator(-52+FMath::Abs(13-Hour)*2,-38+(Hour-13)*6,0));
    Mist.SetFogDensity(Wet?.065f:.035f);
}
