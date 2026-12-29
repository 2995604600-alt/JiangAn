#include "TownStage.h"
#include "Components/SceneComponent.h"

ATownStage::ATownStage()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("QuayRoot")));
}

void ATownStage::EnterChongqing(int32 Stage) { Community.Enter(Stage); }
void ATownStage::EnterPhoto(int32 Who) { Photo.Who=Who; bStudio=true; }
void ATownStage::PhotoBackdrop(int32 Index) { Photo.Backdrop=FMath::Clamp(Index,0,2); }
void ATownStage::PhotoCamera(float Yaw,float Zoom) { Photo.PhotoCamera(Yaw,Zoom); }
void ATownStage::MatchReference() { Studio.MatchReference(); }
void ATownStage::ExitPhoto() { bStudio=false; }
