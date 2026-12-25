#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::PumpTest()
{
 const int N=TownFrame-31001;
 auto Tap=[&](int At,FKey K){
  if(N!=At&&N!=At+1)return;
  bool On=N==At;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Shot=[&](int At,const TCHAR* File){if(N==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(N==0){
  UE_LOG(LogTemp,Display,TEXT("CANAL PUMP RULES %s"),FPumpBoard::Test()?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};Life.Story=18;FreightFlags=0;
 }
 Tap(7,EKeys::G);Tap(15,EKeys::H);Tap(24,EKeys::Four);Shot(157,TEXT("PumpGate.png"));Tap(180,EKeys::E);
 Shot(208,TEXT("PumpHall.png"));Tap(216,EKeys::E);Tap(224,EKeys::D);Tap(234,EKeys::F);Tap(251,EKeys::E);
 if(N==264&&Water.Active&&Water.Moves==1&&Water.Cursor==1)FreightFlags|=1;
 Tap(269,EKeys::Q);
 if(N==276&&!Water.Active&&Life.Hour==8&&Life.Cash==54&&Town->Room==13)FreightFlags|=2;
 Tap(280,EKeys::E);Shot(293,TEXT("PumpPanel.png"));
 for(int I=0;I<20;I++)Tap(310+I*18,EKeys::T);
 Shot(684,TEXT("Pressure.png"));
 if(N==690&&Water.Connected&&Water.Flow==9&&Water.Hint&&Water.Moves==Water.Ideal)FreightFlags|=4;
 Tap(700,EKeys::E);Shot(716,TEXT("PumpWage.png"));
 if(N==720){
  bool Ok=FreightFlags==7&&!Water.Active&&Life.Cash==92&&Life.Hour==9&&Life.Energy==81&&Life.Food==68;
  UE_LOG(LogTemp,Display,TEXT("CANAL PUMP PAY %s bits=%d wage=%d energy=%d food=%d room=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,Life.Cash,Life.Energy,Life.Food,Town->Room);
 }
 Tap(727,EKeys::Q);Tap(741,EKeys::Q);Tap(749,EKeys::Q);
 if(N==765){
  bool Ok=Town->Room==-1&&Life.Cash==92&&Town->Near()==3;
  UE_LOG(LogTemp,Display,TEXT("CANAL PUMP RETURN %s"),Ok?TEXT("PASS"):TEXT("FAIL"));

 }
}
