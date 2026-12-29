#pragma once
#include "CoreMinimal.h"
#include "TravelerSkin.h"

struct FPhotoStage
{
    int32 Who=0,Backdrop=0;
    // Keep even the widest shot within the pier and sky at the edges of the set.
    static constexpr float MaxYaw=25.f, MinZoom=.65f, MaxZoom=1.6f;
    float Yaw=0,Zoom=1;
    FVector Origin() const { return FVector(26000,Backdrop*6500.,0); }
    static void Build(FStagePart Mesh);
    void PhotoCamera(float Angle,float Scale);
    FTransform Camera(const FVector& Center) const;
};
