#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

namespace
{
const TCHAR* RiderNames[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨"),TEXT("许师傅"),TEXT("老周"),TEXT("小满")};
const TCHAR* Stories[]={
 TEXT("天亮前得去码头收网。"),TEXT("住客把车借去买早饭了。"),TEXT("中午还要给工地送面。"),
 TEXT("今晚得骑车去接夜班工友。"),TEXT("来，看看我这辆旧车。"),TEXT("我还剩两条街没送完。")};
const TCHAR* Symptoms[]={
 TEXT("刚打足了气，停一会儿轮胎又扁了。"),TEXT("刹把都捏到底了，车轮还在转。"),TEXT("一踩踏板就空转，过个坎链子就掉。")};
const TCHAR* Names[]={TEXT("内胎漏气"),TEXT("刹车线松"),TEXT("链条脱落")};
const TCHAR* Steps[]={TEXT("听诊"),TEXT("报价"),TEXT("取件"),TEXT("检修"),TEXT("交车")};
const TCHAR* Replies[]={TEXT("这下骑着踏实了，谢谢！"),TEXT("听我说两句就找准了毛病，真有一手。"),TEXT("你给我的街坊价，我记住啦。"),TEXT("等得有点久，好在总算修好了。")};
const FVector2D Workbench(-326,-29),Spokes(205,9),Pedal(60,2),Cylinder(305,-152),Handoff(-63,-128);
FVector2D Destination(const FCounterJob& Job)
{
 if(Job.Step==ECounterStep::Collect)return Workbench;
 if(Job.Step==ECounterStep::Return)return Handoff;
 return Job.Issue==0?Cylinder:Job.Issue==1?Spokes:Pedal;
}
}

void ARiverHUD::CounterHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 auto& J=CounterOrder;
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Hit=[&](float X,float Y,float W,float H){return MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto Tap=[&](float X,float Y,float W,float H){return Click&&Hit(X,Y,W,H);};
 const FLinearColor Ink(.008f,.021f,.024f,.96f),Tile(.039f,.088f,.091f,.98f),Gold(1,.62f,.19f),Paper(1,.96f,.88f),Mint(.32f,.90f,.69f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Label=[&](float X,float Y,const FString& Str,float Size,FLinearColor Color){DrawText(Str,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Button=[&](float X,float Y,float W,const FString& Str,bool Chosen=false){
  bool Hot=Chosen||Hit(X,Y,W,54);Box(X,Y,W,54,Hot?Gold:Tile);
  Label(X+15,Y+13,Str,1.18f,Hot?Ink:Paper);
 };
 if(Key(EKeys::Q)||Tap(1066,16,197,56)){
  Town->Farewell();Town->WheelSpeed=0;J=FCounterJob{};
  Note=TEXT("工单已取消，时间、配件和现金不变。");
  Town->Step(Dt,{},false,Life.Hour,false,false);
  return;
 }
 bool Dialogue=J.Step==ECounterStep::Interview||J.Step==ECounterStep::Estimate;
 bool Links=J.Step==ECounterStep::Tune&&J.Issue==2;
 int Choice=-1;
 for(int K=0;K<3;K++){
  if(Key(K==0?EKeys::One:K==1?EKeys::Two:EKeys::Three)||(Dialogue&&Tap(265+253*K,601,241,54))||
     (Links&&Tap(571+172*K,633,158,54)))Choice=K;
 }
 bool Action=Key(EKeys::F)||Key(EKeys::SpaceBar)||(!Links&&Tap(912,631,329,56));
 bool Held=Down(EKeys::F)||Down(EKeys::SpaceBar)||(Down(EKeys::LeftMouseButton)&&Hit(912,631,329,56));
 FVector2D Axis(0,0);
 if(!Dialogue){
  Axis.X=int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left));
  Axis.Y=int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down));
  auto Goal=Destination(J);
  if(Key(EKeys::T)||Tap(20,83,266,46)||(Click&&MY>145&&MY<535)){
   Town->Path.Reset();
   if(Town->Here.Y>0)Town->Path.Add({Town->Here.X,-64});
   Town->Path.Add({Goal.X,-64});Town->Path.Add(Goal);
  }
 }
 Town->LinksFitted=J.Issue==2?J.Round:4;
 Town->ToolHeld=J.Step==ECounterStep::Tune&&J.Issue!=0;
 Town->Step(Dt,Axis,Down(EKeys::LeftShift),Life.Hour,false,false);
 Town->WorkPose=0;
 if(J.Step==ECounterStep::Interview&&Choice>=0){
  J.Answer=Choice;J.Step=ECounterStep::Estimate;Note.Empty();
 }else if(J.Step==ECounterStep::Estimate&&Choice>=0){
  Note=J.Quote(Life,Choice);
  if(Note.IsEmpty()){
   Note=J.Answer==J.Issue?TEXT("判断正确，去工具台取件。"):FString::Printf(TEXT("老周提醒你检查%s。"),Names[J.Issue]);
   Cue(J.Answer==J.Issue?EStreetCue::Match:EStreetCue::Miss);
  }
 }else if(J.Step==ECounterStep::Collect&&Action){
  if((Town->Here-Workbench).Size()>82)Note=TEXT("靠近工具台，或按 T 自动走过去。");
  else{
   Town->FaceWork(0);Town->Path.Reset();J.Step=ECounterStep::Tune;Cue(EStreetCue::Drop);
   Note=J.Issue==0?TEXT("补好漏点了，去打气筒试压。"):J.Issue==1?TEXT("钢线已取，去车轮前试刹。"):TEXT("链节已取，去踏板前装链。");
  }
 }else if(J.Step==ECounterStep::Tune){
  bool Close=(Town->Here-Destination(J)).Size()<78;
  if(Close){
   Town->FaceWork(J.Issue==0?90:0);
   Town->WorkPose=J.Issue==0?float(Held):1.f;
  }else if(Action||Choice>=0)Note=TEXT("走到金色工位再操作。");
  int Before=J.Misses;
  if(J.Tick(Dt,Close,Action,Held,Choice)){
   if(J.Issue==2)Town->LinksFitted=J.Round;
   Cue(EStreetCue::Match);
   Note=J.Issue==1?TEXT("第一段锁住了，继续试刹。"):TEXT("已接好一节。");
   if(J.Step==ECounterStep::Return){
    Town->WorkPose=0;Town->ToolHeld=false;Town->WheelSpeed=155;
    Note=TEXT("试车通过，找顾客交车后才结算。");
   }
  }else if(Before!=J.Misses){
   Note=TEXT("再试一次，已经完成的步骤会保留。");Cue(EStreetCue::Miss);
  }
  if(J.Step==ECounterStep::Tune)Town->WheelSpeed=J.Issue==1?200-94*J.Round:0;
 }else if(J.Step==ECounterStep::Return&&Action){
  if((Town->Here-Handoff).Size()>72||Town->Arrival<.99f)Note=TEXT("请到顾客身边按 F 交车。");
  else{
   int Before=Life.Cash;
   Note=J.Finish(Life);
   if(Note.IsEmpty()){
    int Reaction=Life.Stall?Life.Receipts[0].Kind:J.Answer==J.Issue?1:3;
    Note=FString::Printf(TEXT("%s收车，本班收入 %d 元。"),RiderNames[J.Client],Life.Cash-Before);
    Feedback=Replies[Reaction];CounterThanks=4.6f;Town->ShowMood(4);Town->Farewell();Commit();Cue(EStreetCue::Paid);
    return;
   }
  }
 }
 int Current=int(J.Step)-1;
 Box(19,17,343,57,Ink);Box(19,17,5,57,Gold);
 Label(35,30,FString::Printf(TEXT("街坊送修   /   %s    ¥ %d"),RiderNames[J.Client],Life.Cash),1.38f,Gold);
 Box(382,17,511,57,Ink);
 for(int K=0;K<5;K++){
  Label(403+100*K,30,FString::Printf(TEXT("%d %s"),K+1,Steps[K]),1.1f,K==Current?Gold:K<Current?Mint:Paper);
  if(K==Current)Box(401+100*K,68,73,3,Gold);
 }
 Box(1066,17,195,57,Ink);Label(1087,31,TEXT("[Q]  取消工单"),1.18f,Paper);
 if(Current<=1){
  Box(19,432,1242,270,Ink);Box(19,432,5,270,Gold);
  int I=J.Client;
  if(Faces)DrawTexture(Faces,OX+40*S,OY+463*S,204*S,204*S,(I%3)/3.f,(I/3)*.5f,1.f/3,.5f);
  Label(266,450,FString::Printf(TEXT("%s    /    交情 %d    /    %02d:00"),RiderNames[I],Life.Bond[I],Life.Hour),1.4f,Gold);
  if(Current==0){
   Label(266,497,FString(Stories[I])+Symptoms[J.Issue],1.29f,Paper);
   Label(266,550,Life.Review(I)?FString(TEXT("老顾客说  “"))+Life.Review(I)+TEXT("”"):FString(TEXT("听听症状，先判断应该检查哪里。")),1.12f,Mint);
   for(int K=0;K<3;K++)Button(265+253*K,601,241,FString::Printf(TEXT("[%d]  %s"),K+1,Names[K]));
  }else{
   int Fee=Life.Offer(4,0).Income;
   if(Life.Stall){
    Label(266,492,FString::Printf(TEXT("本班 %d 单    需 %d 件配件    库存 %d    工具 %d 级"),Life.Clients(),Life.Clients(),Life.Stock,Life.Tools),1.25f,Paper);
    Label(266,532,FString::Printf(TEXT("常规 3 小时。精修多 1 小时，诊断正确加 %d 元。街坊价少收 18 元，交情 +2。"),Life.Tip()),1.09f,Mint);
    Button(265,601,241,FString::Printf(TEXT("[1] 常规   %d 元"),Fee));
    Button(518,601,241,TEXT("[2] 精修诊断"));
    Button(771,601,241,FString::Printf(TEXT("[3] 街坊价   %d 元"),Fee-18));
   }else{
    Label(266,495,FString::Printf(TEXT("学徒跟班 3 小时    工钱 %d 元    手艺 +1（最高 5）"),Fee),1.25f,Paper);
    Label(266,536,TEXT("判断正确且操作不失误，额外奖励 7 元。开摊后可自己报价。"),1.12f,Mint);
    Button(265,601,241,TEXT("[1] 接下这单"));
   }
   Label(266,564,Note,1.08f,Gold);
  }
  return;
 }
 auto Goal=Destination(J);
 bool Close=(Town->Here-Goal).Size()<78;
 FString Where=Current==2?TEXT("工具台"):Current==4?RiderNames[J.Client]:J.Issue==0?TEXT("打气筒"):J.Issue==1?TEXT("前轮"):TEXT("踏板");
 Box(20,83,266,46,Ink);Label(35,94,FString(TEXT("[T]   前往"))+Where,1.17f,Mint);
 FVector2D Pt;
 FVector2D Marker=Current==4?FVector2D(-142,-128):Current==2?FVector2D(-364,95):J.Issue==0?FVector2D(402,-155):J.Issue==1?FVector2D(229,114):FVector2D(42,111);
 if(PlayerOwner->ProjectWorldLocationToScreen(FVector(Marker.Y,Marker.X,Current==4?218:167),Pt)){
  Box((Pt.X-OX)/S-54,(Pt.Y-OY)/S,108,36,Gold);
  Label((Pt.X-OX)/S-43,(Pt.Y-OY)/S+6,Where,1.05f,Ink);
 }
 Box(19,587,1242,116,Ink);Box(19,587,5,116,Gold);
 Label(38,603,FString::Printf(TEXT("%s    /    %s    /    失误 %d 次"),Names[J.Issue],Life.Stall?J.Rate==1?TEXT("精修"):J.Rate==2?TEXT("街坊价"):TEXT("常规"):TEXT("跟班"),J.Misses),1.2f,Gold);
 Label(38,646,Note,1.08f,Paper);
 if(Current==3&&J.Issue==2){
  Label(572,599,FString::Printf(TEXT("装链 %d / 4    按亮起的编号接合下一节"),J.Round),1.11f,Mint);
  for(int K=0;K<3;K++)Button(571+172*K,633,158,FString::Printf(TEXT("[%d]  链节"),K+1),Close&&J.Link()==K);
 }else{
  if(Current==3){
   Label(460,602,J.Issue==0?TEXT("试压   /   进入绿区松开"):FString::Printf(TEXT("试刹 %d / 2    进入绿区按 F"),J.Round),1.1f,Mint);
   Box(461,656,408,14,Tile);
   Box(461+408*(J.Issue==0?.58f:J.Center()-.115f),656,J.Issue==0?102:94,14,Mint);
   Box(461+408*J.Needle,647,5,32,Gold);
  }else Label(477,646,Current==2?TEXT("取件后再前往检修位置"):TEXT("交车后结算本班收入"),1.05f,Mint);
  Button(912,631,329,Current==2?TEXT("[F]   领取配件"):Current==4?TEXT("[F]   交车收款"):J.Issue==0?TEXT("按住 F   试压"):TEXT("[F]    捏刹把"));
 }
}

