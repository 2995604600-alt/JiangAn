#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::FruitTest()
{
 auto Tap=[&](int At,FKey K){
  if(TownFrame!=At&&TownFrame!=At+1)return;
  bool On=TownFrame==At;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Shot=[&](int At,const TCHAR* File){if(TownFrame==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(TownFrame==16116){
  UE_LOG(LogTemp,Display,TEXT("CANAL PRODUCE PRICING %s"),FOrchard::Test()?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};Life.BookStep=4;Life.BookHelp=1;AtMarket=true;Town->Switch(true,{-340,105});FruitFlags=0;
 }
 auto& J=FruitShift;
 Tap(16120,EKeys::E);Shot(16143,TEXT("FruitShop.png"));
 Tap(16148,EKeys::One);Tap(16155,EKeys::T);
 // Test-only close-ups of the stall keeper's face while the shift is idle.
 if(TownFrame==16170){Town->Lens=7;Town->LensRange=104;}
 Shot(16176,TEXT("FruitFace.png"));
 if(TownFrame==16178)Town->LensRange=62;
 Shot(16184,TEXT("FruitFaceTight.png"));
 if(TownFrame==16186)Town->Lens=-1;
 Tap(16220,EKeys::Two);Tap(16228,EKeys::R);
 Tap(16237,EKeys::Three);Tap(16255,EKeys::Three);Tap(16275,EKeys::Three);
 Tap(16282,EKeys::T);Tap(16407,EKeys::F);
 Shot(16436,TEXT("Heavy.png"));
 if(TownFrame==16440&&J.Stage==EProduce::Weigh&&J.Grams()==720&&Town->PanHeightGap()< -10&&Town->VisibleBox()&&Town->Visitor==2)FruitFlags=1;
 Tap(16444,EKeys::Q);
 if(TownFrame==16451){
  bool Ok=FruitFlags==1&&!J.Active()&&!Town->VisibleBox()&&Life.Cash==60&&Life.Hour==7&&Life.BookStep==4&&Life.Bond[2]==0;
  UE_LOG(LogTemp,Display,TEXT("CANAL PRODUCE CANCEL %s flags=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FruitFlags);
 }
 Tap(16454,EKeys::Two);
 for(int K=0;K<3;K++){
  int Base=16460+760*K;
  Tap(Base,EKeys::T);
  for(int I=0;I<K+3;I++)Tap(Base+151+I*15,K==0||(K==1&&I<2)?EKeys::One:EKeys::Two);
  Tap(Base+225,EKeys::T);
  if(TownFrame==Base+300&&Town->Carry&&Town->VisibleBox()&&Town->GripWidth()>40&&Town->GripWidth()<63)FruitFlags|=2<<K;
  Tap(Base+462,EKeys::F);
  if(K==0){
   Shot(Base+490,TEXT("Light.png"));
   if(TownFrame==Base+491&&Town->PanHeightGap()>20)FruitFlags|=16;
   Tap(Base+492,EKeys::F);
   for(int N=0;N<4;N++)Tap(Base+500+9*N,EKeys::Three);
  }
  if(K==1){
   Shot(Base+174,TEXT("ChooseOranges.png"));Shot(Base+328,TEXT("FruitCarry.png"));Shot(Base+541,TEXT("BalancedFruit.png"));
  }
  if(TownFrame==Base+560&&FMath::Abs(Town->PanHeightGap())<1.7&&J.Stage==EProduce::Weigh&&J.Grams()==J.Target())FruitFlags|=32<<K;
  Tap(Base+562,EKeys::F);Tap(Base+569,EKeys::T);
  Tap(Base+660,EKeys::F);
  if(K==2)Shot(Base+682,TEXT("FruitExchange.png"));
  if(TownFrame==Base+690){
   if(Town->Giving&&Town->VisibleBox()&&Town->Departing&&!Town->Carry)FruitFlags|=256<<K;
   UE_LOG(LogTemp,Display,TEXT("CANAL FRUIT %d round=%d stage=%d weight=%d tilt=%.2f buyer=%d flags=%d pos=%.0f %.0f"),K,J.Round,int(J.Stage),J.Grams(),Town->Tilt,Town->Visitor,FruitFlags,Town->Here.X,Town->Here.Y);
  }
 }
 Shot(18724,TEXT("FruitPaid.png"));
 if(TownFrame==18802){
  bool Ok=FruitFlags==2047&&!J.Active()&&J.Round==3&&J.Accurate==2&&J.Net()==72&&Life.Cash==132&&Life.Hour==9&&Life.Energy==67&&Life.Food==58&&Life.BookStep==5&&Life.BookHelp==3&&Life.Bond[0]==1&&Life.Bond[1]==1&&Life.Bond[2]==0&&Town->Visitor<0&&!Town->Giving&&!Town->VisibleBox();
  UE_LOG(LogTemp,Display,TEXT("CANAL PRODUCE SHIFT %s flags=%d pay=%d cash=%d hour=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FruitFlags,J.Net(),Life.Cash,Life.Hour);
 }
 Tap(18806,EKeys::Three);Tap(18816,EKeys::Q);
 if(TownFrame==18826){
  bool Ok=Life.Cash==123&&Life.Hour==10&&Life.Food==90&&Life.BookStep==5&&Town->Near()==1&&Town->Room==-1&&AtMarket;
  UE_LOG(LogTemp,Display,TEXT("CANAL PRODUCE RETURN %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
 }
 Tap(18832,EKeys::G);
 if(TownFrame==18842){
  Town->Here=Town->ResidentPos(1);
  Town->Path.Reset();
 }
 Shot(18875,TEXT("Groceries.png"));
 Tap(18886,EKeys::F);
 Shot(18905,TEXT("FruitTalk.png"));
 if(TownFrame==18912){
  bool Ok=!AtMarket&&Town->ShownOrders()==3&&Panel==1&&Person==1&&Town->GroceryReply(1).Contains(TEXT("蜜橘"))&&Town->GroceryReply(2).Contains(TEXT("苹果"))&&Town->GroceryReply(3).IsEmpty();
  UE_LOG(LogTemp,Display,TEXT("CANAL GROCERIES %s visible=%d panel=%d person=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Town->ShownOrders(),Panel,Person);
 }
 Tap(18917,EKeys::Q);
 if(TownFrame==18940)Life.Hour=12;
 if(TownFrame==18950){
  bool Cleared=!Town->HasOrder(1)&&Town->GroceryReply(1).IsEmpty()&&!Town->ShownOrders()&&Life.Cash==123&&Life.Bond[1]==1;
  UE_LOG(LogTemp,Display,TEXT("CANAL GROCERIES RETURN %s"),Cleared?TEXT("PASS"):TEXT("FAIL"));
 }
 if(TownFrame>18950)PierTest();
}
