#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
const FVector2D ReaderSpot(146,-117);
const TCHAR* NamesForReaders[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨"),TEXT("许师傅"),TEXT("老周"),TEXT("小满")};
const TCHAR* ThanksForBooks[]={TEXT("等涨潮的时候，我就坐船头读。"),TEXT("我得先看，房客们还等着借呢。"),TEXT("带回面馆，收摊以后慢慢翻。"),TEXT("拿去给工友们传着看，谢谢！"),TEXT("我把它搁在工具箱旁，有空就翻。"),TEXT("送完最后一单，今晚就看！")};
}

void ARiverHUD::ReaderHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 const FLinearColor Ink(.011f,.025f,.027f,.965f),Tile(.043f,.1f,.097f),Gold(1,.64f,.215f),Paper(1,.94f,.84f),Mint(.34f,.91f,.68f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Msg,float Size,FLinearColor Color){DrawText(Msg,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Tap=[&](float X,float Y,float W,float H){return Click&&MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto& C=InStore;
 const int P=C.Patron();
 if(Key(EKeys::Q)||Tap(1029,18,233,56)){
  Town->Farewell();Town->Bindery(-1,0,Binding.Mask,0,0);
  C=FBookCart{};ReaderCarry=false;ReaderPick=-1;
  Note=TEXT("本班荐书已取消，今天仍可继续接待读者。");
  Town->Step(Dt,{},false,Life.Hour,false,false);return;
 }
 if(Town->Visitor<0)Town->Receive(P);
 auto Walk=[&](){
  if(ReaderPick<0)return;
  FVector2D To=ReaderCarry?ReaderSpot:FVector2D(200+110*ReaderPick,140);
  Town->Path.Reset();
  if(Town->Here.Y>0)Town->Path.Add({Town->Here.X,0});
  Town->Path.Add({To.X,0});Town->Path.Add(To);
 };
 for(int K=0;K<3;K++){
  if(Key(K==0?EKeys::One:K==1?EKeys::Two:EKeys::Three)||Tap(32+310*K,635,299,51)){
   if(ReaderCarry)Note=TEXT("先按 R 放回手中的书。");
   else{ReaderPick=K;Note=TEXT("靠近书架后按 F 取书。");Walk();}
  }
 }
 if(Key(EKeys::T)||Tap(19,86,252,49))Walk();
 if(ReaderCarry&&(Key(EKeys::R)||Tap(281,86,224,49))){
  ReaderCarry=false;Town->Path.Reset();ReaderPick=-1;Note=TEXT("书已放回，重新挑选一本吧。");
 }
 FVector2D Axis(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
 Town->Carry=ReaderCarry;Town->Step(Dt,Axis,Down(EKeys::LeftShift),Life.Hour,false,false);
 if(ReaderCarry&&Town->Path.IsEmpty()&&(Town->Here-ReaderSpot).Size()<68)Town->FaceWork(90);
 if(Key(EKeys::F)||Key(EKeys::SpaceBar)||Tap(966,635,271,51)){
  if(ReaderPick<0)Note=TEXT("先按 1、2、3 选择一本书。");
  else if(!ReaderCarry){
   FVector2D At(200+110*ReaderPick,140);
   if((Town->Here-At).Size()>65)Note=TEXT("还没到对应的书架，按 T 继续前往。");
   else{
    Town->Path.Reset();Town->FaceWork(0);ReaderCarry=true;Cue(EStreetCue::Drop);
    Note=TEXT("按 T 走到读者身旁，再按 F 递书。");
   }
  }else if((Town->Here-ReaderSpot).Size()>68)Note=TEXT("靠近读者后再递书。");
  else if(Town->Visitor!=P||Town->Arrival<.999f||Town->Departing)Note=TEXT("等读者走到接待处再递书。");
  else{
   FString Desired;
   for(int K=0;K<3;K++)if(C.Options[C.Round][K]==C.Visitors[C.Round])Desired=C.Title(K);
   int Old=C.Round;
   bool Match=C.Serve(Life,ReaderPick);
   if(Old==C.Round)Note=Life.CanRead();
   else{
    Town->PassToReader(ReaderPick);ReaderCarry=false;ReaderPick=-1;Town->FaceWork(90);
    Note=Match?FString::Printf(TEXT("%s说  “%s”"),NamesForReaders[P],ThanksForBooks[P]):FString::Printf(TEXT("%s其实想找《%s》。"),NamesForReaders[P],*Desired);
    Cue(Match?EStreetCue::Match:EStreetCue::Miss);
    if(Match)Town->ShowMood(3.2f);
    if(!C.Active){
     Note=FString::Printf(TEXT("荐对 %d 本，收到 %d 元，%d 位读者交情提升。"),C.Matches,C.Wage(),C.Matches);
     Town->Bindery(-1,0,Binding.Mask,0,0);Commit();Cue(EStreetCue::Paid);
    }
    return;
   }
  }
 }
 Town->Bindery(ReaderPick,ReaderCarry?5:0,ReaderCarry?(7^(1<<ReaderPick)):7,0,0);
 Box(19,18,579,56,Ink);Box(19,18,5,56,Gold);
 Text(35,30,FString::Printf(TEXT("南桥荐书     /     第 %d 位读者     已荐对 %d 本     ¥ %d"),C.Round+1,C.Matches,Life.Cash),1.33f,Gold);
 Box(1029,18,233,56,Ink);Text(1050,31,TEXT("[Q]   取消本班"),1.24f,Paper);
 if(ReaderPick>=0){
  Box(19,86,252,49,Ink);Text(34,98,ReaderCarry?TEXT("[T]   前往接待处"):TEXT("[T]   前往书架"),1.14f,Mint);
  if(ReaderCarry){Box(281,86,224,49,Ink);Text(295,98,TEXT("[R]   重新选书"),1.14f,Paper);}
 }
 Box(19,487,1242,216,Ink);Box(19,487,5,216,Gold);
 if(Faces)DrawTexture(Faces,OX+34*S,OY+501*S,115*S,115*S,(P%3)/3.f,(P/3)*.5f,1.f/3,.5f);
 Text(169,503,FString::Printf(TEXT("%s   /   交情 %d       %s"),NamesForReaders[P],Life.Bond[P],C.Request()),1.31f,Gold);
 Text(170,548,Note,1.12f,Paper);
 Text(170,586,TEXT("每天一班   ·   2 小时   ·   3 位读者全部接待后结算 24 元，每荐对一本再加 12 元"),1.02f,Mint);
 for(int K=0;K<3;K++){
  Box(32+310*K,635,299,51,K==ReaderPick?Gold:Tile);
  Text(44+310*K,646,FString::Printf(TEXT("[%d]   %s"),K+1,C.Title(K)),1.11f,K==ReaderPick?Ink:Paper);
 }
 Box(966,635,271,51,Tile);Text(986,646,ReaderCarry?TEXT("[F]  递给读者"):TEXT("[F]  取书"),1.18f,Mint);
}

