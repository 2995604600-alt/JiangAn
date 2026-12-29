#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "Systems/LifeSession.h"
#include "TravelerSkin.h"
#include "RiverMode.generated.h"

class UCameraComponent;
class UMaterialInterface;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class ATownStage;

enum class EQuayPanel { Street, Places, Action, Journal, Slots, Confirm, Menu, Bag, Shop, Catalog, Housing, Locker, Decor, Outing, Travel, Activities, People, Chapter, Portrait, Pier, Routes };
enum class EQuayAction
{
    None, Close, Places, Journal, Slots, Menu, Go, Talk, Do, Wait, Ask, Save, Load, Confirm, Quit, JournalPage, LeaveRoom, Train,
    Bag, Shop, Catalog, Category, Pick, Page, Transact, Drop, Expand,
    EastJob, Housing, Unit, Lease, Downpayment, Outright, MoveIn, Let, PayDue,
    HomeConfirm, Visit, Rest, Stairs, Locker, Transfer,
    Decor, SelectPart, DecorPage, ApplyPart, Style, SelectSlot, TakeBack,
    Outing, Photo, Movie, Invite, Dine,
    Travel, Inspect, Deal, ConfirmDeal, PetCare, PayCar, Access, Board, HeadTo, BackToStreet,
    Freight, Cargo, DropOff, UTurn, Activities, Recipe, GardenPlot, Produce, People, Chat, SideStory, Assist, Host, Chapter, ContinueQuest, SelectEnding, EndStory, Routes, Crossing, Lookout, MarketBatch, HiddenLine, SecondRun, GoDate, Propose,  Portrait, Scene, Pose, Rotate, Lens, Snap,
    Pier, Berth, Ticket, Rod, Bait, SellFish, Shrimp, CastRod, PierChat, PierStory, PierHelp
};
struct FQuayButton
{
    FBox2D Bounds;
    EQuayAction Action;
    int32 Index;
};
struct FQuaySlot
{
    FString Summary;
    bool Exists = false, CanRead = false, CanWrite = true;
};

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
    UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Mist;
    UPROPERTY() TObjectPtr<ATownStage> Town;
    FTravelerSkin Traveler;
    EQuayPanel PortraitReturn=EQuayPanel::Street;
    FTransform StreetBody;
    FString ShotPath;
    bool bTakingShot=false, bShotQueued=false, bShotSaved=false;
    void PortraitControl(EQuayAction Action,int32 Index);
    void StudioView();
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Shapes;
    TUniquePtr<JiangAn::FLifeSession> Life;
    JiangAn::FSaveSystem::FPath Slot;
    int32 Bond = 0, LastChat = 0;
    int32 Room = INDEX_NONE;
    float SideOffset = 0.f;
    FVector BoundPoint(FVector Point) const;
    void ChangeRoom(int32 Next);
    int32 PreviewTraining(int32 Stop,FString& Summary) const;
    void Train(int32 Stop);
    int32 TrainingGain=0;
    FString TrainingInfo;
    EQuayPanel Panel=EQuayPanel::Street;
    EQuayAction Pending=EQuayAction::None;
    int32 ActiveSlot=0, Selected=0, Destination=INDEX_NONE, JournalPage=0;
    FQuaySlot Saves[3];
    TArray<FString> Journal;
    FVector Goal=FVector::ZeroVector;
    bool bWalking=false, bCursorReady=false, bOwnSlot=false;
    FString Notice;
    float NoticeTime = 0, Yaw = 32, Zoom = 1250, Phase = 0;
    bool bOvernight = false, bSmoke = false;
    int32 TestStep = 0, CaptureFrames = 0;
    void Street();
    void Walk(FVector Delta);
    void UpdateView();
    int32 Nearby(bool WithinReach=true) const;
    FString Prompt(int32 Stop) const;
    bool ShiftClosed() const;
    void Interact();
    void Inform(const FString& Message);
    void Record(const FString& Message);
    void Show(EQuayPanel Screen);
    void Act(EQuayAction Action, int32 Index=0);
    void PointAt(float X,float Y);
    void StartWalk(FVector To,int32 Index=INDEX_NONE);
    void RefreshSlots();
    JiangAn::FSaveSystem::FPath SlotPath(int32 Index) const;
    bool WriteSlot();
    bool Store(const JiangAn::FSaveGame& State, int32 Affinity);
    bool ReadSlot();
    void SmokeStep();
    int32 Category=0, Cursor=0;
    bool bConfirmDrop=false;
    struct FListing { const JiangAn::FProduct* Product; int32 Quantity; };
    TArray<FListing> Listings;
    JiangAn::ECounter Counter() const;
    void RefreshGoods();
    void Trade(EQuayAction Action,int32 Index);
    bool Browsing() const;
    void ManageHome(EQuayAction Action,int32 Index);
    void Delivery(bool Joint,bool North);
    JiangAn::FWorkDay EastOrder(bool Joint=false) const;
    FString NightInfo;
    int32 HomeChoice=0;
    EQuayAction HomePending=EQuayAction::None;
    bool bWithdraw=false;
    int32 DecorTab=0, PartId=1, DecorPage=0, ShelfSlot=1;
    UPROPERTY() TObjectPtr<AActor> Contents;
    FVector2D AisleMin, AisleMax;
    int32 ClockStamp=-1;
    void Furnish();
    void Decorate(EQuayAction Action,int32 Index);
    TArray<int32> Available() const;
    UPROPERTY() TObjectPtr<AActor> Vehicle;
    UPROPERTY() TObjectPtr<AActor> Buddy;
    UPROPERTY() TObjectPtr<AActor> DisplayModel;
    UPROPERTY() TObjectPtr<AActor> Showcase;
    int32 TravelTab=0, TravelPick=0, ShownCar=0, ShownPet=0, PreviewCode=0;
    bool bConfirmDeal=false, bRoad=false, bDriving=false, bCargo=false;
    double RoadAt=0, RoadLane=0, RoadGoal=-1, RoadSpeed=0;
    int32 RoadSign=1;
    int32 WaitAt=0, WaitLane=0;
    UPROPERTY() TObjectPtr<USceneComponent> MarketRoof;
    void Travel(EQuayAction Action,int32 Index);
    void UpdateTravel();
    void RoadTick(float Dt,double Forward,double Side);
    void PlaceOnRoad();
    bool AtVehicle() const;
    void TransferToStreet();
    void BuildRoad();
    AActor* BuildModel(bool Car,int32 Id);
    void UpdateShowcase();
    bool OnRamp() const;
    bool Raining() const;
    int32 ActivityTab=0, RecipeIndex=0, PlotIndex=1;
    FString ActivityNote, Conversation;
    int32 Contact=0, EndingPick=0;
    FString StoryNote;
    int32 ActivityStop() const;
    bool AtActivity() const;
    void Activity(EQuayAction Action,int32 Index);
    EQuayPanel Arrival=EQuayPanel::Action;
    void Approach(int32 Stop,EQuayPanel After);

    UPROPERTY() TObjectPtr<USceneComponent> FishingPole;
    void BuildPier(FStagePart Mesh);
    void PierControl(EQuayAction Action,int32 Index);
    void PierView();
    int32 Berth=0, TargetBerth=0;
    FVector PierPosition=FVector::ZeroVector;
    bool bShrimp=false, bCasting=false;
    float ReelTime=0;
    int32 Pointer() const;
    FString PierNote;

};

UCLASS()
class AQuayHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void Click(float X, float Y);
private:
    TArray<FQuayButton> Buttons;
    EQuayPanel Drawn=EQuayPanel::Street;
    FBox2D StreetBounds;
    int32 UITestStep=0, UIFrames=0;
    void TestUI(AQuayWalker* P);
    void TestHomes(AQuayWalker* P);
    void TestDecor(AQuayWalker* P);
    void TestTravel(AQuayWalker* P);
    void TestStoryRoutes(AQuayWalker* P);
    void TestActivities(AQuayWalker* P);
    void TestStage(AQuayWalker* P);
    void TestPier(AQuayWalker* P);
};
