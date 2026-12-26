#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::PierTest()
{
 auto Tap=[&](int At,FKey K){
  if(TownFrame!=At&&TownFrame!=At+1)return;
  bool On=TownFrame==At;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Shot=[&](int At,const TCHAR* File){if(TownFrame==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(TownFrame==18951){
  UE_LOG(LogTemp,Display,TEXT("CANAL FERRY PRICING %s"),FCrossing::Test()?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};AtMarket=true;Town->Switch(true,{1000,-840});PierFlags=0;
 }
 Tap(18958,EKeys::E);Tap(18964,EKeys::Two);Shot(18970,TEXT("Terminal.png"));
 if(TownFrame==18976&&!Sailing.Active()&&Town->Room==9&&Life.Cash==60)PierFlags|=1;
 Tap(18980,EKeys::One);Tap(18984,EKeys::T);
 Shot(19085,TEXT("Tickets.png"));Tap(19090,EKeys::Three);
 if(TownFrame==19110&&Sailing.Stage==EPierWork::Transfer&&Town->Carry&&Town->HasCase(0))PierFlags|=2;
 Tap(19114,EKeys::Q);
 if(TownFrame==19133){
  bool Ok=PierFlags==3&&!Sailing.Active()&&!Town->Carry&&!Town->HasCase(0)&&Life.Cash==60&&Life.Hour==7&&Life.Energy==90;
  UE_LOG(LogTemp,Display,TEXT("CANAL FERRY CANCEL %s flags=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),PierFlags);
  Life.Story=18;
 }
 Tap(19145,EKeys::Three);
 const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three};
 for(int I=0;I<3;I++){
  int Base=19150+810*I;
  Tap(Base,EKeys::T);
  if(I==2)Tap(Base+180,EKeys::One);
  Tap(Base+187,Keys[(2+I)%3]);
  Tap(Base+192,Keys[2*I%3]);
  if(I==1)Shot(Base+347,TEXT("Suitcase.png"));
  if(TownFrame==Base+480&&Town->Carry&&Town->HasCase(I)&&Town->GripWidth()>40&&Town->GripWidth()<63)PierFlags|=4<<I;
  Tap(Base+485,EKeys::F);
  if(TownFrame==Base+525&&Sailing.Stage==EPierWork::Boarding&&Town->GateRaised(2*I%3)&&!Town->GateRaised((2*I+1)%3))PierFlags|=32<<I;
  if(I==1)Shot(Base+663,TEXT("Gangway.png"));
  if(TownFrame==Base+755){
   UE_LOG(LogTemp,Display,TEXT("CANAL SEAT %d round=%d stage=%d flags=%d here=%.1f %.1f"),I,Sailing.Round,int(Sailing.Stage),PierFlags,Town->Here.X,Town->Here.Y);
   if(I<2&&Life.Cash==60&&Life.Hour==7&&Town->HasCase(I)&&Sailing.Round==I+1)PierFlags|=256<<I;
  }
 }
 Shot(21461,TEXT("PassengerDeck.png"));Shot(21552,TEXT("Sail.png"));
 if(TownFrame==21560){
  bool Ok=PierFlags==1023&&!Sailing.Active()&&Sailing.Round==3&&Sailing.Exact==2&&Sailing.Errors==1&&Life.Cash==136&&Life.Hour==9&&Life.Energy==76&&Life.Food==63&&Town->Sail>1&&!Town->GateRaised(1)&&Town->HasCase(2);
  UE_LOG(LogTemp,Display,TEXT("CANAL FERRY SHIFT %s flags=%d cash=%d hour=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),PierFlags,Life.Cash,Life.Hour);
 }
 Tap(21750,EKeys::R);Tap(21762,EKeys::Q);
 if(TownFrame==21775){
  bool Ok=Life.Hour==10&&Life.Energy==92&&Life.Cash==136&&Town->Room==-1&&AtMarket&&Town->Near()==3&&!Town->HasCase(1)&&!Town->Carry;
  UE_LOG(LogTemp,Display,TEXT("CANAL FERRY RETURN %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
 }
}
