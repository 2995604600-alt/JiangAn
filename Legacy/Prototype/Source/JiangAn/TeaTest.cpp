#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::TeaTest()
{
 auto Tap=[&](int At,FKey K){
  if(TownFrame!=At&&TownFrame!=At+1)return;
  bool On=TownFrame==At;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Shot=[&](int At,const TCHAR* File){if(TownFrame==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(TownFrame==21776){
  UE_LOG(LogTemp,Display,TEXT("CANAL TEA PRICING %s"),FTeaShift::Test()?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};AtMarket=true;Town->Switch(true,{1000,-840});TeaFlags=0;
 }
 Tap(21783,EKeys::E);Tap(21789,EKeys::G);
 if(TownFrame==21794&&Town->Room==9&&Life.Cash==60&&Life.Hour==7)TeaFlags|=1;
 Tap(21798,EKeys::B);Tap(21805,EKeys::Two);
 if(TownFrame==21810&&TeaPreview&&Town->Room==10&&!Tea.Active())TeaFlags|=2;
 Tap(21814,EKeys::One);Tap(21819,EKeys::Three);Tap(21910,EKeys::F);
 if(TownFrame==21931&&Town->ServingTea()&&Tea.Stage==ETeaStep::Carry)TeaFlags|=4;
 Tap(21935,EKeys::T);Tap(22065,EKeys::F);Tap(22080,EKeys::F);
 if(TownFrame==22120&&Tea.Stage==ETeaStep::Roast&&Tea.Errors==1&&Town->PaddleError()>=0&&Town->PaddleError()<.02)TeaFlags|=8;
 Tap(22124,EKeys::Q);Tap(22140,EKeys::Q);
 if(TownFrame==22149){
  bool Ok=TeaFlags==15&&!TeaPreview&&Town->Room==9&&Town->PaddleError()<0&&!Town->ServingTea()&&!Town->Carry&&Life.Cash==60&&Life.Hour==7;
  UE_LOG(LogTemp,Display,TEXT("CANAL TEA CANCEL %s flags=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),TeaFlags);
  Life.Story=18;
 }
 Shot(22155,TEXT("EastFerry.png"));Tap(22158,EKeys::G);
 Shot(22195,TEXT("TeaHouse.png"));
 if(TownFrame==22200&&Life.Cash==54&&Life.Hour==8&&Town->Room==10&&!TeaPreview)TeaFlags|=16;
 Tap(22205,EKeys::Three);
 for(int K=0;K<2;K++){
  int Base=22212+815*K;
  Tap(Base,K?EKeys::Two:EKeys::One);
  Tap(Base+183,EKeys::F);
  Tap(Base+192,EKeys::T);
  if(!K)Shot(Base+289,TEXT("SpringLeaves.png"));
  if(TownFrame==Base+393&&Town->ServingTea()&&Town->Carry&&Town->GripWidth()>40&&Town->GripWidth()<60)TeaFlags|=32<<K;
  Tap(Base+402,EKeys::F);
  if(K)Tap(Base+425,EKeys::F);
  if(!K)Shot(Base+474,TEXT("StirFry.png"));
  if(TownFrame==Base+507&&Tea.Stage==ETeaStep::Roast&&!Town->Carry&&Town->PaddleError()>=0&&Town->PaddleError()<.02)TeaFlags|=128<<K;
  if(!K)Shot(Base+528,TEXT("Roast.png"));
  Tap(Base+(K?557:536),EKeys::F);
  Tap(Base+567,EKeys::T);
  Tap(Base+733,EKeys::F);
  if(TownFrame==Base+758){
   if(Town->TinCount()==K+1&&Tea.Round==K+1&&Tea.Exact==1&&(K||(Life.Cash==54&&Life.Hour==8)))TeaFlags|=512<<K;
   UE_LOG(LogTemp,Display,TEXT("CANAL tea %d stage=%d here=%.1f %.1f heat=%.2f errors=%d exact=%d flags=%d"),K,int(Tea.Stage),Town->Here.X,Town->Here.Y,Tea.Heat,Tea.Errors,Tea.Exact,TeaFlags);
  }
 }
 Shot(23932,TEXT("TeaPaid.png"));
 Shot(23852,TEXT("TeaTasting.png"));
 if(TownFrame==23820){
  bool Ok=TeaFlags==2047&&!Tea.Active()&&Tea.Errors==1&&Life.Cash==137&&Life.Energy==74&&Life.Food==65&&Life.Hour==10&&Life.Mood==77;
  UE_LOG(LogTemp,Display,TEXT("CANAL TEA SHIFT %s flags=%d money=%d energy=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),TeaFlags,Life.Cash,Life.Energy);
 }
 if(TownFrame==23852){
  bool Ok=Town->OpenTin()&&Town->Sniffing()&&TeaReview(2)&&TeaRating==1&&!TeaReview(1);
  Life.Day++;
  Ok=Ok&&!TeaReview(2);Life.Day--;
  UE_LOG(LogTemp,Display,TEXT("CANAL TEA TASTING %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
 }
 Tap(23942,EKeys::Q);
 if(TownFrame==23949&&Town->Room==9&&!Town->TinCount()&&!Town->ServingTea())TeaFlags|=2048;
 Tap(23955,EKeys::Q);
 if(TownFrame==23967){
  bool Ok=TeaFlags==4095&&Town->Room==-1&&AtMarket&&Town->Near()==3&&Life.Cash==137&&Life.Hour==10;
  UE_LOG(LogTemp,Display,TEXT("CANAL TEA RETURN %s"),Ok?TEXT("PASS"):TEXT("FAIL"));

 }
}
