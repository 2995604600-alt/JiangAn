#include "River.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARiverHUD::BeginLoading()
{
 FLife Preview=Life;
 Note=Preview.Apply(5,1);
 if(!Note.IsEmpty())return;
 Van.Reset(Life.Day,Life.Hour);
 Panel=10;Feedback.Empty();DropTime=0;
}
void ARiverHUD::LoadInput(int Action)
{
 if(Panel!=10)return;
 Feedback.Empty();
 if(Action<0){Panel=0;Note=TEXT("已取消装车，时间和收入不变");return;}
 if(Action==2){
  if(!Van.Undo())Feedback=TEXT("还没有装货");
  else Cue(EStreetCue::Undo);
  DropTime=0;
 }else if(Action==3){
  const int BasePay=Life.Offer(5,1).Income;
  Feedback=Van.Dispatch(Life);
  if(Feedback.IsEmpty()){
   Note=FString::Printf(TEXT("夜班发车   底薪 %d + 奖金 %d 元"),BasePay,Van.Bonus());
   Cue(EStreetCue::Paid);Panel=0;Commit();
  }
 }else if(Van.Put(Action)){
  DropTime=.18f;Cue(EStreetCue::Drop,Van.Kg[Van.Count-1]);
 }else Feedback=TEXT("这侧已经装满，请换边或撤回");
}

