#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARiverHUD::PumpHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 const FLinearColor Ink(.012f,.028f,.049f,.97f),Slate(.043f,.102f,.148f,.99f),Gold(1,.68f,.25f),Mint(.41f,.94f,.83f),White(1,.94f,.84f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor Color){DrawRect(Color,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Msg,float Size,FLinearColor Color){DrawText(Msg,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Over=[&](float X,float Y,float W){return MX>=X&&MX<X+W&&MY>=Y&&MY<Y+49;};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Button=[&](int X,int Y,int W,const TCHAR* Caption){
  bool Hot=Over(X,Y,W);
  Box(X,Y,W,49,Hot?Gold:Slate);Text(X+13,Y+10,Caption,1.16f,Hot?Ink:White);
 };
 auto& B=Water;B.Advance(Dt);
 FVector2D Axis{};
 if(Key(EKeys::Q)||(Click&&Over(1014,17,243))){
  if(B.Active){B.Arrange(Life);Note=TEXT("已取消。没有扣工时和体力。");}
  else{Town->EastRoom(11);Town->Step(0,{},false,Life.Hour,Life.Day%3==0,false);Note=TEXT("返回东岸街。");return;}
 }else if(!B.Active){
  Axis={double(Down(EKeys::D)||Down(EKeys::Right))-(Down(EKeys::A)||Down(EKeys::Left)),double(Down(EKeys::W)||Down(EKeys::Up))-(Down(EKeys::S)||Down(EKeys::Down))};
  if(Key(EKeys::E)||(Click&&Over(988,627,251))){
   Note=B.Start(Life,TeaPreview);
   if(B.Active){Axis=FVector2D::ZeroVector;Note=TEXT("从左上进水，到右下出水。经过全部九格，亮起九盏绿灯。");}
  }
 }else{
  int Column=B.Cursor%3,Y=B.Cursor/3;
  Column+=int(Key(EKeys::Right)||Key(EKeys::D))-int(Key(EKeys::A)||Key(EKeys::Left));
  Y+=int(Key(EKeys::Down)||Key(EKeys::S))-int(Key(EKeys::W)||Key(EKeys::Up));
  B.Cursor=FMath::Clamp(Y,0,2)*3+FMath::Clamp(Column,0,2);
  bool Rotate=false;
  if(Click)for(int I=0;I<9;I++){
   FVector Pos=Project(FVector(138,66*(I%3-1),199-66*(I/3)));
   FVector Edge=Project(FVector(138,66*(I%3-1)+33,199-66*(I/3)));
   if(Pos.Z>0&&FMath::Abs(Pos.X-OX-MX*S)<Edge.X-Pos.X&&FMath::Abs(Pos.Y-OY-MY*S)<Edge.X-Pos.X){B.Cursor=I;Rotate=true;break;}
  }
  if(Key(EKeys::E)||(Click&&Over(988,627,251))){
   if(B.Finish(Life)){
    Note=B.Demo?TEXT("九段通水，练习完成。未计工时和收入。"):FString::Printf(TEXT("检修完成，收入 %d 元。%s"),B.Wage(),B.Wage()==54?TEXT("老周认可你的手艺。"):TEXT(""));
    if(!B.Demo)Commit();
   }else Note=TEXT("还有管口没接好。沿着亮灯的管子往下找。");
  }else if(Key(EKeys::T)||(Click&&Over(791,627,186))){
   if(B.Remain<=0){
    for(int I=0;I<9;I++)if(B.Ports(I,B.Rot[I])!=B.Ports(I,B.Solution[I])){
     B.Cursor=I;B.Hint=true;B.Turn(((B.Solution[I]+4-B.Rot[I])&3)==3?-1:1);
     Note=TEXT("老周帮你调了一步。继续按 T 可再帮一步，本班按基础工资结算。");break;
    }
   }
  }else if(Key(EKeys::R)||(Click&&Over(36,627,210)))B.Turn(-1);
  else if(Rotate||Key(EKeys::F)||Key(EKeys::SpaceBar)||(Click&&Over(257,627,210)))B.Turn(1);
 }
 Town->Step(Dt,Axis,false,Life.Hour,Life.Day%3==0,false);Town->PumpView(B);
 Box(19,17,442,49,Ink);Box(19,17,5,49,Gold);
 Text(35,26,FString::Printf(TEXT("江湾泵房   /   第 %d 天   %02d:00    ¥ %d    %s"),Life.Day,Life.Hour,Life.Cash,TeaPreview?TEXT("试做"):TEXT("检修班")),1.26f,Gold);
 Button(1014,17,243,B.Active?TEXT("[Q]  取消检修"):TEXT("[Q]  回东岸街"));
 Box(19,581,1242,119,Ink);Box(19,581,5,119,Gold);
 Text(36,589,SaveFailed?TEXT("保存失败，请检查磁盘。"):B.Active&&B.Connected?TEXT("九盏全亮！按 E 开泵结算。"):Note,1.25f,Gold);
 Button(988,627,251,B.Active?TEXT("[E]  开泵验收"):TEXT("[E]  开始检修"));
 if(!B.Active){
  Text(37,640,TEXT("耗时 1 小时   体力 -9   饱腹 -7   最晚 21 点开工   工资 38 元，独立达标再加 16 元"),1.16f,Mint);return;
 }
 Box(20,109,232,210,Ink);
 Text(38,129,FString::Printf(TEXT("通水    %d / 9"),B.Flow),1.42f,Mint);
 Text(38,178,FString::Printf(TEXT("转动    %d 步"),B.Moves),1.26f,White);
 Text(38,219,FString::Printf(TEXT("独立 %d 步内有奖"),B.Ideal+2),1.16f,Gold);
 Text(38,259,TeaPreview?TEXT("试做不计工资"):B.Wage()==54?TEXT("预计工资 54 元"):TEXT("预计工资 38 元"),1.16f,White);
 Button(36,627,210,TEXT("[R]  逆时针"));Button(257,627,210,TEXT("[F]  顺时针"));
 Text(486,637,TEXT("WASD 选管 / 点击旋转"),1.13f,Mint);
 Button(791,627,186,TEXT("[T]  帮一步"));
}
