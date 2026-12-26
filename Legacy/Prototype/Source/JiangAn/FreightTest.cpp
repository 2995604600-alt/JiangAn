#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::FreightTest()
{
 auto& J=LiftJob;
 auto Hold=[&](int At,int FramesHeld,FKey K){
  if(TownFrame!=At&&TownFrame!=At+FramesHeld)return;
  bool On=TownFrame==At;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Tap=[&](int At,FKey K){Hold(At,1,K);};
 auto Shot=[&](int At,const TCHAR* File){if(TownFrame==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(TownFrame==23968){
  UE_LOG(LogTemp,Display,TEXT("CANAL LIFT LEDGER %s"),FFreight::Test()?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};AtMarket=true;Town->Switch(true,{1000,-840});FreightFlags=0;
 }
 Tap(23974,EKeys::E);Tap(23982,EKeys::B);Tap(23989,EKeys::H);
 Shot(24008,TEXT("Quayside.png"));
 if(TownFrame==24010&&TeaPreview&&Town->Room==11&&!Town->OpenTin())FreightFlags|=1;
 Tap(24013,EKeys::T);Tap(24315,EKeys::F);
 Shot(24333,TEXT("FreightTip.png"));
 if(TownFrame==24340&&Town->EastFriend()==5&&AdviceTime>0)FreightFlags|=2;
 Tap(24349,EKeys::Two);Tap(24616,EKeys::E);Tap(24626,EKeys::One);
 Tap(24676,EKeys::F);Tap(24689,EKeys::T);Tap(24899,EKeys::F);
 if(TownFrame==24980&&J.Demo&&J.Loaded&&J.Errors==1&&Town->Hoisting(0)&&Town->LeverError()<.1&&Town->LeverError()>=0)FreightFlags|=4;
 Tap(24991,EKeys::Q);Tap(25000,EKeys::Q);Tap(25009,EKeys::Q);
 if(TownFrame==25014){
  bool Ok=FreightFlags==7&&!J.Active()&&!TeaPreview&&Town->Room==9&&!Town->Hoisting(0)&&Life.Cash==60&&Life.Hour==7&&Life.Freight.Trips==0;
  UE_LOG(LogTemp,Display,TEXT("CANAL LIFT CANCEL %s flags=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags);
  Life.Story=18;
 }
 Tap(25019,EKeys::G);Tap(25025,EKeys::H);Tap(25032,EKeys::Two);
 Shot(25121,TEXT("EastWalk.png"));Shot(25221,TEXT("WarehouseGate.png"));
 Tap(25230,EKeys::E);Shot(25245,TEXT("Orders.png"));Tap(25255,EKeys::Three);
 if(TownFrame==25288&&Town->Room==12&&Life.Hour==8&&Life.Cash==54&&J.Active()&&!J.Demo&&J.Type==2)FreightFlags|=8;
 Hold(25292,12,EKeys::D);Hold(25355,3,EKeys::S);Hold(25381,83,EKeys::LeftShift);
 Shot(25458,TEXT("Alignment.png"));Tap(25472,EKeys::F);
 if(TownFrame==25543&&J.Loaded&&J.Precise&&Town->Hoisting(0)&&Town->LeverError()>=0&&Town->LeverError()<.1)FreightFlags|=16;
 Hold(25553,103,EKeys::D);Shot(25614,TEXT("Suspended.png"));Hold(25665,40,EKeys::S);Hold(25708,92,EKeys::LeftShift);
 Tap(25809,EKeys::F);
 if(TownFrame==25881){
  if(J.Count==1&&J.Stars==1&&Life.Cash==54&&Life.Hour==8&&Life.Freight.Trips==0&&!Town->Hoisting(0))FreightFlags|=32;
  UE_LOG(LogTemp,Display,TEXT("CANAL manual flags=%d hook=%.1f %.1f errors=%d boxes=%d"),FreightFlags,J.Hook().X,J.Hook().Y,J.Errors,J.Count);
 }
 Tap(25891,EKeys::T);Tap(26186,EKeys::F);
 Tap(26269,EKeys::T);Shot(26364,TEXT("SecondCase.png"));Tap(26566,EKeys::F);
 Shot(26650,TEXT("Shipped.png"));
 if(TownFrame==26658){
  bool Ok=FreightFlags==63&&!J.Active()&&J.Count==2&&J.Stars==1&&Life.Cash==142&&Life.Hour==10&&Life.Food==64&&Life.Energy==77&&Life.Freight.Total==88&&Life.Freight.Trips==1&&Life.Freight.Paid==88;
  UE_LOG(LogTemp,Display,TEXT("CANAL LIFT SHIFT %s flags=%d money=%d count=%d stars=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,Life.Cash,J.Count,J.Stars);
 }
 Tap(26669,EKeys::L);Shot(26682,TEXT("ReturnBill.png"));
 if(TownFrame==26690&&ShowBill)FreightFlags|=64;
 Tap(26695,EKeys::Q);Tap(26702,EKeys::Q);Tap(26708,EKeys::One);Tap(26909,EKeys::E);
 if(TownFrame==26917&&Town->Room==10&&!ShowBill&&Town->LeverError()<0)FreightFlags|=128;
 Tap(26923,EKeys::Q);Tap(26931,EKeys::Q);
 if(TownFrame==26944){
  bool Ok=FreightFlags==255&&Town->Room==-1&&AtMarket&&Town->Near()==3&&Life.Cash==142&&Life.Hour==10;
  UE_LOG(LogTemp,Display,TEXT("CANAL LIFT RETURN %s flags=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags);
  Life.Hour=18;
 }
 Tap(26955,EKeys::E);Tap(26961,EKeys::G);Tap(26969,EKeys::H);
 Shot(26996,TEXT("EveningQuay.png"));
 Tap(27009,EKeys::Three);Shot(27279,TEXT("Boardwalk.png"));
 Hold(27286,39,EKeys::D);
 if(TownFrame==27336){
  bool Ok=Town->Room==11&&FMath::Abs(Town->Here.X)<=86&&Town->Here.Y< -475&&!Town->Clear({87,-510})&&!Town->Clear({0,-568})&&Town->Clear({0,-516});
  UE_LOG(LogTemp,Display,TEXT("CANAL BOARDWALK %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
 }
 Tap(27345,EKeys::E);Tap(27355,EKeys::Q);
 if(TownFrame==27368){
  bool Ok=Town->Room==-1&&Town->Near()==3&&Life.Cash==136&&Life.Hour==19&&Life.Freight.Total==88;
  UE_LOG(LogTemp,Display,TEXT("CANAL TENDER %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
  UE_LOG(LogTemp,Display,TEXT("CANAL UNLOAD RULES %s"),FUnload::Test()?TEXT("PASS"):TEXT("FAIL"));
 }
 // Return cargo: walk back into the pier, unload both crates and hand them to the buyer.
 Tap(27375,EKeys::E);Tap(27382,EKeys::U);
 if(TownFrame==27388&&Unload.Active&&Unload.Mode&&Unload.Type==2&&Unload.Buyer==7&&Unload.Net==88&&Town->Room==9)FreightFlags|=256;
 Tap(27392,EKeys::T);Shot(27444,TEXT("UnloadDock.png"));
 Tap(27450,EKeys::F);
 if(TownFrame==27456&&Unload.Held==0&&Unload.Moved==0&&Town->Carry)FreightFlags|=512;
 Tap(27462,EKeys::T);Shot(27530,TEXT("UnloadHandover.png"));
 Tap(27534,EKeys::F);
 if(TownFrame==27580&&Unload.Moved==1&&Unload.Held<0&&!Town->Carry&&Unload.Give>=1.f)FreightFlags|=1024;
 Tap(27586,EKeys::T);Tap(27638,EKeys::F);Tap(27644,EKeys::T);Tap(27716,EKeys::F);
 Shot(27760,TEXT("UnloadSigned.png"));
 if(TownFrame==27790){
  bool Ok=FreightFlags==2047&&!Unload.Active&&!Unload.Mode&&Life.Cash==136&&Life.Hour==19&&Life.Freight.Total==88;
  UE_LOG(LogTemp,Display,TEXT("CANAL UNLOAD %s bits=%d cash=%d room=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags,Life.Cash,Town->Room);
 }
}
