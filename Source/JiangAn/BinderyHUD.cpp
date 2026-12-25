#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Components/SceneComponent.h"

namespace
{
const FVector2D BindStack(-312,0),BindPress(-77,0);
FVector2D BindShelf(int I){return FVector2D(200+110*I,140);}
const TCHAR* Genres[]={TEXT("散文"),TEXT("史地"),TEXT("诗集")};
const TCHAR* Titles[]={TEXT("《江风入巷》"),TEXT("《渡口小志》"),TEXT("《灯下潮声》")};
const TCHAR* Bearings[]={TEXT("上"),TEXT("右"),TEXT("下"),TEXT("左")};
}

void ATownStage::Bindery(int ActiveBook,int State,int Shelved,int Spin,float Progress)
{
 if(Room!=6)return;
 Carry=State==2||State==5;
 Platen->SetVisibility(true);
 Platen->SetRelativeLocation(FVector(110,0,160-41*FMath::Sin(PI*Progress)));
 int Height=0;
 for(int K=0;K<3;K++){
  auto* Item=Volumes[K];Item->SetVisibility(true);Item->SetRelativeScale3D(FVector::OneVector);
  if(Shelved&(1<<K)){
   Item->SetRelativeLocationAndRotation(FVector(225,222+110*K,101),FRotator(0,180,0));
  }else if(ActiveBook==K&&Carry){
   // Span the two palms with the book, keeping a small overlap for the curled fingers.
   const auto& RigTransform=Traveler->GetRelativeTransform();
   FVector Span=Skin.Hands[1]-Skin.Hands[0];
   FVector Center=(Skin.Hands[0]+Skin.Hands[1])*.5+FVector(0,0,1.6);
   FQuat Rotation=FRotationMatrix::MakeFromYZ(Span,FVector::UpVector).ToQuat();
   Item->SetRelativeLocationAndRotation(RigTransform.TransformPosition(Center),RigTransform.GetRotation()*Rotation);
   Item->SetRelativeScale3D(FVector(.92,FMath::Clamp((Span.Size()-3)/54.,.72,1.),1.));
  }else if(ActiveBook==K&&(State==3||State==4)){
   Item->SetRelativeLocationAndRotation(FVector(110,0,108),FRotator(0,Spin*90,0));
  }else{
   Item->SetRelativeLocationAndRotation(FVector(111,-312,97+Height*11),FRotator(0,180,0));Height++;
  }
 }
}

