#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARiverHUD::StartFloor()
{
 if(FloorActive||(Town->Room!=3&&Town->Room!=5))return;
 FLife Preview=Life;
 Note=Preview.Apply(Town->Room,0);
 if(!Note.IsEmpty())return;
 FloorCount=Town->Room==3?3:5;
 FloorDone=FloorGood=FloorMistakes=0;
 FloorActive=FloorClean=true;
 FloorNumber=17+(Life.Day*67+Life.Hour*11)%255;
 FloorTarget=(FloorNumber-1)/100;
 Town->ShowCargo(1);
 Note=TEXT("到左侧传送台，按 F 抱起纸箱。");
}
void ARiverHUD::HandleFloor()
{
 if(!FloorActive)return;
 int Bay=-1;
 if(!Town->Carry){
  if((Town->Here-Town->Dock(-1)).Size()>99){Note=TEXT("再走近左侧传送台。");return;}
  Town->ShowCargo(2);Cue(EStreetCue::Drop);
  Note=TEXT("按单据送到右侧对应货位，再按 F。");
  return;
 }
 for(int J=0;J<3;J++)if((Town->Here-Town->Dock(J)).Size()<85)Bay=J;
 if(Bay<0){Note=TEXT("走到右侧货位的编号前再放下。");return;}
 if(Bay!=FloorTarget){
  FloorClean=false;++FloorMistakes;Cue(EStreetCue::Miss);
  Note=TEXT("货位不对，请重放。这件没有奖金。");return;
 }
 FloorGood+=int(FloorClean);++FloorDone;FloorClean=true;
 if(FloorDone<FloorCount){
  Town->ShowCargo(1,Bay);Cue(EStreetCue::Match);
  FloorNumber=1+(FloorNumber-1+113+FloorDone*7)%300;
  FloorTarget=(FloorNumber-1)/100;
  Note=TEXT("已签收。回传送台取下一件。");return;
 }
 int Before=Life.Cash;
 Note=Life.Apply(Town->Room,0);
 if(Note.IsEmpty()){
  int Bonus=FloorGood*(Town->Room==3?8:4);
  Life.Cash+=Bonus;Commit();Cue(EStreetCue::Paid);
  Note=FString::Printf(TEXT("已结算 %d 元，含奖金 %d 元"),Life.Cash-Before,Bonus);
 }
 FloorActive=false;Town->ShowCargo(0);Town->Path.Reset();
}

