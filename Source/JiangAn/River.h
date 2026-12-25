#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Life.h"
#include "CounterJob.h"
#include "Breakfast.h"
#include "Orchard.h"
#include "Crossing.h"
#include "TeaShift.h"
#include "Freight.h"
#include "Pump.h"
#include "Fitting.h"
#include "PhotoSession.h"
#include "Chongqing.h"
#include "VanLoad.h"
#include "Market.h"
#include "BookCart.h"
#include "River.generated.h"

enum class EStreetCue : uint8 { Drop,Undo,Paid,Match,Miss };
// Return cargo waiting on the launch: the buyer signs for each crate at the south pier.
// Money still settles when the crates are loaded, so this only carries the handover.
struct FUnload
{
 bool Active=false,Mode=false;
 int Type=0,Net=0,Moved=0,Held=-1,Buyer=9;
 float Give=1;
 int Queue[2]={-1,-1},QueueNet[2]={0,0},Count=0;
 static int BuyerFor(int Kind){return Kind==0?9:Kind==1?6:7;}
 void Add(int Kind,int Money)
 {
  if(Kind<0||Kind>2)return;
  if(!Active){Active=true;Type=Kind;Net=Money;Moved=0;Held=-1;Give=1;Buyer=BuyerFor(Kind);return;}
  if(Count<2){Queue[Count]=Kind;QueueNet[Count]=Money;++Count;}
 }
 bool Next()
 {
  if(!Active)return false;
  if(Count>0){
   Type=Queue[0];Net=QueueNet[0];
   for(int I=1;I<Count;I++){Queue[I-1]=Queue[I];QueueNet[I-1]=QueueNet[I];}
   --Count;Moved=0;Held=-1;Give=1;Buyer=BuyerFor(Type);return true;
  }
  Active=false;Mode=false;Moved=0;Held=-1;return false;
 }
 void Defer(){Mode=false;Held=-1;}
 static bool Test();
};
UCLASS()
class ARiverMode : public AGameModeBase
{
 GENERATED_BODY()
public:
 ARiverMode();
};
UCLASS()
class ARiverHUD : public AHUD
{
 GENERATED_BODY()
 UPROPERTY() TObjectPtr<class ATownStage> Town;
 bool TownTesting=false,MapShown=false;
 int TownFrame=0;
 void TownTest();
 void RoomHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void ServiceHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void ServiceTest();
 float CounterThanks=0;
 FCounterJob CounterOrder;
 void CounterHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void CounterTest();
 struct FBindingShift {
  int State=0,Order=0,Mask=0,Spin=0,Target=0,Bonus=0,Volume=0;
  float Progress=0;
  bool Clean=true;
  void Next(int Day,int Hour){
   State=1;Spin=0;Progress=0;Clean=true;
   Volume=(Day+Hour+Order)%3;Target=1+(Day*2+Hour+Order)%3;
  }
 } Binding;
 void BinderyHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void BinderyTest();
 FBreakfast Kitchen;
 void BreakfastHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void BreakfastTest();
 int KitchenFlags=0;
 FOrchard FruitShift;
 void FruitHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void FruitTest();
 int FruitFlags=0;
 FCrossing Sailing;
 void PierHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void PierTest();
 int PierFlags=0;
 FTeaShift Tea;
 bool TeaPreview=false;
 void TeaHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void TeaTest();
 FFreight LiftJob;
 void FreightTest();
 void FreightHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 int FreightFlags=0;
 FQuayFavor Favor;
 FUnload Unload;
 int Topic=0,GuideIndex=1;
 FString QuayReply,QuayShown;
 void NeighborHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void NeighborTest();
 FPumpBoard Water;
 void PumpHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void PumpTest();
 FFitting Assembly;
 bool HoldSocket=false;
 double MaxSocketGap=0;
 void FitHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void FitTest();
 FPhotoSession Photo;
 void PhotoHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void PhotoTest();
 FChongqing Community;
 int CommunitySite=0;
 bool CommunityWeatherHeld=false;
 void ChongqingHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void ChongqingTest();
 void SaveCommunity();
 bool ShowBill=false,FindCourier=false;
 float AdviceTime=0;
 int TeaFlags=0,TeaReviewDay=0,TeaRating=0;
 const TCHAR* TeaReview(int Who) const;

 FBookCart InStore;
 bool ReaderCarry=false;
 int ReaderPick=-1;
 void ReaderHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);

 int ServiceStage=0,BedMask=0,ServiceFails=0;
 float ServiceTime=0,Pressure=0;
 bool Pumping=false;
 void StartFloor();
 void HandleFloor();
 int FloorDone=0,FloorGood=0,FloorTarget=0,FloorNumber=0,FloorCount=0,FloorMistakes=0;
 bool FloorActive=false,FloorClean=true;
 int FloorTestStep=0,FloorFlags=0;
 FVector2D PreviousNPC={};
 void DrawTown(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 void DrawPanels(float OX,float OY,float S,float MX,float MY,bool Click,bool Busy,float Dt);
 UPROPERTY() TObjectPtr<UTexture2D> Street;
 UPROPERTY() TObjectPtr<UTexture2D> Night;
 UPROPERTY() TObjectPtr<UTexture2D> Yard;
 UPROPERTY() TObjectPtr<UTexture2D> MarketDay;
 UPROPERTY() TObjectPtr<UTexture2D> MarketNight;
 UPROPERTY() TObjectPtr<UTexture2D> BookArt;
 bool BookOpen=false;
 FBookCart Cart;
 void BookInput(int Button);
 void DrawCart(float SX,float SY,float Zoom);
 void DrawBooks(float OX,float OY,float S,float MX,float MY,bool Click,bool Ready);
 FMarketRoute Route;
 bool AtMarket=false;
 float StreetReturn=708,TestMarketX=0;
 bool Walk(float Dt);
 void DrawStreet(float OX,float OY,float S,float Dt,bool Moving);
 void EnterMarket(bool Working);
 void DrawMarket(float OX,float OY,float S,float MX,float MY,bool Click,float Dt);
 FVanLoad Van;
 float DropTime=0;
 void BeginLoading();
 void LoadInput(int Action);
 void DrawLoading(float OX,float OY,float S,float MX,float MY,bool Click,bool Ready,float Dt);
 UPROPERTY() TObjectPtr<UTexture2D> Hero;
 UPROPERTY() TObjectPtr<UTexture2D> Faces;
 int Panel=0,Person=0,Round=0,Hits=0,Address=0,Seen=0;
 float Ambient=0;
 float Phase=0,Clock=0;
 FString Feedback;
 void Open(int P,bool Chat);
 void Select(int Choice);
 bool Muted=false;
 void Cue(EStreetCue Kind,int Weight=0);
 static bool CueTest();
 void Commit();
 void TestKeys();
 FLife Life;
 FString Note,Slot;
 float X=708,Target=708;
 int Facing=1,Frames=0;
 bool Testing=false,SaveFailed=false;
 void StartLife();
 void Do(int P,int C);
public:
 virtual void BeginPlay() override;
 virtual void DrawHUD() override;
};