// States: browse, fetch, carry to press, orient, press, shelve.
void ARiverHUD::BinderyHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 if(InStore.Active){ReaderHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 auto& B=Binding;
 const FLinearColor Ink(.012f,.023f,.025f,.96f),Tile(.037f,.098f,.094f),Gold(1,.64f,.215f),Paper(1,.94f,.84f),Mint(.34f,.91f,.68f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Msg,float Size,FLinearColor Color){DrawText(Msg,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Tap=[&](float X,float Y,float W,float H){return Click&&MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto Button=[&](float X,float W,const FString& Label){Box(X,626,W,58,Tile);Text(X+12,640,Label,1.17f,Mint);};
 auto Close=[&](FVector2D P){return (Town->Here-P).Size()<75;};
 auto Walk=[&](FVector2D To){
  Town->Path.Reset();
  if(Town->Here.Y>0)Town->Path.Add({Town->Here.X,0});
  Town->Path.Add({To.X,0});if(To.Y!=0)Town->Path.Add(To);
 };
 auto Reset=[&](){
  B=FBindingShift{};Town->WorkPose=0;Town->Carry=false;Town->Path.Reset();
 };
 bool Leave=Key(EKeys::Q)||Tap(1032,18,229,59);
 bool Use=Key(EKeys::F)||Key(EKeys::SpaceBar)||Tap(1040,626,197,58);
 if(Leave){
  if(B.State==0){
   Town->Leave();Note=TEXT("回到南桥旧书店门口。");
   Town->Step(0,{},false,Life.Hour,Life.Day%3==0,Life.BookStep==9);return;
  }
  Reset();Note=TEXT("本班已取消，时间、委托和现金不变。");
 }else if(B.State==0){
  if(Key(EKeys::Three)||Tap(536,626,201,58)){
   Note=InStore.Begin(Life);
   if(Note.IsEmpty()){
    ReaderCarry=false;ReaderPick=-1;Town->Path.Reset();
    Town->Receive(InStore.Patron());Town->Bindery(-1,0,7,0,0);
    Note=TEXT("听听读者想看什么，再按 1、2 或 3 选书。");
    Town->Step(Dt,{},false,Life.Hour,false,false);return;
   }
  }else if(Key(EKeys::One)||Tap(750,626,268,58)){
   FLife Preview=Life;
   Note=Preview.VisitMarket(2,1);
   if(Note.IsEmpty()){
    Reset();B.Next(Life.Day,Life.Hour);Note=TEXT("先到左侧长桌取书。每册一次做对加 4 元。");
   }
  }else if(Key(EKeys::Two)||Tap(1040,626,197,58)){
   Note=Life.VisitMarket(2,0);
   if(Note.IsEmpty()){Note=TEXT("窗边读书一小时，体力 +10，心情 +18。");Commit();}
  }
 }else if(B.State==4){
  B.Progress=FMath::Min(1.f,B.Progress+Dt*1.15f);
  if(B.Progress>=1){B.State=5;B.Progress=0;Note=TEXT("压好了。按 1、2 或 3 选书架，按 F 上架。");Cue(EStreetCue::Drop);}
 }else if(B.State==3){
  if(Key(EKeys::Z)||Tap(710,626,147,58))B.Spin=(B.Spin+3)%4;
  if(Key(EKeys::C)||Tap(870,626,147,58))B.Spin=(B.Spin+1)%4;
  if(Use){
   if(B.Spin==B.Target){B.State=4;B.Progress=0;Note=TEXT("压平装订中，等压板抬起后取书。");Cue(EStreetCue::Match);}
   else{B.Clean=false;Note=TEXT("书脊朝向不对，再转一下。这册没有加成。");Cue(EStreetCue::Miss);}
  }
 }else if(B.State==5){
  int Nearest=-1;
  for(int K=0;K<3;++K){
   if(Key(K==0?EKeys::One:K==1?EKeys::Two:EKeys::Three)||Tap(601+K*139,626,130,58))Walk(BindShelf(K));
   if(Close(BindShelf(K))&&(Nearest<0||(Town->Here-BindShelf(K)).Size()<(Town->Here-BindShelf(Nearest)).Size()))Nearest=K;
  }
  if(Use){
   if(Nearest<0)Note=TEXT("靠近右侧书架再放书。");
   else if(Nearest!=B.Volume){B.Clean=false;Note=TEXT("架位不对，去看看分类牌。这册没有加成。");Cue(EStreetCue::Miss);}
   else{
    B.Mask|=1<<B.Volume;B.Order++;if(B.Clean)B.Bonus+=4;
    Town->Path.Reset();Town->FaceWork(0);Town->Carry=false;
    if(B.Order==3){
     FLife Next=Life;
     Note=Next.VisitMarket(2,1);
     if(Note.IsEmpty()){
      Next.Cash+=B.Bonus;Life=MoveTemp(Next);
      Note=FString::Printf(TEXT("三册全部上架。工资 34 元，奖励 %d 元，共收 %d 元。"),B.Bonus,34+B.Bonus);
      B.State=0;Town->ShowMood(4);Commit();Cue(EStreetCue::Paid);
     }else Reset();
    }else{
     B.Next(Life.Day,Life.Hour);Note=TEXT("上架完成，回左侧长桌取下一册。");Cue(EStreetCue::Match);
    }
   }
  }
 }else{
  bool Fetch=B.State==1;
  FVector2D Goal=Fetch?BindStack:BindPress;
  if(Key(EKeys::T)||Tap(749,626,267,58)||Tap(20,90,1238,450))Walk(Goal);
  if(Use){
   if(!Close(Goal))Note=TEXT("靠近工位再操作，按 T 自动走过去。");
   else{
    Town->Path.Reset();Town->FaceWork(Fetch?0:35);B.State=Fetch?2:3;
    Note=Fetch?TEXT("把书送到中央压书机，按 F 放上台面。"):TEXT("按 Z 或 C 转动书本，金色书脊对准目标后按 F。");
    Cue(EStreetCue::Drop);
   }
  }
 }
 FVector2D Axis(0,0);
 if(B.State!=3&&B.State!=4){
  Axis.X=int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left));
  Axis.Y=int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down));
 }
 Town->Carry=B.State==2||B.State==5;
 Town->WorkPose=B.State==4?FMath::Sin(PI*B.Progress):0;
 Town->Step(Dt,Axis,Down(EKeys::LeftShift),Life.Hour,false,false);
 Town->Bindery(B.Volume,B.State,B.Mask,B.Spin,B.Progress);
 Box(19,18,523,58,Ink);Box(19,18,5,58,Gold);Box(1032,18,229,58,Ink);
 Text(37,30,FString::Printf(TEXT("南桥旧书店    /    第 %d 天   %02d:00    ¥ %d"),Life.Day,Life.Hour,Life.Cash),1.32f,Gold);
 Text(1053,32,B.State?TEXT("[Q]   取消本班"):TEXT("[Q]   返回南桥"),1.24f,Mint);
 if(B.State){
  Box(19,87,242,46,Ink);
  Text(35,98,FString::Printf(TEXT("上架 %d / 3    奖励 %d 元"),B.Order,B.Bonus),1.14f,Mint);
 }
 Box(19,598,1242,105,Ink);Box(19,598,5,105,Gold);
 FString Title=TEXT("旧书整理    /    三册   2 小时   34 元起");
 if(B.State)Title=FString::Printf(TEXT("%s    /    %s"),Titles[B.Volume],Genres[B.Volume]);
 if(B.State==3||B.State==4)Title+=FString::Printf(TEXT("     书脊朝%s     目标朝%s"),Bearings[B.Spin],Bearings[B.Target]);
 Text(38,613,Title,1.23f,Gold);Text(38,658,SaveFailed?TEXT("保存失败，请检查磁盘。"):Note,B.State?1.05f:.93f,Paper);
 switch(B.State){
  case 0:Button(536,201,TEXT("[3]   店内荐书"));Button(750,268,TEXT("[1]   开始整理"));Button(1040,197,TEXT("[2]   读书"));break;
  case 1:case 2:Button(749,267,B.State==1?TEXT("[T]   前往长桌"):TEXT("[T]   前往压书机"));Button(1040,197,B.State==1?TEXT("[F]   取书"):TEXT("[F]   放书"));break;
  case 3:Button(710,147,TEXT("[Z] 左转"));Button(870,147,TEXT("[C] 右转"));Button(1040,197,TEXT("[F]   压平"));break;
  case 4:Box(718,651,510,11,Tile);Box(718,651,510*B.Progress,11,Gold);break;
  case 5:
   for(int K=0;K<3;K++)Button(601+K*139,130,FString::Printf(TEXT("[%d] %s"),K+1,Genres[K]));
   Button(1040,197,TEXT("[F]   上架"));break;
 }
}