void ARiverHUD::RoomHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 if(Town->Room==16){ChongqingHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==15){PhotoHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==14){FitHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==13){PumpHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==11||Town->Room==12){FreightHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==10){TeaHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==9){PierHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==8){FruitHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==7){BreakfastHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==6){BinderyHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 if(Town->Room==1||Town->Room==4){ServiceHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 const FLinearColor Ink(.01f,.022f,.027f,.95f),Cream(1,.945f,.82f),Gold(1,.60f,.17f),Mint(.34f,.91f,.74f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Str,float Scale,FLinearColor C){DrawText(Str,C,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Scale*S);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Tap=[&](float X,float Y,float W,float H){return Click&&MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 int Place=Town->Room;bool Food=Place==2,Sort=Place==5;
 FVector2D Axis(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
 if(Click&&MY>95&&MY<608){
  FVector Ray,Dir;
  if(PlayerOwner->DeprojectScreenPositionToWorld(OX+MX*S,OY+MY*S,Ray,Dir)&&Dir.Z<-.01){
   auto Aim=Ray-Dir*(Ray.Z/Dir.Z);
   FVector2D Pt(Aim.Y,Aim.X);
   if(!Food&&Pt.X>240)Pt=Town->Dock(Pt.Y>85?0:Pt.Y< -85?2:1);
   if(!Food&&Pt.X< -280)Pt=Town->Dock(-1);
   if(Food&&Pt.Y>165)Pt={0,145};
   if(Town->Clear(Pt))Town->Path={Pt};
  }
 }
 Town->Step(Dt,Axis,Down(EKeys::LeftShift)||Down(EKeys::RightShift),Life.Hour,false,false);
 if(Key(EKeys::Q)||Tap(1040,18,220,58)){
  if(FloorActive){
   Town->ShowCargo(0);Town->Path.Reset();FloorActive=false;
   Note=TEXT("已取消，时间和收入不变。");
  }else{
   Town->Leave();Note=TEXT("回到江湾街。");
   Town->Step(0,{},false,Life.Hour,Life.Day%3==0,Life.BookStep==9);
   return;
  }
 }else if(Food){
  bool One=Key(EKeys::One)||Tap(650,627,290,66);
  bool Two=Key(EKeys::Two)||Tap(955,627,290,66);
  if(One||Two){
   if(FMath::Abs(Town->Here.X)>200||Town->Here.Y<87)Note=TEXT("走到出餐台前再点餐。");
   else Do(2,Two?1:0);
  }
 }else if(!FloorActive){
  if(Key(EKeys::One)||Tap(882,627,366,66))StartFloor();
 }else if(Key(EKeys::F)||Key(EKeys::SpaceBar)||Tap(882,627,366,66)){
  HandleFloor();
 }
 Box(19,18,470,58,Ink);Box(19,18,5,58,Gold);
 Text(36,30,Food?TEXT("兰姨面馆"):Sort?TEXT("江湾速递"):TEXT("码头货仓"),1.55f,Gold);
 Text(190,33,FString::Printf(TEXT("第 %d 天    %02d:00     ¥ %d"),Life.Day,Life.Hour,Life.Cash),1.25f,Cream);
 Box(1040,18,220,58,Ink);Text(1061,32,FloorActive?TEXT("[Q]   取消本班"):TEXT("[Q]   返回街道"),1.3f,Mint);
 auto Tag=[&](FVector2D At,float Z,float W,const FString& Label,bool Highlight){
  FVector2D Pt;
  if(!PlayerOwner->ProjectWorldLocationToScreen(FVector(At.Y,At.X,Z),Pt))return;
  float X=(Pt.X-OX)/S-W*.5f,Y=(Pt.Y-OY)/S;
  Box(X,Y,W,34,Highlight?Gold:Ink);Text(X+10,Y+4,Label,1.05f,Highlight?Ink:Cream);
 };
 Box(19,616,1241,88,Ink);Box(19,616,5,88,Gold);
 if(Food){
  Tag({145,195},125,89,TEXT("出餐台"),Town->Here.Y>=87);
  Text(39,627,FString::Printf(TEXT("出餐台  /  饱腹 %d    体力 %d"),Life.Food,Life.Energy),1.22f,Gold);
  for(int I=0;I<2;I++){
   auto A=Life.Offer(2,I);
   Box(650+I*305,627,290,66,FLinearColor(.044f,.104f,.113f));
   Text(666+I*305,644,FString::Printf(TEXT("[%d]  %s    %d 元"),I+1,A.Label,-A.Income),1.33f,Cream);
  }
 }else{
  int Bonus=Sort?4:8;
  if(FloorActive){
   Tag({-356,0},122,111,TEXT("传送台  F"),!Town->Carry);
   for(int J=0;J<3;J++){
    FString Str=Sort?FString::Printf(TEXT("%d 区   %03d–%03d"),J+1,J*100+1,J*100+100):FString::Printf(TEXT("%d 号货位"),J+1);
    Tag({351.,170.-170*J},87,Sort?156:108,Str,Town->Carry&&!Sort&&FloorTarget==J);
   }
   FString Label=Sort?FString::Printf(TEXT("门牌 %03d"),FloorNumber):FString::Printf(TEXT("送往 %d 号货位"),FloorTarget+1);
   Text(39,627,FString::Printf(TEXT("%s    %d / %d    ·    %s    ·    首次放对 %d 件"),Sort?TEXT("分拣"):TEXT("搬货"),FloorDone,FloorCount,*Label,FloorGood),1.28f,Gold);
  }else{
   auto A=Life.Offer(Place,0);
   Text(39,627,FString::Printf(TEXT("%s    %d 小时    底薪 %d 元    每件首次放对 +%d 元"),A.Label,A.CostHours,A.Income,Bonus),1.25f,Gold);
  }
  Box(882,627,366,66,FLinearColor(.044f,.104f,.113f));
  Text(918,643,!FloorActive?TEXT("[1]    开始工作"):Town->Carry?TEXT("[F]    放到面前货位"):TEXT("[F]    在传送台取货"),1.38f,Mint);
 }
 Text(39,666,SaveFailed?TEXT("保存失败，请检查磁盘权限。"):Note,1.07f,Cream);
 if(!Food)Text(540,666,TEXT("WASD  移动    /    左键  步行"),1.04f,Mint);
}

