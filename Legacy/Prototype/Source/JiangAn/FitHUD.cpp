#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARiverHUD::FitHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 auto& J=Assembly;
 using Phase=ESocketStep;
 const TCHAR* Buyers[]={TEXT("江湾一号"),TEXT("东岸货轮"),TEXT("南桥客渡")};
 const FLinearColor Ink(.012f,.028f,.049f,.97f),Slate(.043f,.102f,.148f,.99f),Gold(1,.68f,.25f),Mint(.41f,.94f,.83f),White(1,.94f,.84f),Red(1,.36f,.25f);
 auto Box=[&](float X0,float Y,float W,float H,FLinearColor Color){DrawRect(Color,OX+X0*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X0,float Y,const FString& Msg,float Size,FLinearColor Color){DrawText(Msg,Color,OX+X0*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Over=[&](float X0,float Y,float W){return MX>=X0&&MX<X0+W&&MY>=Y&&MY<Y+49;};
 auto Hit=[&](float X0,float Y,float W){return Click&&Over(X0,Y,W);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Button=[&](int X0,int Y,int W,const FString& Caption,bool Focus=false){
  bool Hot=Over(X0,Y,W)||Focus;
  Box(X0,Y,W,49,Hot?Gold:Slate);Text(X0+13,Y+10,Caption,1.16f,Hot?Ink:White);
 };
 FVector2D Axis{};
 if(Key(EKeys::Q)||Hit(1041,17,219)){
  HoldSocket=false;
  if(J.Active()){
   J=FFitting{};Town->Path.Reset();Note=TEXT("已撤班，未记工时，也没有扣备料金。");
  }else{
   Town->EastRoom(11);Town->Step(0,{},false,Life.Hour,Life.Day%3==0,false);
   Note=TEXT("回到东岸街。按 2 去货栈，或按 Q 返航。");return;
  }
 }else if(!J.Active()){
  Axis=FVector2D(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
  if(Key(EKeys::R)||Hit(1011,577,228)){
   Note=TEXT("老周说，照黄圈交叉上紧，指针进绿区就松手。按 T 我帮你上一颗，不算精准。");
   Town->GreetEast();
  }
  bool Fast=Key(EKeys::Two)||Hit(515,577,484);
  if(Fast||Key(EKeys::One)||Hit(36,577,466)){
   Note=J.Start(Life,TeaPreview,Fast);
   if(J.Active()){
    Axis=FVector2D::ZeroVector;
    Town->Path.Reset();
    if(Town->Here.Y>23)Town->Path.Add({Town->Here.X,-55});
    Town->Path.Add({-20,22});
    Note=TEXT("正走向检修台，备料金在交工时结清。");
   }
  }
 }else if(J.Step==Phase::Walk){
  if(Town->Path.IsEmpty()){
   if((Town->Here-FVector2D(-20,22)).Size()<1){J.Arrive();Note=TEXT("按黄圈标记选择第一颗螺栓。");}
   else{J=FFitting{};Note=TEXT("没到检修台，重新选单即可。");}
  }
 }else if(J.Step==Phase::Inspect){
  J.Advance(Dt,false);
  if(Key(EKeys::E)||Hit(992,626,246)){
   if(J.Collect(Life)){
    Note=J.Demo?FString::Printf(TEXT("试做完成，精准 %d 颗，未扣工时和费用。"),J.Mark):
      FString::Printf(TEXT("交付%s，精准 %d 颗，实收 %d 元。%s"),Buyers[J.Client],J.Mark,J.Wage(),J.Mark==4?TEXT("老周夸你手稳。"):TEXT(""));
    if(!J.Demo){Town->ShowMood(2);Commit();}
   }else Note=TEXT("状态有变化，请按 Q 取消本单。");
  }
 }else{
  if(J.Step==Phase::Select){
   const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
   for(int I=0;I<4;I++)if(Key(Keys[I])||Hit(37+I*141,628,130)){
    if(J.Choose(I))Note=TEXT("扳手就位后，按住 F 加力，进绿区松开。");
    else Note=J.Lit(I)?TEXT("这颗已经拧好了。"):TEXT("次序错了，看黄圈。当前这颗失去精准奖。");
    break;
   }
  }
  if(Key(EKeys::T)||Hit(1014,628,223)){
   J.Help();
   if(J.Helper){Town->GreetEast();Note=TEXT("老周在旁边报数，这颗按提示自动拧好。");}
  }
  if(Hit(613,628,384))HoldSocket=true;
  if(!Down(EKeys::LeftMouseButton))HoldSocket=false;
  auto Before=J.Step;
  bool Held=Down(EKeys::F)||Down(EKeys::SpaceBar)||HoldSocket;
  if(!Held)J.WaitRelease=false;
  J.Advance(Dt,Held&&!J.WaitRelease);
  if(J.Step==Phase::Rewind&&Before==Phase::Pull){
   J.WaitRelease=true;Note=J.Force<J.Goal()?TEXT("松早了，等回位后再试。"):TEXT("用力过头了，等回位后再试。");HoldSocket=false;
  }
  if(J.Step==Phase::Select&&Before==Phase::Pull){
   Note=TEXT("已就位。按照黄圈提示选择下一颗。");HoldSocket=false;
  }
  if(J.Step==Phase::Inspect){HoldSocket=false;Town->GreetEast();}
  if(J.Step==Phase::Ready&&Before==Phase::Rewind)Note=TEXT("扳手已复位。按住 F 重新加力，或按 T 请老周帮忙。");
 }
 Town->FitMachine(J,Dt);
 Town->Step(Dt,Axis,false,Life.Hour,Life.Day%3==0,false);
 Town->FitView(Dt);
 Box(19,17,410,49,Ink);Box(19,17,5,49,Gold);
 Text(35,26,FString::Printf(TEXT("南江船厂   /   第 %d 天   %02d:00    ¥ %d  %s"),Life.Day,Life.Hour,Life.Cash,TeaPreview?TEXT("试做"):TEXT("")),1.27f,Gold);
 Button(1041,17,219,J.Active()?TEXT("[Q]  取消本班"):TEXT("[Q]  回东岸街"));
 Box(19,528,1242,172,Ink);Box(19,528,5,172,Gold);
 if(!J.Active()){
  Box(19,79,538,42,Ink);
  bool Paired=!TeaPreview&&FFitting::Match(Life);
  Text(34,87,Paired?TEXT("零件回单已到   /   现在接检修单，额外加 10 元"):TEXT("配套单   /   货栈送完零件，同一小时接检修单多 10 元"),1.13f,Paired?Gold:White);
  Text(36,539,TEXT("甲板检修   /   耗时 2 小时，体力 -13、饱腹 -9，最晚 20 点开工。快修需备 22 元，失误时扣一次。"),1.15f,Mint);
  Button(36,577,466,TEXT("[1]  常规     68 元   每颗精准 +5"));
  Button(515,577,484,TEXT("[2]  快修     82 元   每颗精准 +8"));
  Button(1011,577,228,TEXT("[R]  问老周"));
  Text(36,645,SaveFailed?TEXT("保存失败，请检查磁盘。"):Note,1.21f,Gold);return;
 }
 Box(564,17,464,49,Ink);
 Text(591,27,FString::Printf(TEXT("%s   /   %s    已装 %d / 4    精准 %d"),Buyers[J.Client],J.Urgent?TEXT("快修"):TEXT("常规"),J.Done,J.Mark),1.18f,Mint);
 if(J.Step==Phase::Inspect){
  Text(36,546,TEXT("四颗螺栓均已就位   /   按 E 交工"),1.44f,Mint);
  Text(36,591,FString::Printf(TEXT("工钱 %d   +   精准 %d   +   配套 %d   -   损耗 %d   =   %d 元"),J.Urgent?82:68,(J.Urgent?8:5)*J.Mark,J.Extra(),J.Errors?J.Deposit():0,J.Wage()),1.34f,White);
  Text(36,639,J.Demo?TEXT("试做不记收支。"):TEXT("交工前取消不会扣款。"),1.14f,Gold);Button(992,626,246,TEXT("[E]  交工结算"),true);return;
 }
 bool Choosing=J.Step==Phase::Select;
 const TCHAR* Label=Choosing?TEXT("选择螺栓"):J.Step==Phase::Attach?TEXT("落套中"):J.Step==Phase::Rewind?TEXT("回位中"):J.Step==Phase::Walk?TEXT("就位中"):J.Helper?TEXT("老周辅助"):J.Step==Phase::Ready?TEXT("按住 F 加力"):J.Inside()?TEXT("现在松手"):TEXT("正在加力");
 Text(37,540,FString::Printf(TEXT("%s   /   %d 号    目标 %d 到 %d    当前 %.0f"),Label,J.Next()+1,J.Goal()-J.Tolerance(),J.Goal()+J.Tolerance(),Choosing?0.f:J.Force),1.21f,Gold);
 Text(37,584,Note,1.13f,White);
 Box(626,549,594,18,Slate);float L=626+(J.Goal()-J.Tolerance())*5.94f;
 Box(L,549,J.Tolerance()*11.88f,18,Mint);
 float Pointer=626+(Choosing?0:J.Force)*5.94f;
 Box(Pointer-3,540,6,36,Gold);
 Text(627,583,TEXT("按住 F 加力，进绿区松开    /    T 帮一颗，不计精准"),1.13f,Mint);
 for(int I=0;I<4;I++)Button(37+I*141,628,130,FString::Printf(TEXT("[%d]  %s"),I+1,J.Lit(I)?TEXT("完成"):I<2?(I?TEXT("右上"):TEXT("左上")):I%2?TEXT("右下"):TEXT("左下")),Choosing&&I==J.Next());
 Button(613,628,384,TEXT("[F]  按住加力  /  松开锁定"),J.Inside()&&J.Step==Phase::Pull);
 Button(1014,628,223,TEXT("[T]  请老周帮忙"));
}