void ARiverHUD::DrawLoading(float OX,float OY,float S,float MX,float MY,bool Click,bool Ready,float Dt)
{
 const FLinearColor Ink(.008f,.025f,.035f,.96f),Paper(1,.94f,.79f),Gold(1,.61f,.17f),Mint(.31f,.88f,.74f);
 auto Box=[&](float L,float T,float W,float H,FLinearColor C){DrawRect(C,OX+L*S,OY+T*S,W*S,H*S);};
 auto Text=[&](float L,float T,const FString& Msg,float Size,FLinearColor C){
  DrawText(Msg,C,OX+L*S,OY+T*S,GEngine->GetMediumFont(),Size*S);
 };
 auto Hover=[&](float L,float T,float W,float H){return MX>=L&&MX<L+W&&MY>=T&&MY<T+H;};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 int Action=-2;
 const bool Full=Van.Count==6;
 const int Difference=FMath::Abs(Van.Weight(0)-Van.Weight(1));
 const int Wage=Life.Offer(5,1).Income;
 DropTime=FMath::Max(0.f,DropTime-Dt);
 if(Yard)DrawTexture(Yard,OX,OY,S*1280,S*720,0,0,1,1);
 else Box(0,0,1280,720,Ink);
 Box(0,0,1280,73,Ink);
 Text(35,18,TEXT("江湾快递    /    夜班装车"),1.62f,Paper);
 Text(909,24,Muted?TEXT("[M] 音效关"):TEXT("[M] 音效开"),1.1f,Paper);
 Text(460,24,FString::Printf(TEXT("第 %d 天     %02d:00 — %02d:00     ·     底薪 %d 元"),Life.Day,Life.Hour,Life.Hour+3,Wage),1.24f,Mint);
 bool ExitHover=Hover(1094,12,149,48);
 Box(1094,12,149,48,ExitHover?Gold:FLinearColor(.05f,.10f,.12f));
 Text(1113,23,TEXT("[Q]  离开"),1.23f,ExitHover?Ink:Paper);
 // Visible loading bays double as mouse targets.
 for(int Side=0;Side<2;++Side){
  float L=236+Side*182.f;
  bool Hot=Hover(L,141,172,346);
  bool Free=Van.OnSide(Side)<3;
  if(Hot&&Click&&Free)Action=Side;
  Box(L,143,172,46,Hot&&Free?Gold:Ink);
  Text(L+14,154,FString::Printf(TEXT("%s   %d kg"),Side?TEXT("右侧"):TEXT("左侧"),Van.Weight(Side)),1.24f,Hot&&Free?Ink:Mint);
  int LevelIndex=0;
  for(int I=0;I<3;I++){
   float T=395-I*97.f;
   Box(L,T,172,92,Hot&&Free?FLinearColor(.17f,.37f,.31f,.38f):FLinearColor(.15f,.2f,.21f,.2f));
   Box(L,T+90,172,2,FLinearColor(.32f,.48f,.49f,.55f));
   Text(L+76,T+27,TEXT("+"),1.6f,FLinearColor(.42f,.56f,.57f,.55f));
  }
  for(int I=0;I<Van.Count;I++){
   if(Van.Rack[I]!=Side)continue;
   float T=395-LevelIndex*97.f;
   LevelIndex++;
   if(I==Van.Count-1)T-=26*FMath::Square(DropTime/.18f);
   // Printed carton with top seam, tape, parcel number and shipping label.
   Box(L-3,T+5,178,90,FLinearColor(0,0,0,.48f));
   Box(L,T,172,92,FLinearColor(.39f,.16f,.055f));
   for(int Band=0;Band<14;Band++){
    float Light=.78f+.019f*Band;
    Box(L+2,T+3+Band*6,166,6,FLinearColor(.57f*Light,.267f*Light,.089f*Light));
   }
   Box(L+158,T+4,10,82,FLinearColor(.16f,.064f,.014f,.28f));
   Box(L+2,T+3,166,4,FLinearColor(.87f,.5f,.21f));
   Box(L+21,T,21,89,FLinearColor(.92f,.62f,.28f,.78f));
   Box(L+51,T+20,102,49,Paper);
   Text(L+59,T+30,FString::Printf(TEXT("%02d kg"),Van.Kg[I]),1.41f,Ink);
   Text(L+25,T+32,FString::FromInt(I+1),1.05f,Ink);
   for(int K=0;K<19;K++)Box(L+86+K*3,T+74,K%3==0?2:1,8,Ink);
  }
 }
 Box(752,112,480,467,Ink);
 Box(752,112,480,4,Gold);
 Text(779,141,TEXT("当班货单"),1.67f,Gold);
 Text(1074,148,FString::Printf(TEXT("已装 %d / 6"),Van.Count),1.16f,Paper);
 Text(779,196,FString::Printf(TEXT("每侧装 3 箱，目标各 %d kg。"),Van.Target()),1.29f,Paper);
 for(int I=0;I<6;I++){
  float L=780+I*72.f;
  bool Current=I==Van.Count;
  Box(L,245,62,80,Current?Gold:I<Van.Count?FLinearColor(.037f,.13f,.13f):FLinearColor(.065f,.10f,.11f));
  Text(L+13,254,FString::Printf(TEXT("%02d"),Van.Kg[I]),1.55f,Current?Ink:Paper);
  Text(L+16,291,I<Van.Count?(Van.Rack[I]?TEXT("右"):TEXT("左")):Current?TEXT("当前"):TEXT("kg"),1.f,Current?Ink:Mint);
 }
 Text(780,354,FString::Printf(TEXT("左右相差   %d kg"),Difference),1.35f,Mint);
 Text(780,399,TEXT("平衡 +30 元    差 4 kg 内 +18 元"),1.18f,Paper);
 Text(780,431,TEXT("差 8 kg 内 +8 元    其余保留底薪"),1.18f,Paper);
 Box(780,475,424,1,FLinearColor(.16f,.28f,.28f));
 if(!Feedback.IsEmpty())Text(780,504,Feedback,1.28f,Gold);
 else if(Full)Text(780,502,FString::Printf(TEXT("预计收入  %d 元    奖金 +%d"),Wage+Van.Bonus(),Van.Bonus()),1.46f,Gold);
 else Text(780,505,FString::Printf(TEXT("第 %d 箱   /   %d kg    选左侧或右侧"),Van.Count+1,Van.Kg[Van.Count]),1.24f,Gold);
 auto Button=[&](float L,float W,int Id,const TCHAR* Caption,bool Enabled){
  bool Hot=Hover(L,609,W,72);
  bool Light=Enabled&&(Hot||Id==3);
  Box(L,609,W,72,Light?Gold:Ink);
  Box(L,609,4,72,Enabled?Mint:Ink);
  Text(L+22,629,Caption,1.32f,Light?Ink:Enabled?Paper:FLinearColor(.34f,.4f,.42f));
  if(Hot&&Click&&Enabled)Action=Id;
 };
 if(Full)Button(154,515,3,TEXT("[空格]   确认发车并领取工资"),true);
 else{
  Button(154,249,0,TEXT("[1]   放在左侧"),Van.OnSide(0)<3);
  Button(420,249,1,TEXT("[2]   放在右侧"),Van.OnSide(1)<3);
 }
 Button(752,480,2,TEXT("[退格]   撤回上一箱"),Van.Count>0);
 if(Key(EKeys::Q)||(ExitHover&&Click))Action=-1;
 else if(Key(EKeys::BackSpace)||Key(EKeys::Three))Action=2;
 else if(Key(EKeys::SpaceBar)||Key(EKeys::Enter))Action=3;
 else if(!Full&&(Key(EKeys::One)||Key(EKeys::Left)))Action=0;
 else if(!Full&&(Key(EKeys::Two)||Key(EKeys::Right)))Action=1;
 if(Ready&&Action!=-2)LoadInput(Action);
}