void ARiverHUD::CounterTest()
{
 auto Hold=[&](int At,int End,FKey K){
  if(TownFrame!=At&&TownFrame!=End)return;
  bool On=TownFrame==At;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Tap=[&](int At,FKey K){Hold(At,At+1,K);};
 auto Shot=[&](int At,const TCHAR* File){if(TownFrame==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(TownFrame==8570){
  UE_LOG(LogTemp,Display,TEXT("CANAL PRICING %s"),FCounterJob::Test()?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};Life.Skill=5;Life.Stall=1;Town->Switch(false,Town->Door(4));
 }
 Tap(8574,EKeys::E);Tap(8578,EKeys::Two);
 Shot(8682,TEXT("Intake.png"));Tap(8691,EKeys::Three);Shot(8698,TEXT("Estimate.png"));
 Tap(8702,EKeys::Two);Tap(8707,EKeys::T);Tap(8820,EKeys::F);Tap(8825,EKeys::T);
 Shot(8946,TEXT("Chain.png"));
 Tap(8950,EKeys::Two);Tap(8955,EKeys::One);Tap(8960,EKeys::Two);Tap(8965,EKeys::Three);Shot(8968,TEXT("Drive.png"));Tap(8970,EKeys::Two);
 Tap(8975,EKeys::T);Shot(9040,TEXT("HandBack.png"));Tap(9044,EKeys::F);Shot(9050,TEXT("PaidRepair.png"));
 if(TownFrame==9054){
  bool Pass=Town->LinksFitted==4&&CounterOrder.Misses==1&&Life.Cash==225&&Life.Stock==3&&Life.Sales==3&&Life.Hour==11&&Life.Profit==165&&Life.Bond[3]==1&&Life.Review(3)&&!CounterOrder.Active();
  UE_LOG(LogTemp,Display,TEXT("CANAL CHAIN %s step=%d round=%d cash=%d parts=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),int(CounterOrder.Step),CounterOrder.Round,Life.Cash,Life.Stock);
 }
 Tap(9058,EKeys::Two);Tap(9061,EKeys::One);Tap(9065,EKeys::Three);
 Tap(9069,EKeys::Q);
 if(TownFrame==9074){
  bool Ok=!CounterOrder.Active()&&Life.Cash==225&&Life.Stock==3&&Life.Receipts.Num()==1&&Life.Hour==11;
  UE_LOG(LogTemp,Display,TEXT("CANAL ABORT %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
  CounterThanks=0;Life=FLife{};Life.Day=3;Life.Stall=1;Life.Skill=5;
 }
 Tap(9079,EKeys::Two);Tap(9083,EKeys::Two);Tap(9087,EKeys::Three);Tap(9091,EKeys::T);
 Tap(9187,EKeys::F);Tap(9191,EKeys::T);
 if(TownFrame>=9298&&TownFrame<9500&&TownFrame%4==0){
  if(CounterOrder.Step==ECounterStep::Tune&&FMath::Abs(CounterOrder.Needle-CounterOrder.Center())<.068f)Hold(TownFrame,TownFrame+1,EKeys::F);
 }
 if(TownFrame>=9299&&TownFrame<9501&&TownFrame%4==1&&PlayerOwner->IsInputKeyDown(EKeys::F))Hold(TownFrame-1,TownFrame,EKeys::F);
 Shot(9321,TEXT("Brake.png"));Tap(9502,EKeys::T);Tap(9601,EKeys::F);
 if(TownFrame==9606){
  bool Ok=!CounterOrder.Active()&&Life.Cash==136&&Life.Stock==4&&Life.Receipts.Num()==1&&Life.Receipts[0].Kind==2&&Life.Bond[5]==2;
  UE_LOG(LogTemp,Display,TEXT("CANAL BRAKE %s step=%d round=%d cash=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),int(CounterOrder.Step),CounterOrder.Round,Life.Cash);
  CounterThanks=0;Life=FLife{};Life.Day=2;
 }
 Tap(9612,EKeys::Two);Tap(9616,EKeys::One);Tap(9620,EKeys::One);Tap(9624,EKeys::T);
 Tap(9710,EKeys::F);Tap(9714,EKeys::T);Hold(9895,9985,EKeys::F);Tap(9990,EKeys::T);Tap(10104,EKeys::F);
 if(TownFrame==10110){
  bool Ok=!CounterOrder.Active()&&Life.Cash==92&&Life.Hour==10&&Life.Skill==1&&Life.Receipts.IsEmpty();
  UE_LOG(LogTemp,Display,TEXT("CANAL MENTOR %s step=%d cash=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),int(CounterOrder.Step),Life.Cash);
 }
 Tap(10116,EKeys::Q);
 if(TownFrame>=10130)BinderyTest();
}

