#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARiverHUD::FreightHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 if(Town->Room==15){PhotoHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Speaker>=0){NeighborHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 auto& J=LiftJob;
 auto& Log=Life.Freight;
 bool OnQuay=Town->Room==11;
 const FLinearColor Ink(.012f,.028f,.049f,.97f),Slate(.043f,.102f,.148f,.99f),Gold(1,.68f,.25f),Mint(.41f,.94f,.83f),White(1,.94f,.84f);
 const TCHAR* CargoNames[]={TEXT("零件"),TEXT("新茶"),TEXT("鲜果")};
 auto Box=[&](float X,float Y,float W,float H,FLinearColor Color){DrawRect(Color,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Msg,float Size,FLinearColor Color){DrawText(Msg,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Over=[&](float X,float Y,float W,float H){return MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto Hit=[&](float X,float Y,float W,float H){return Click&&Over(X,Y,W,H);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Button=[&](int X,int Y,int W,const FString& Caption){
  bool Hot=Over(X,Y,W,48);
  Box(X,Y,W,48,Hot?Gold:Slate);Text(X+13,Y+10,Caption,1.17f,Hot?Ink:White);
 };
 auto Refresh=[&](){Town->Step(0,{},false,Life.Hour,Life.Day%3==0,false);};
 FVector2D Axis(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
 if(!OnQuay||!Axis.IsNearlyZero())FindCourier=false;
 bool PierEdge=OnQuay&&Town->Here.Y< -463;
 bool Back=Key(EKeys::Q)||Hit(1051,17,209,48)||(PierEdge&&(Key(EKeys::E)||Hit(1043,633,196,48)));
 bool Action=Key(EKeys::F)||Key(EKeys::SpaceBar);
 bool Guide=Key(EKeys::T);
 bool Slow=Down(EKeys::LeftShift)||Down(EKeys::RightShift);
 AdviceTime=FMath::Max(0.f,AdviceTime-Dt);
 if(Back){
  FindCourier=false;
  if(ShowBill)ShowBill=false;
  else if(J.Active()){
   J=FFreight{};Town->Path.Reset();Note=TEXT("本批已撤回，未扣垫款和工时。");
  }else if(OnQuay){
   Favor=FQuayFavor{};Town->EastRoom(10);Town->CrossBank(false);Refresh();
   Note=TeaPreview?TEXT("试做结束，回到南桥。"):TEXT("已使用返程票，回到南桥渡口。");TeaPreview=false;return;
  }else{
   Town->EastRoom(11);J=FFreight{};Refresh();Note=TEXT("回到东岸街，按 Q 免费返航。");return;
  }
 }else if(!J.Active()&&(Key(EKeys::L)||Hit(810,17,225,48))){
   FindCourier=false;ShowBill=!ShowBill;Town->Path.Reset();
 }else if(!ShowBill&&OnQuay){
  if(Key(EKeys::Three)||Hit(590,17,205,48)){
   FindCourier=false;Town->Path.Reset();
   if(Town->Here.Y>=-275)Town->Path.Add({0,-220});
   Town->Path.Add({0,-519});Note=TEXT("去栈桥，走到船边按 E 免费返航。");
  }
  if(Key(EKeys::Six)||Hit(810,61,225,48)){
   FindCourier=false;Town->Path.Reset();Photo=FPhotoSession{};
   Town->EnterPhoto(4);Note=TEXT("三位街坊的摄影委托，按 1 开始。");return;
  }
  if(Key(EKeys::Five)||Hit(653,561,135,48)){
   FindCourier=false;Town->Path.Reset();
   if(Town->Here.Y< -275)Town->Path.Add({0,-220});
   Town->Path.Add({916,59});Note=TEXT("沿街去南江船厂，走到门口按 E。");
  }
  if(Key(EKeys::Four)||Hit(510,633,112,48)){
   FindCourier=false;Town->Path.Reset();Town->Path.Add({0,59});Note=TEXT("前往江湾泵房，到门口按 E。");
  }
  if(Key(EKeys::One)||Hit(629,633,194,48)||Key(EKeys::Two)||Hit(836,633,194,48)){
   FindCourier=false;
   bool Left=Key(EKeys::One)||Hit(629,633,194,48);
   Town->Path.Reset();if(Town->Here.Y< -275)Town->Path.Add({0,-220});Town->Path.Add({Left?-412.:412.,61});
   Note=Left?TEXT("正往茶坊走，到门口按 E。"):TEXT("正往货栈走，到门口按 E。");
  }
  if(Key(EKeys::E)||Hit(1043,633,196,48)){
   auto Here=Town->Here;
   if(FMath::Abs(Here.X-916)<95&&Here.Y> -13){
    Town->EastRoom(14);Assembly=FFitting{};HoldSocket=false;
    Refresh();Town->FitMachine(Assembly,0);
    Note=TEXT("老周在等你。按 R 听他讲要领，或按 1、2 选单。");return;
   }
   if(FMath::Abs(Here.X)<90&&Here.Y> -13){
    Town->EastRoom(13);Water=FPumpBoard{};Water.Arrange(Life);
    Refresh();Town->PumpView(Water);Note=TEXT("老周在调泵，按 E 帮忙接通九段水管。");return;
   }
   if(FMath::Abs(FMath::Abs(Here.X)-412)<96&&Here.Y> -13){
    bool Store=Here.X>0;
    Town->EastRoom(Store?12:10);Refresh();Tea=FTeaShift{};J=FFreight{};
    Note=Store?TEXT("小满在等回程货。选一批，装好两箱。"):TEXT("兰姨正在等新茶。");
    return;
   }
   Note=TEXT("按 1、2、4 或 5 走到门口再按 E。");
  }
  if(Key(EKeys::R)||Hit(1026,561,211,48)){
   FindCourier=false;
   Town->BeginInterview(Town->EastFriend());
   if(Town->Speaker>=0){
    Topic=0;QuayReply.Empty();AdviceTime=0;
    NeighborHUD(OX,OY,S,MX,MY,false,Dt);return;
   }
   Note=TEXT("先按 T 找小满，或按 Y 找老周，走近后按 R。");
  }
  bool Zhou=Key(EKeys::Y)||Hit(796,561,217,48);
  if(Guide||Hit(36,632,232,48)||Zhou){
   GuideIndex=Zhou?0:1;
   Town->Path.Reset();
   FindCourier=true;
   
   Note=Zhou?TEXT("去找老周，靠近按 R 聊聊。"):TEXT("去找小满，靠近按 R 聊聊。");
  }
  if(FindCourier){
   Town->Path.Reset();auto Destination=Town->EastWalker(GuideIndex);
   if(Town->Here.Y< -275)Town->Path.Add({0,-220});
   if((Town->Here-Destination).Size()>69)Town->Path.Add(Destination);
   else FindCourier=false;
  }
  if(Action||Hit(281,632,222,48)){
   int Id=Town->EastFriend();
   if(Id>=0){
    Town->Path.Reset();Town->GreetEast();AdviceTime=4;
    Note=Id==4?TEXT("老周说，先松方向键，按住 Shift 稳住吊钩，等灯绿了再下钩。"):
     FString::Printf(TEXT("小满说，这班南桥缺%s，收货价多 13 元。%s"),CargoNames[(Life.Day+Life.Hour/2)%3],Life.Day%3==0?TEXT("雨天鲜果易坏，得压价。"):TEXT("帮我把货捎上船吧。"));
   }else Note=TEXT("靠近老周或小满再按 F。按 T 去找小满。");
  }
 }else if(!ShowBill){
  if(!J.Active()){
   for(int I=0;I<3;I++)if(Key(I==0?EKeys::One:I==1?EKeys::Two:EKeys::Three)||Hit(36+I*404,587,392,48)){
    Note=J.Begin(Life,I,TeaPreview);
    if(Note.IsEmpty()){
     Town->Path.Reset();Town->Path.Add({-8,-220});
     Note=TEXT("去操作台，按 WASD 移动吊钩到进货 1。");
    }
   }
  }else if(Town->Path.IsEmpty()){
   if(Guide||Hit(802,633,209,48))J.Guide();
   if(Action||Hit(1021,633,216,48)){
    if(J.Phase!=ELiftPhase::Seek)Note=TEXT("吊钩正在升降。");
    else if(!J.Engage()){Note=TEXT("位置或摆幅不合适，松开方向，按 Shift 稳钩。");Cue(EStreetCue::Miss);}
    else{Note=J.Loaded?TEXT("正在落箱。"):TEXT("正在吸附货箱。");Cue(EStreetCue::Drop);}
   }
   bool Had=J.Loaded;
   if(!J.Step(Dt,Axis,Slow,Life))Note=TEXT("状态已变，已撤单，不扣费用。");
   else if(!J.Active()){
    bool Done=Favor.Deliver(J);
    if(J.Demo)Note=FString::Printf(TEXT("练习结束，精准 %d 箱。未扣工时和货款。"),J.Stars);
    else{
     Note=FString::Printf(TEXT("货已发往南桥。精准 %d 箱，本批净赚 %d 元。按 L 查运单。"),J.Stars,J.Net());
     Town->ShowMood(2);Commit();Cue(EStreetCue::Paid);Unload.Add(J.Type,J.Net());
    }
    if(!J.Demo&&J.Type==0&&Life.Hour<=20)Note+=TEXT(" 现在去船厂可多拿 10 元。");
    if(Done)Note+=TEXT(" 回东岸找委托人交差。");
   }else if(J.Loaded!=Had)Note=J.Loaded?TEXT("已吸住货箱，升起后送去右侧指定船位。"):TEXT("第一箱装好。去左侧吊起第二箱。");
  }
 }
 bool Driving=J.Active()&&Town->Path.IsEmpty();
 if(Driving)Town->FaceWork(0);
 Town->Drive(Driving,Driving?J.Velocity/344.:FVector2D::ZeroVector);
 Town->Step(Dt,(J.Active()||ShowBill)?FVector2D::ZeroVector:Axis,Slow,Life.Hour,Life.Day%3==0,false);
 if(OnQuay)Town->QuayWalk(Dt);else Town->FreightView(J,Dt);
 Box(19,17,551,48,Ink);Box(19,17,5,48,Gold);
 Text(35,25,FString::Printf(TEXT("%s  /  第 %d 天  %02d:00    ¥ %d  %s"),OnQuay?TEXT("东岸街"):TEXT("顺风货栈"),Life.Day,Life.Hour,Life.Cash,TeaPreview?TEXT("  试做"):TEXT("")),1.28f,Gold);
 Button(1051,17,209,ShowBill?TEXT("[Q]  收起"):J.Active()?TEXT("[Q]  取消本批"):OnQuay?TEXT("[Q]  返回渡口"):TEXT("[Q]  返回东岸街"));
 if(!J.Active())Button(810,17,225,ShowBill?TEXT("[L]  关闭运单"):TEXT("[L]  运单与收益"));
 if(ShowBill){
  Box(264,155,752,374,Ink);Box(264,155,752,6,Gold);
  Text(297,184,TEXT("顺风货栈   /   回程运单"),1.69f,Gold);
  Text(297,248,FString::Printf(TEXT("已装船 %d 批    累计净收入 %d 元"),Log.Trips,Log.Total),1.38f,Mint);
  if(Log.Trips){
   Text(297,307,FString::Printf(TEXT("最近一单    第 %d 天 %02d:00    %s两箱    精准 %d 箱"),Log.Day,Log.Hour,CargoNames[Log.Type],Log.Stars),1.27f,White);
   Text(297,369,FString::Printf(TEXT("回款 %d  +  奖金 %d  -  垫款 %d  =  净收入 %d 元"),J.Sale(Log.Day,Log.Hour-2,Log.Type),J.Bonus(Log.Type)*Log.Stars,J.Cost(Log.Type),Log.Paid),1.34f,Gold);
  }else Text(297,320,TEXT("还没接过正式运单。去右侧的顺风货栈看看。"),1.21f,White);
  Text(297,454,TEXT("试做不入账。船票另付，计入现金收支。"),1.16f,Mint);
  return;
 }
 Box(19,552,1242,151,Ink);Box(19,552,5,151,Gold);
 if(Favor.Owner>=0&&!Favor.Closed){
  Box(19,76,569,40,Ink);Text(34,82,Favor.Hint(),1.13f,Mint);
 }
 if(OnQuay){
  Button(810,61,225,TEXT("[6] 江岸照相馆"));
  Button(653,561,135,TEXT("[5] 船厂"));Button(796,561,217,TEXT("[Y]  找老周"));
  Button(1026,561,211,Town->EastFriend()==4?TEXT("[R]  和老周聊"):Town->EastFriend()==5?TEXT("[R]  和小满聊"):TEXT("[R]  近身交谈"));
  Button(590,17,205,TEXT("[3]  去栈桥"));
  Text(37,566,PierEdge?TEXT("返程船已靠岸    /    按 E 回南桥，返程前记得交差"):TEXT("东岸街    /    茶坊   ·   泵房   ·   货栈   ·   船厂"),1.35f,Gold);
  Text(37,598,Note,1.15f,AdviceTime>0?Mint:White);
  Button(36,632,232,TEXT("[T]  找小满"));Button(281,632,222,Town->EastFriend()==4?TEXT("[F]  问老周"):TEXT("[F]  问行情"));
  Button(510,633,112,TEXT("[4] 泵房"));Button(629,633,194,TEXT("[1]  去茶坊"));Button(836,633,194,TEXT("[2]  去货栈"));Button(1043,633,196,PierEdge?TEXT("[E]  上船"):TEXT("[E]  进门"));return;
 }
 if(!J.Active()){
  Text(36,557,TeaPreview?TEXT("免费练吊车    /    可任选一单练习，不计工时和收支"):TEXT("回程带货   /   选一单装两箱，耗时 2 小时，体力 -13，饱腹 -11，最晚 20 点上工"),1.17f,Mint);
  for(int I=0;I<3;I++){
   int Cost=J.Cost(I),Sale=J.Sale(Life.Day,Life.Hour,I);
   Button(36+I*404,587,392,FString::Printf(TEXT("[%d] %s  垫 %d  净赚 %d–%d"),I+1,CargoNames[I],Cost,Sale-Cost,Sale-Cost+2*J.Bonus(I)));
  }
  Text(37,652,SaveFailed?TEXT("保存失败，请检查磁盘。"):Note,1.15f,Gold);
  return;
 }
 auto Offset=J.Target()-J.Hook();
 bool Moving=J.Phase!=ELiftPhase::Seek||!Driving;
 Box(588,17,445,48,Ink);Text(605,26,FString::Printf(TEXT("%s   第 %d 箱    精准 %d    失误 %d"),CargoNames[J.Type],J.Count+1,J.Stars,J.Errors),1.23f,White);
 Text(36,561,FString::Printf(TEXT("%s %d    /    %s %.0f cm    %s %.0f cm    摆幅 %.0f cm"),J.Loaded?TEXT("装船"):TEXT("进货"),1+(J.Loaded?J.Lane(J.Count):J.Count),Offset.X<0?TEXT("向左"):TEXT("向右"),FMath::Abs(Offset.X),Offset.Y<0?TEXT("向下"):TEXT("向上"),FMath::Abs(Offset.Y),J.Swing.Size()),1.37f,Gold);
 Text(970,561,Moving?TEXT("操作中"):J.Aligned()?TEXT("已稳钩，可以按 F"):J.Auto?TEXT("自动对位中"):TEXT("等待对准"),1.28f,J.Aligned()?Mint:Gold);
 Text(36,597,FString::Printf(TEXT("WASD 移动    Shift 微调 / 稳钩    F 下钩    手动一次对准每箱加 %d 元    T 辅助或下错钩失去本箱奖金"),J.Bonus(J.Type)),1.12f,Mint);
 Text(36,648,Note,1.14f,White);
 Button(802,633,209,TEXT("[T]  辅助对位"));Button(1021,633,216,J.Loaded?TEXT("[F]  放箱"):TEXT("[F]  取箱"));
}
