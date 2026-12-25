#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
const TCHAR* DawnNames[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨"),TEXT("许师傅"),TEXT("老周"),TEXT("小满")};
const TCHAR* FillingNames[]={TEXT("鲜肉"),TEXT("荠菜"),TEXT("虾仁")};
const TCHAR* SeasonNames[]={TEXT("葱花"),TEXT("虾皮"),TEXT("紫菜")};
const TCHAR* BreakfastLines[]={
 TEXT("刚收了网，趁热来碗"),TEXT("今天住客多，开工前想吃"),TEXT("难得不用自己下厨，来碗"),
 TEXT("工友还等着我，麻烦来份"),TEXT("刚开了铺子，想吃碗"),TEXT("第一趟快件送完了，我要")};
const FVector2D Stations[]={{0,-191},{-339,17},{-104,37},{131,16},{249,-36}};
const TCHAR* CounterNames[]={TEXT("早点铺"),TEXT("包馄饨"),TEXT("汤锅"),TEXT("调味台"),TEXT("右桌")};
}

void ARiverHUD::BreakfastHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 auto& B=Kitchen;
 const FLinearColor Ink(.012f,.027f,.024f,.97f),Card(.047f,.11f,.096f,.97f),Gold(1,.61f,.18f),Milk(1,.94f,.84f),Mint(.34f,.91f,.68f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Msg,float Size,FLinearColor Color){DrawText(Msg,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Hover=[&](float X,float Y,float W,float H){return MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto Tap=[&](float X,float Y,float W,float H){return Click&&Hover(X,Y,W,H);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Button=[&](float X,float Width,const FString& Title){
  bool Over=Hover(X,632,Width,53);
  Box(X,632,Width,53,Over?Gold:Card);Text(X+12,643,Title,1.12f,Over?Ink:Milk);
 };
 int Choice=-1;
 for(int K=0;K<3;K++){
  if(Key(K==0?EKeys::One:K==1?EKeys::Two:EKeys::Three)||Tap(628+205*K,632,193,53))Choice=K;
 }
 bool F=Key(EKeys::F)||Key(EKeys::SpaceBar)||Tap(1038,632,193,53);
 bool Held=Down(EKeys::F)||Down(EKeys::SpaceBar)||(Down(EKeys::LeftMouseButton)&&Hover(1038,632,193,53));
 auto Hint=[&](){return FString::Printf(TEXT("%s想要%s馄饨，撒%s。"),DawnNames[B.Guest()],FillingNames[B.Filling()],SeasonNames[B.Garnish()]);};
 int Stage=int(B.Step);
 bool Stir=false;
 Town->WorkPose=0;
 if(Key(EKeys::Q)||Tap(1045,17,214,56)){
  if(!B.Active()){
   Town->Leave();Note=TEXT("回到南桥早点铺门口。");
   Town->Step(0,{},false,Life.Hour,Life.Day%3==0,Life.BookStep==9);return;
  }
  B=FBreakfast{};Town->Path.Reset();Note=TEXT("取消整班，不扣食材钱、时间和体力。");
 }else if(!B.Active()){
  if(Choice==0||Choice==1){
   Note=B.Begin(Life,Choice==1);
   if(Note.IsEmpty()){Town->Path.Reset();Note=Hint();}
  }else if(Choice==2){
   int Cost=-Life.MarketOffer(0,0).Income;
   Note=Life.VisitMarket(0,0);
   if(Note.IsEmpty()){
    Note=FString::Printf(TEXT("豆浆和生煎花了 %d 元，饱腹 +28，体力 +6。"),Cost);
    Town->ShowMood(3);Commit();Cue(EStreetCue::Match);
   }
  }
 }else{
  FVector2D Goal=Stations[Stage];
  if(Key(EKeys::T)||Tap(19,86,266,48)||Tap(18,147,1242,372)){
   Town->Path.Reset();
   if(Town->Here.X>268)Town->Path.Add({246,Town->Here.Y});
   else if(Town->Here.X< -270)Town->Path.Add({-256,Town->Here.Y});
   Town->Path.Add({FMath::Clamp(Town->Here.X,-256.,246.),0});
   Town->Path.Add({Goal.X,0});Town->Path.Add(Goal);
  }
  bool Close=(Town->Here-Goal).Size()<(Stage==2?43:Stage==4?35:71);
  if(!Close){
   if(Stage==2)B.Cook(Dt,false);
   if(Choice>=0||F)Note=TEXT("先靠近金色工位，按 T 可以自动走过去。");
  }else{
   if(Town->Path.IsEmpty())Town->FaceWork(Stage==4?90:0);
   if(Stage==2){
    Stir=Town->Path.IsEmpty()||Held;
    if(Held)Town->Path.Reset();
    int Old=B.Mistakes;
    B.Cook(Dt,Held);
    if(B.Step==ESoupStep::Season){
     Stir=false;Note=FString::Printf(TEXT("馄饨浮起来了，去调味台加%s。"),SeasonNames[B.Garnish()]);Cue(EStreetCue::Match);
    }else if(Old!=B.Mistakes){Note=TEXT("火太旺！降温后再试，已煮好的进度保留。");Cue(EStreetCue::Miss);}
   }else if(Stage==1||Stage==3){
    if(Choice>=0){
     Town->Path.Reset();Town->FaceWork(0);
     if(B.Pick(Choice)){
      if(Stage==1)Town->FoldDough();
      Note=Stage==1?TEXT("馄饨包好了。到汤锅旁，按住 F 加火，松开降温。"):TEXT("端稳了，走到右桌左边按 F 上菜。");
      Cue(EStreetCue::Drop);
     }else{Note=FString(TEXT("再核对一下。"))+Hint();Cue(EStreetCue::Miss);}
    }
   }else if(Stage==4&&F){
    if(Town->SeatedGuest()!=B.Guest())Note=TEXT("等这位客人坐好再上菜。");
    else{
     int Guest=B.Guest();bool Clean=B.Clean;
     if(B.Serve(Life)){
      Town->Path.Reset();Town->FaceWork(90);Town->Served();
      if(B.Active()){
       Note=FString::Printf(TEXT("%s%s。下一碗回左侧包馄饨。"),DawnNames[Guest],Clean?TEXT("夸你火候正好"):TEXT("收到了热馄饨"));
       Cue(EStreetCue::Match);
      }else{
       Note=FString::Printf(TEXT("三碗已送达，一次做对 %d 碗。收入 %d 元，扣料钱 %d 元。"),B.Perfect,B.Gross(),B.Cost());
       Commit();Cue(EStreetCue::Paid);
      }
     }
    }
   }
  }
 }
 FVector2D Axis(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
 if(Stir&&Held)Axis=FVector2D::ZeroVector;
 Town->Dish(B.Active()?B.Guest():-1,B.Step==ESoupStep::Serve,Stir,B.Heat);
 Town->Step(Dt,Axis,Down(EKeys::LeftShift),Life.Hour,false,false);
 Stage=int(B.Step);
 Box(19,17,535,56,Ink);Box(19,17,5,56,Gold);
 Text(35,29,FString::Printf(TEXT("方嫂早点铺    /    第 %d 天   %02d:00    ¥ %d"),Life.Day,Life.Hour,Life.Cash),1.31f,Gold);
 Box(1045,17,215,56,Ink);Text(1061,30,B.Active()?TEXT("[Q]  取消整班"):TEXT("[Q]  返回南桥"),1.22f,Mint);
 Box(19,552,1242,152,Ink);Box(19,552,5,152,Gold);
 if(!B.Active()){
  Text(37,568,TEXT("早点班   /   3 碗   ·   2 小时   ·   最晚 12 点开工"),1.22f,Gold);
  Text(37,607,TEXT("帮厨 38 元，每碗全对加 4 元。自营料钱 24 元，每碗 15 元，全对再加 14 元。"),1.18f,Mint);
  Text(37,658,SaveFailed?TEXT("保存失败，请检查磁盘。"):Note,1.16f,Milk);
  Button(628,193,TEXT("[1]  帮厨"));Button(833,193,TEXT("[2]  自营"));
  Button(1038,193,FString::Printf(TEXT("[3] 早餐 %d 元"),-Life.MarketOffer(0,0).Income));
  return;
 }
 Box(19,86,266,48,Ink);Text(36,98,FString::Printf(TEXT("[T]   前往%s"),CounterNames[Stage]),1.17f,Mint);
 Box(577,17,450,56,Ink);
 Text(594,29,FString::Printf(TEXT("%s   /   第 %d 碗     一次做对 %d     失误 %d"),B.Own?TEXT("自营"):TEXT("帮厨"),B.Round+1,B.Perfect,B.Mistakes),1.22f,Gold);
 auto At=Stations[Stage];
 FVector2D Marker;
 if(PlayerOwner->ProjectWorldLocationToScreen(FVector(Stage==4?-35:158,Stage==4?361:At.X,Stage==2?228:175),Marker)){
  float Left=(Marker.X-OX)/S-54,Top=(Marker.Y-OY)/S;
  Box(Left,Top,108,35,Gold);
  Text(Left+(Stage==2||Stage==4?38:29),Top+5,CounterNames[Stage],1.13f,Ink);
 }
 Text(37,566,FString::Printf(TEXT("%s   /   %s%s馄饨，加%s。"),DawnNames[B.Guest()],BreakfastLines[B.Guest()],FillingNames[B.Filling()],SeasonNames[B.Garnish()]),1.32f,Gold);
 Text(37,613,Stage==1?TEXT("选馅   /   先核对客人要的馅料"):Stage==2?TEXT("煮制   /   绿区累计 1.3 秒，火太旺会丢奖励"):Stage==3?TEXT("调味   /   选择客人指定的小料"):TEXT("出餐   /   送到右桌后按 F 上菜"),1.24f,Mint);
 Text(37,658,Note,1.18f,Milk);
 if(Stage==1||Stage==3){
  for(int K=0;K<3;K++)Button(628+205*K,193,FString::Printf(TEXT("[%d]  %s"),K+1,Stage==1?FillingNames[K]:SeasonNames[K]));
 }else if(Stage==2){
  Text(632,591,TEXT("火候    按住升温，松开降温"),1.18f,Milk);
  Box(633,639,379,16,Card);Box(633+379*B.Low(),639,379*.22f,16,Mint);
  Box(633+379*B.Heat,632,5,30,Gold);Box(633,675,379,6,Card);Box(633,675,379*B.Simmer/1.3f,6,Gold);
  Button(1038,193,TEXT("[F]   加火"));
 }else Button(1038,193,Town->SeatedGuest()==B.Guest()?TEXT("[F]  上菜"):TEXT("客人正入座"));
}
