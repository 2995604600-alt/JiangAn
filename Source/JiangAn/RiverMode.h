#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "Systems/LifeSession.h"
#include "RiverMode.generated.h"

class UCameraComponent;
class UMaterialInterface;
class UDirectionalLightComponent;

UCLASS()
class ARiverMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARiverMode();
};

UCLASS()
class AQuayWalker : public APawn
{
    GENERATED_BODY()
public:
    AQuayWalker();
    virtual void BeginPlay() override;
    virtual void Tick(float Seconds) override;
private:
    friend class AQuayHUD;
    UPROPERTY() TObjectPtr<UCameraComponent> View;
    UPROPERTY() TObjectPtr<USceneComponent> Body;
    UPROPERTY() TObjectPtr<USceneComponent> LeftLeg;
    UPROPERTY() TObjectPtr<USceneComponent> RightLeg;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Shapes;
    TUniquePtr<JiangAn::FLifeSession> Life;
    JiangAn::FSaveSystem::FPath Slot;
    int32 Bond = 0, LastChat = 0;
    FString Notice;
    float NoticeTime = 0, Yaw = 32, Zoom = 1250, Phase = 0;
    bool bOvernight = false, bSmoke = false;
    int32 TestStep = 0, CaptureFrames = 0;
    void Street();
    void Walk(FVector Delta);
    void UpdateView();
    int32 Nearby() const;
    FString Prompt(int32 Stop) const;
    void Interact();
    void Inform(const FString& Message);
    bool WriteSlot();
    bool ReadSlot();
    void SmokeStep();
};

UCLASS()
class AQuayHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
