#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

bool FQuayFavor::Test()
{
 for(int Who:{4,5})for(int Trial:{0,1})for(int Stars:{0,1,2})for(int Kind:{0,1,2}){
  FLife L;L.Story=18;L.Hour=8;
  FQuayFavor V;
  if(!V.Start(L,Who,Trial!=0).IsEmpty()||V.Start(L,9-Who,Trial!=0).IsEmpty()||V.Pay(L,Who))return false;
  FFreight J;J.Type=Kind;J.Stars=Stars;J.Count=1;J.Demo=Trial!=0;
  if(V.Deliver(J))return false;
  J.Count=2;J.Demo=!J.Demo;if(V.Deliver(J))return false;
  J.Demo=!J.Demo;
  bool Good=Who==4?(Stars==2&&Kind==0):(Stars>=1&&Kind==2);
  if(V.Deliver(J)!=Good||V.Deliver(J)||V.Pay(L,9-Who)||V.Pay(L,Who)!=Good||V.Pay(L,Who))return false;
  if(L.Cash!=60+(Good&&!Trial?(Who==4?22:12):0)||L.Bond[Who]!=int(Good&&!Trial)||L.Freight.Trips!=0)return false;
 }
 FQuayFavor V;FLife L;L.Story=18;L.Hour=8;L.Cash=51;
 if(V.Start(L,5,false).IsEmpty())return false;
 L.Hour=21;return !V.Start(L,4,false).IsEmpty();
}
void ARiverHUD::NeighborTest()
{
 const int N=TownFrame-27900;
 auto Hold=[&](int At,int FramesHeld,FKey K){
  if(N!=At&&N!=At+FramesHeld)return;
  bool On=N==At;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Tap=[&](int At,FKey K){Hold(At,1,K);};
 auto Shot=[&](int At,const TCHAR* File){if(N==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(N==0){
  UE_LOG(LogTemp,Display,TEXT("CANAL FAVOR RULES %s"),FQuayFavor::Test()?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};Life.Story=18;AtMarket=true;Town->Switch(true,{1000,-840});FreightFlags=0;
 }
 Tap(6,EKeys::E);Tap(12,EKeys::G);Tap(19,EKeys::H);Tap(30,EKeys::T);
 static float JawHi=0,JawLo=1;static int LenAt=0;
 if(N>=352&&N<=500){float J=Town->EastExpression(5).Jaw;JawHi=FMath::Max(JawHi,J);JawLo=FMath::Min(JawLo,J);}
 Tap(350,EKeys::R);Shot(382,TEXT("Xiaoman.png"));
 if(N==424&&Town->EastExpression(5).Blink>.94f)FreightFlags|=2;
 Shot(424,TEXT("QuayBlink.png"));
 if(N==430&&Town->Speaker==5&&JawHi>.6f&&JawLo<.15f&&Town->Spoken(0)>0)FreightFlags|=1;
 Tap(438,EKeys::One);Hold(441,34,EKeys::C);Shot(484,TEXT("FirstErrand.png"));
 if(N==440)LenAt=Town->Lines[0].Len();
 if(N==484&&Town->TalkAngle>48&&Town->EastExpression(5).Smile>.78f)FreightFlags|=4;
 if(N==488){
  bool Sync=Town->Spoken(0)>0&&Town->Spoken(0)<LenAt&&JawHi>.6f&&JawLo<.15f;
  UE_LOG(LogTemp,Display,TEXT("CANAL LIP SYNC %s shown=%d of=%d jaw=%.2f..%.2f"),Sync?TEXT("PASS"):TEXT("FAIL"),Town->Spoken(0),LenAt,JawLo,JawHi);
 }
 Tap(492,EKeys::Two);Tap(508,EKeys::Q);
 if(N==515){
  bool Ok=FreightFlags==7&&Town->Speaker<0&&Favor.Owner==5&&Favor.Kind==2&&!Favor.Demo;
  UE_LOG(LogTemp,Display,TEXT("CANAL XIAOMAN %s bits=%d who=%d type=%d room=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,Favor.Owner,Favor.Kind,Town->Room);
 }
 Tap(519,EKeys::Two);Tap(792,EKeys::E);Shot(803,TEXT("FavorOrder.png"));Tap(810,EKeys::Three);
 Hold(847,12,EKeys::D);Hold(910,3,EKeys::S);Hold(936,83,EKeys::LeftShift);
 Tap(1027,EKeys::F);Hold(1108,103,EKeys::D);Hold(1220,40,EKeys::S);Hold(1263,92,EKeys::LeftShift);
 Tap(1364,EKeys::F);Tap(1446,EKeys::T);Tap(1741,EKeys::F);Tap(1824,EKeys::T);Tap(2121,EKeys::F);
 if(N==2200&&Favor.Ready&&!Favor.Closed&&Life.Cash==142&&Life.Bond[5]==0)FreightFlags|=8;
 Tap(2210,EKeys::Q);Tap(2220,EKeys::T);Tap(2550,EKeys::R);Tap(2569,EKeys::Two);
 Shot(2600,TEXT("ThankYou.png"));Tap(2614,EKeys::Two);Tap(2626,EKeys::Q);
 if(N==2633){
  bool Ok=FreightFlags==15&&Favor.Closed&&Life.Cash==154&&Life.Bond[5]==1&&Life.Freight.Total==88&&Life.Hour==10;
  UE_LOG(LogTemp,Display,TEXT("CANAL FAVOR PAID %s bits=%d cash=%d bond=%d room=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,Life.Cash,Life.Bond[5],Town->Room);
 }
 Tap(2640,EKeys::Y);Tap(2960,EKeys::R);Tap(2966,EKeys::One);Shot(3004,TEXT("Zhou.png"));
 Hold(3010,37,EKeys::Z);Tap(3045,EKeys::Three);Shot(3076,TEXT("Shipyard.png"));
 if(N==3076&&Town->Speaker==4&&Town->EastExpression(4).Jaw>.1f&&Town->TalkAngle< -48)FreightFlags|=16;
 Tap(3084,EKeys::Q);Tap(3093,EKeys::Q);
 if(N==3100){
  bool Ok=(FreightFlags&16)&&Town->Speaker<0&&Town->Room==9&&Favor.Owner<0&&Life.Cash==154;
  UE_LOG(LogTemp,Display,TEXT("CANAL ZHOU %s bits=%d room=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,Town->Room);

 }
}
