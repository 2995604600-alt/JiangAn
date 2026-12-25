#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::FitTest()
{
 const int N=TownFrame-31767;
 auto Hold=[&](int At,int Length,FKey K){
  if(N!=At&&N!=At+Length)return;
  bool On=N==At;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Tap=[&](int At,FKey K){Hold(At,1,K);};
 auto Shot=[&](int At,const TCHAR* File){if(N==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 auto& J=Assembly;
 if(N==0){
  UE_LOG(LogTemp,Display,TEXT("CANAL SHIP RULES %s"),FFitting::Test()?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};AtMarket=true;Town->Switch(true,{1000,-840});FreightFlags=0;
 }
 Tap(6,EKeys::E);Tap(12,EKeys::B);Tap(20,EKeys::H);Tap(32,EKeys::Five);
 Shot(335,TEXT("YardGate.png"));Tap(352,EKeys::E);Tap(368,EKeys::R);Shot(397,TEXT("ShipHall.png"));
 Tap(405,EKeys::Two);Tap(514,EKeys::One);Tap(521,EKeys::T);
 if(N==603&&TeaPreview&&J.Active()&&J.Demo&&J.Urgent&&J.Errors==1&&Town->Room==14)FreightFlags|=1;
 Tap(611,EKeys::Q);Tap(646,EKeys::Q);Tap(653,EKeys::Q);
 if(N==665){
  bool Ok=FreightFlags==1&&Town->Room==9&&Town->FitAmount()==0&&!TeaPreview&&Life.Cash==60&&Life.Hour==7&&!J.Active();
  UE_LOG(LogTemp,Display,TEXT("CANAL SHIP CANCEL %s bits=%d room=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,Town->Room);
  Life.Story=18;
 }
 Tap(673,EKeys::G);Tap(682,EKeys::H);Tap(690,EKeys::Five);Tap(1007,EKeys::E);Tap(1020,EKeys::One);
 Shot(1102,TEXT("Plate.png"));Tap(1111,EKeys::Two);
 if(N==1145&&J.Step==ESocketStep::Ready&&J.Socket==1&&J.Goal()==60&&Town->FitTurn()<-60)FreightFlags|=2;
 Hold(1152,78,EKeys::F);Shot(1228,TEXT("Pull.png"));
 if(N==1228&&J.Step==ESocketStep::Pull&&J.Inside()&&Town->FitTurn()>5)FreightFlags|=4;
 if(N==1241&&J.Done==1&&J.Mark==1&&J.Next()==2&&Life.Cash==54&&Life.Hour==8)FreightFlags|=8;
 Tap(1253,EKeys::Three);Hold(1291,7,EKeys::F);Shot(1310,TEXT("Regrip.png"));
 Tap(1327,EKeys::T);Tap(1510,EKeys::T);Tap(1660,EKeys::T);
 if(N>1100&&N<1849){
  double Gap=Town->FitDeviation();
  if(Gap<0)MaxSocketGap=999;else MaxSocketGap=FMath::Max(MaxSocketGap,Gap);
 }
 Shot(1735,TEXT("Socket.png"));Shot(1840,TEXT("Inspection.png"));
 if(N==1846){
  bool Ok=(FreightFlags&14)==14&&MaxSocketGap<.15&&J.Errors==1&&J.Mark==1&&J.Done==4&&J.Step==ESocketStep::Inspect&&Life.Cash==54;
  UE_LOG(LogTemp,Display,TEXT("CANAL RATCHET %s bits=%d gap=%.3f count=%d mark=%d errors=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,MaxSocketGap,J.Done,J.Mark,J.Errors);
 }
 Tap(1854,EKeys::E);Tap(1868,EKeys::E);
 Shot(1901,TEXT("ShipPaid.png"));
 if(N==1916){
  bool Ok=Life.Cash==127&&Life.Food==66&&Life.Energy==77&&Life.Hour==10&&!J.Active()&&Town->FitAmount()==0&&Life.Freight.Trips==0;
  UE_LOG(LogTemp,Display,TEXT("CANAL SHIP PAID %s cash=%d energy=%d hour=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Life.Cash,Life.Energy,Life.Hour);
 }
 Tap(1923,EKeys::Q);Tap(1940,EKeys::Four);Tap(2197,EKeys::E);
 if(N==2212&&Town->Room==13&&Town->FitDeviation()<0)FreightFlags|=16;
 Tap(2225,EKeys::Q);Tap(2232,EKeys::Q);Tap(2241,EKeys::Q);
 if(N==2260){
  bool Ok=(FreightFlags&16)&&Town->Room==-1&&Town->Near()==3&&Life.Cash==127&&Life.Hour==10;
  UE_LOG(LogTemp,Display,TEXT("CANAL SHIP RETURN %s bits=%d room=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,Town->Room);
 }
 Tap(2270,EKeys::E);Tap(2279,EKeys::G);Tap(2287,EKeys::H);Tap(2295,EKeys::Two);
 Tap(2500,EKeys::E);Tap(2510,EKeys::One);
 Tap(2580,EKeys::T);Tap(2800,EKeys::F);
 Tap(2880,EKeys::T);Tap(3160,EKeys::F);
 Tap(3240,EKeys::T);Tap(3530,EKeys::F);
 Tap(3610,EKeys::T);Tap(3910,EKeys::F);
 if(N==3990&&Life.Freight.Total==70&&Life.Freight.Trips==1&&Life.Hour==13&&Life.Cash==191)FreightFlags|=32;
 Tap(4010,EKeys::Q);Tap(4020,EKeys::Five);Tap(4180,EKeys::E);Shot(4193,TEXT("ShipLink.png"));Tap(4195,EKeys::Two);
 Tap(4300,EKeys::T);Tap(4445,EKeys::T);Tap(4590,EKeys::T);Tap(4735,EKeys::T);
 Shot(4873,TEXT("LinkedPay.png"));
 if(N==4881&&J.Paired&&J.Urgent&&J.Wage()==92&&J.Step==ESocketStep::Inspect&&J.Mark==0&&FMath::Abs(Town->FitTurn()-6.f)<.1f)FreightFlags|=64;
 Tap(4890,EKeys::E);Tap(4900,EKeys::E);
 if(N==4925){
  bool Ok=(FreightFlags&96)==96&&!FFitting::Match(Life)&&!J.Active()&&Life.Cash==283&&Life.Hour==15&&Life.Energy==51&&Life.Food==46&&Life.Freight.Total==70;
  UE_LOG(LogTemp,Display,TEXT("CANAL SHIP LINK %s bits=%d cash=%d hour=%d room=%d energy=%d food=%d freight=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,Life.Cash,Life.Hour,Town->Room,Life.Energy,Life.Food,Life.Freight.Total);
 }
 Tap(4938,EKeys::Q);Tap(4947,EKeys::Q);Tap(4955,EKeys::Q);
 if(N>=4968&&FParse::Param(FCommandLine::Get(),TEXT("RivetTest"))){
  FPlatformMisc::RequestExit(false);
 }
}
