#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

namespace
{
FVector2D Counter(bool Hotel){return Hotel?FVector2D(-162,76):FVector2D(-326,-29);}
FVector2D Bed(int I){return FVector2D((I-1)*287,-259);}
const FVector2D WheelBay(205,9),AirPump(305,-152);
FString PayShift(FLife& L,bool Hotel)
{
 if(!Hotel)return L.Apply(4,L.Stall?1:0);
 if(L.Hour>20)return TEXT("旅社已经收工，明早再来。");
 if(L.Energy<12||L.Food<9||L.Mood<10)return TEXT("需要体力 12、饱腹 9、心情 10。");
 L.Energy-=12;L.Food-=9;L.Mood-=2;L.Hour+=2;
 L.Cash+=L.Bond[1]>=2?37:32;
 return {};
}
}
void ARiverHUD::ServiceHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 if(CounterOrder.Active()){CounterHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 const FLinearColor Ink(.009f,.019f,.026f,.94f),Gold(1,.63f,.18f),Mint(.3f,.91f,.73f),Paper(1,.94f,.84f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Str,float Scale,FLinearColor C){DrawText(Str,C,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Scale*S);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Hit=[&](float X,float Y,float W,float H){return MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto Tap=[&](float X,float Y,float W,float H){return Click&&Hit(X,Y,W,H);};
 const bool Hotel=Town->Room==1;
 auto Near=[&](FVector2D P){return (Town->Here-P).Size()<84;};
 bool Action=Key(EKeys::F)||Key(EKeys::SpaceBar)||Tap(920,626,319,66);
 bool Held=Down(EKeys::F)||Down(EKeys::SpaceBar)||(Down(EKeys::LeftMouseButton)&&Hit(920,626,319,66));
 if(Key(EKeys::Q)||Tap(1021,18,240,58)){
  if(ServiceStage==0){
   CounterThanks=0;
   Town->Leave();Note=TEXT("回到江湾街。");
   Town->Step(0,{},false,Life.Hour,Life.Day%3==0,Life.BookStep==9);
   return;
  }
  ServiceStage=BedMask=ServiceFails=0;Town->Path.Reset();
  Town->Supplies(false,0,!Hotel);Town->WheelSpeed=Town->WorkPose=0;
  Pressure=ServiceTime=0;Pumping=false;
  Note=TEXT("本班已取消，时间和收入不变。");Action=Held=false;
 }else if(!ServiceStage){
  if(Key(EKeys::One)||Tap(920,626,319,66)){
   CounterThanks=0;FLife Preview=Life;Note=PayShift(Preview,Hotel);
   if(Note.IsEmpty()){
    ServiceStage=1;BedMask=ServiceFails=0;
    Note=Hotel?TEXT("到左侧布草柜取一套干净床单。"):TEXT("到左侧工具台取扳手。");
    Town->Supplies(false,0,!Hotel);Town->WheelSpeed=0;
   }
  }else if(!Hotel&&(Key(EKeys::Two)||Tap(661,626,241,66))){
   Note=CounterOrder.Begin(Life);
   if(Note.IsEmpty()){
    Town->Receive(CounterOrder.Client);Town->Path.Reset();Town->WheelSpeed=0;
    CounterThanks=0;Town->Step(Dt,{},false,Life.Hour,false,false);return;
   }
  }else if(Hotel&&(Key(EKeys::Two)||Tap(661,626,241,66))){
   Do(1,0);
   if(Life.Hour==7)Town->Supplies(false,0,false);
  }
 }
 FVector2D Axis(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
 if(Click&&MY>90&&MY<600){
  FVector Ray,Dir;
  if(PlayerOwner->DeprojectScreenPositionToWorld(OX+MX*S,OY+MY*S,Ray,Dir)&&Dir.Z<-.01){
   FVector Trace=Ray-Dir*(Ray.Z/Dir.Z);FVector2D P(Trace.Y,Trace.X);
   if(Hotel&&P.Y<0)P=Bed(P.X< -142?0:P.X>142?2:1);
   if(Hotel&&MX<430&&MY<363)P=Counter(true);
   if(!Hotel&&MX>948&&MY>267)P=AirPump;
   if(P.X< -205&&Trace.X>0)P=Counter(Hotel);
   if(!Hotel&&P.X>95)P=P.Y< -96?AirPump:WheelBay;
   if(Town->Clear(P)){
    Town->Path.Reset();
    if(Hotel){
     double Lane=Town->Here.X>0?143:-143;
     if(Town->Here.Y< -236&&P.Y> -236){Town->Path.Add({-143,-259});Town->Path.Add({-143,85});}
     if(Town->Here.Y>=-236&&P.Y< -236){
      if(Town->Here.Y>57)Town->Path.Add({Lane,85});
      else Lane=Town->Here.X;
      Town->Path.Add({Lane,-259});
     }
    }
    Town->Path.Add(P);
   }
  }
 }
 Town->ToolHeld=!Hotel&&ServiceStage==2;
 Town->Step(Dt,Axis,Down(EKeys::LeftShift),Life.Hour,false,false);
 Town->WorkPose=0;
 bool Finished=false;
 if(ServiceStage==1&&Action){
  if(!Near(Counter(Hotel)))Note=Hotel?TEXT("请靠近左侧柜子的正面。"):TEXT("先去左侧工具台。");
  else{
   ServiceStage=2;Town->FaceWork(Hotel?-90:0);Cue(EStreetCue::Drop);
   if(Hotel)Town->Supplies(true,BedMask,false);
   Note=Hotel?TEXT("走到任意未整理的床尾，按住 F。"):TEXT("扳手已取。到车轮前按住 F 固定轮轴。");
  }
 }else if(ServiceStage==2){
  int Spot=-1;
  if(Hotel){
   for(int I=0;I<3;I++)if(!(BedMask&(1<<I))&&Near(Bed(I)))Spot=I;
  }else if(Near(WheelBay))Spot=0;
  if(Spot>=0&&Held){
   Town->Path.Reset();Town->FaceWork(0);
   if(Hotel)Town->Supplies(false,BedMask,false);
   Town->WorkPose=1;ServiceTime+=Dt;
   if(ServiceTime>=1.1f){
    ServiceTime=0;Cue(EStreetCue::Match);
    if(Hotel){
     BedMask|=1<<Spot;Town->Supplies(false,BedMask,false);
     ServiceStage=1;Finished=BedMask==7;
     Note=TEXT("床单已换好。回布草柜取下一套。");
    }else{
     ServiceStage=3;Pressure=0;Town->WheelSpeed=40;
     Note=TEXT("走到右下方，按住 F 打气，绿区内松开。");
    }
   }
  }else{
   if(Hotel&&ServiceTime>0)Town->Supplies(true,BedMask,false);
   ServiceTime=0;
   if(Action)Note=Hotel?TEXT("请在未整理的床尾按住 F。"):TEXT("请在自行车前按住 F。");
  }
 }else if(ServiceStage==3){
  if(Near(AirPump)&&Held){
   Town->FaceWork(90);Town->Path.Reset();Town->WorkPose=1;
   if(!Pumping)Note=TEXT("保持打气，指示条进入绿区后松开。");
   Pumping=true;Pressure+=Dt*.44f;
  }
  if(Pumping&&(!Held||!Near(AirPump)||Pressure>1)){
   Pumping=false;
   Finished=Pressure>=.58f&&Pressure<=.83f&&Near(AirPump);
   if(!Finished){++ServiceFails;Cue(EStreetCue::Miss);Note=TEXT("气压未达标，重新按住 F，绿区松开。");}
   Pressure=0;
  }
 }
 if(Finished){
  int Before=Life.Cash;Note=PayShift(Life,Hotel);
  if(Note.IsEmpty()){
   int Bonus=!Hotel&&!ServiceFails?7:0;
   Life.Cash+=Bonus;
   Note=FString::Printf(TEXT("本班收入 %d 元%s"),Life.Cash-Before,Bonus?TEXT("（含一次成功奖 7 元）"):TEXT(""));
   Cue(EStreetCue::Paid);Commit();
  }
  ServiceStage=0;Town->WorkPose=0;Town->WheelSpeed=Hotel?0:235;
 }
 if(CounterThanks>0&&!Hotel&&!ServiceStage){
  CounterThanks=FMath::Max(0.f,CounterThanks-Dt);
  Box(310,493,660,76,Ink);Box(310,493,4,76,Gold);
  Text(333,504,Feedback,1.23f,Gold);
  Text(333,537,Life.Stall?FString::Printf(TEXT("已记账    本班 %d 单    库存 %d    累计净收益 %d 元"),Life.Receipts[0].Quantity,Life.Stock,Life.Profit):FString(TEXT("师傅已验收，回到街上可以继续接委托。")),1.05f,Mint);
 }
 auto Tag=[&](FVector2D At,float Z,const FString& Label,bool On){
  FVector2D Pt;
  if(!PlayerOwner->ProjectWorldLocationToScreen(FVector(At.Y,At.X,Z),Pt))return;
  float X=(Pt.X-OX)/S-53,Y=(Pt.Y-OY)/S;
  Box(X,Y,106,35,On?Gold:Ink);Text(X+10,Y+4,Label,1.08f,On?Ink:Paper);
 };
 Tag({-364,98},157,Hotel?TEXT("布草柜"):TEXT("工具台"),ServiceStage==1);
 if(Hotel){
  for(int I=0;I<3;I++)Tag({287.*(I-1),0},119,(BedMask&(1<<I))?TEXT("已换好"):FString::Printf(TEXT("%d 号床"),I+1),ServiceStage==2&&!(BedMask&(1<<I)));
 }else{
  Tag({126,153},163,TEXT("轮轴"),ServiceStage==2);
  Tag({415,-112},165,TEXT("打气筒"),ServiceStage==3);
 }
 Box(19,18,522,58,Ink);Box(19,18,5,58,Gold);
 Text(37,30,Hotel?TEXT("江湾旅社"):TEXT("老周修车"),1.55f,Gold);
 Text(181,32,FString::Printf(TEXT("第 %d 天    %02d:00     ¥ %d"),Life.Day,Life.Hour,Life.Cash),1.25f,Paper);
 Box(1021,18,240,58,Ink);Text(1049,32,ServiceStage?TEXT("[Q]   取消本班"):TEXT("[Q]   返回街道"),1.28f,Mint);
 Box(19,616,1241,88,Ink);Box(19,616,5,88,Gold);
 int Pay=Hotel?(Life.Bond[1]>=2?37:32):Life.Offer(4,Life.Stall?1:0).Income;
 FString Summary=Hotel?FString::Printf(TEXT("整理客房     2 小时    工资 %d 元    已换 %d / 3"),Pay,int(!!(BedMask&1))+int(!!(BedMask&2))+int(!!(BedMask&4))):
  FString::Printf(TEXT("%s    %d 小时    %d 元    手艺 %d / 5"),Life.Stall?TEXT("独立补胎"):TEXT("修车学徒"),Life.Stall?2:3,Pay,Life.Skill);
 Text(39,627,Summary,1.26f,Gold);Text(39,665,SaveFailed?TEXT("保存失败，请检查磁盘。"):Note,1.08f,Paper);
 if(!ServiceStage){
  Box(661,626,241,66,FLinearColor(.05f,.089f,.094f));Text(676,643,Hotel?FString::Printf(TEXT("[2]  住宿   %d 元"),-Life.Offer(1,0).Income):FString(TEXT("[2]  街坊送修")),1.26f,Paper);
 }
 if(ServiceStage>=2){
  Box(580,647,308,16,FLinearColor(.064f,.11f,.13f));
  if(ServiceStage==3){
   Box(580+308*.58f,647,308*.25f,16,Mint);
   Box(580+308*Pressure,640,5,30,Gold);
  }else Box(580,647,308*ServiceTime/1.1f,16,Mint);
 }
 Box(920,626,319,66,FLinearColor(.04f,.106f,.118f));
 const TCHAR* Tip=ServiceStage==0?TEXT("[1]   开始工作"):ServiceStage==1?TEXT("[F]   领取用品"):ServiceStage==2?TEXT("按住 F   完成操作"):TEXT("按住 F   绿区松开");
 Text(940,643,Tip,1.29f,Mint);
}

void ARiverHUD::ServiceTest()
{
 auto Hold=[&](int A,int B,FKey K){
  if(TownFrame!=A&&TownFrame!=B)return;
  bool Press=TownFrame==A;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Tap=[&](int A,FKey K){Hold(A,A+1,K);};
 auto Shot=[&](int Frame,const TCHAR* Name){if(TownFrame==Frame)FScreenshotRequest::RequestScreenshot(Name,false,false);};
 if(TownFrame==6461){Life=FLife{};Town->Switch(false,Town->Door(4));}
 Tap(6465,EKeys::E);Tap(6470,EKeys::One);
 if(TownFrame==6475)Town->Path={Counter(false)};
 Tap(6560,EKeys::F);
 if(TownFrame==6565)Town->Path={WheelBay};
 Hold(6690,6764,EKeys::F);Shot(6732,TEXT("FixWheel.png"));
 if(TownFrame==6770)Town->Path={AirPump};
 Hold(6810,6830,EKeys::F);
 if(TownFrame==6836)UE_LOG(LogTemp,Display,TEXT("CANAL PRESSURE %s"),ServiceStage==3&&ServiceFails==1&&Life.Cash==60?TEXT("PASS"):TEXT("FAIL"));
 Hold(6840,6935,EKeys::F);Shot(6929,TEXT("Gauge.png"));
 if(TownFrame==6940){
  UE_LOG(LogTemp,Display,TEXT("CANAL REPAIR %s stage=%d cash=%d skill=%d"),ServiceStage==0&&Life.Hour==10&&Life.Skill==1&&Life.Cash==85?TEXT("PASS"):TEXT("FAIL"),ServiceStage,Life.Cash,Life.Skill);
 }
 Tap(6944,EKeys::Q);
 if(TownFrame==6950)Town->Switch(false,Town->Door(1));
 Tap(6955,EKeys::E);Tap(6959,EKeys::One);
 for(int I=0;I<3;I++){
  int T=6963+525*I;
  if(TownFrame==T)Town->Path={FVector2D(-143,-259),Counter(true)};
  Tap(T+172,EKeys::F);
  if(TownFrame==T+175)Town->Path={FVector2D(-143,-259),Bed(I)};
  Hold(T+440,T+514,EKeys::F);
 }
 Shot(7952,TEXT("Guesthouse.png"));
 Shot(8544,TEXT("FreshLinen.png"));
 if(TownFrame==8548)UE_LOG(LogTemp,Display,TEXT("CANAL ROOMS %s stage=%d mask=%d cash=%d"),Town->Room==1&&BedMask==7&&!ServiceStage&&Life.Hour==12&&Life.Cash==117?TEXT("PASS"):TEXT("FAIL"),ServiceStage,BedMask,Life.Cash);
 Tap(8552,EKeys::One);Tap(8556,EKeys::Q);Tap(8562,EKeys::Q);
 if(TownFrame==8568){
  UE_LOG(LogTemp,Display,TEXT("CANAL CHECKOUT %s"),Town->Room<0&&Town->Near()==1&&!Town->Carry&&Life.Cash==117&&Life.Hour==12?TEXT("PASS"):TEXT("FAIL"));
 }
 if(TownFrame>=8570)CounterTest();
}


