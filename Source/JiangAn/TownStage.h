#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Chongqing.h"
#include "PhotoStage.h"
#include "Studio.h"
#include "TownStage.generated.h"

UCLASS()
class ATownStage : public AActor
{
    GENERATED_BODY()
public:
    ATownStage();
    void EnterChongqing(int32 Stage);
    void EnterPhoto(int32 Who);
    void PhotoBackdrop(int32 Index);
    void PhotoCamera(float Yaw,float Zoom);
    void MatchReference();
    bool InStudio() const { return bStudio; }
    void ExitPhoto();
    FChongqing Community;
    FPhotoStage Photo;
    FStudio Studio;
private:
    bool bStudio=false;
};
