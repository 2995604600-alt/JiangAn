#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARiverHUD::PhotoHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 if(Town->Room!=15)return;
 const FLinearColor Ink(.014f,.029f,.038f,.96f),Gold(1,.67f,.25f),Mint(.43f,.92f,.78f),Paper(1,.94f,.82f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Str,float Scale,FLinearColor C){DrawText(Str,C,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Scale*S);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Tap=[&](float X,float Y,float W,float H){return Click&&MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto& P=Photo;
 if(Key(EKeys::Q)||Tap(1038,18,222,52)){
  P=FPhotoSession{};
  Town->SetTravelerVisible(true);
  Town->EastRoom(11);Note=TEXT("已离开照相馆，本次未扣工时或现金。");return;
 }
 if(!P.Active&&(Key(EKeys::One)||Tap(477,611,326,66))){
  P.Begin();Town->EnterPhoto(P.Who);Town->PhotoBackdrop(P.Backdrop);
  Note=TEXT("第一单：老周在船厂。按 F 拍摄，之后还有两位街坊。");
 }
 if(P.Active){
  if(Key(EKeys::One)){P.Who=4;Town->EnterPhoto(P.Who);}
  if(Key(EKeys::Two)){P.Who=5;Town->EnterPhoto(P.Who);}
  if(Key(EKeys::Three)){P.Who=2;Town->EnterPhoto(P.Who);}
  if(Key(EKeys::Four))Town->PhotoBackdrop(P.Backdrop=0);
  if(Key(EKeys::Five))Town->PhotoBackdrop(P.Backdrop=1);
  if(Key(EKeys::Six))Town->PhotoBackdrop(P.Backdrop=2);
  if(Down(EKeys::Z))P.Yaw-=Dt*48;
  if(Down(EKeys::C))P.Yaw+=Dt*48;
  if(Down(EKeys::Equals))P.Zoom=FMath::Min(1.6f,P.Zoom+Dt*.55f);
  if(Down(EKeys::Hyphen))P.Zoom=FMath::Max(.65f,P.Zoom-Dt*.55f);
  if(Key(EKeys::F)||Key(EKeys::SpaceBar)||Tap(477,611,326,66)){
   int Points=P.Score(),Money=6+FMath::RoundToInt(Points*.14f);
   P.Capture();
   if(!P.Complete())FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Photo-Client%d.png"),P.Client),false,false);
   Note=FString::Printf(TEXT("构图 %d 分，酬劳 %d 元。%s"),Points,Money,P.Complete()?TEXT("三单已完成。"):TEXT("准备下一位。"));
   if(P.Complete()){
    int Earned=P.Total;
    Life.Cash+=Earned;Life.Hour+=2;
    Life.Energy=FMath::Max(0,Life.Energy-8);Life.Food=FMath::Max(0,Life.Food-6);
    Commit();Cue(EStreetCue::Paid);
    Note=FString::Printf(TEXT("三张照片已交付，收入 %d 元，推进 2 小时。"),Earned);
    FScreenshotRequest::RequestScreenshot(TEXT("Photo-Complete.png"),false,false);
    P.Active=false;
   }else{
    P.Next();Town->EnterPhoto(P.Who);Town->PhotoBackdrop(P.Backdrop);
   }
  }
 }
 FVector2D Axis(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
 Town->Step(Dt,Axis,Down(EKeys::LeftShift)||Down(EKeys::RightShift),Life.Hour,false,false);
 Town->PhotoCamera(P.Yaw,P.Zoom);
 Box(18,17,533,53,Ink);Box(18,17,5,53,Gold);
 Text(35,29,FString::Printf(TEXT("江岸照相馆    /    第 %d 天  %02d:00    ¥ %d"),Life.Day,Life.Hour,Life.Cash),1.35f,Gold);
 Box(1038,18,222,52,Ink);Text(1057,31,TEXT("[Q]  返回东岸街"),1.23f,Mint);
 Box(18,555,1243,149,Ink);Box(18,555,5,149,Gold);
 const TCHAR* Clients[]={TEXT("老周在船厂"),TEXT("小满在江岸"),TEXT("兰姨在茶坊")};
 const TCHAR* Backdrops[]={TEXT("船厂工作台"),TEXT("江景"),TEXT("茶坊")};
 if(P.Active){
  Text(38,566,FString::Printf(TEXT("第 %d / 3 单    委托：%s"),P.Client+1,Clients[P.Client]),1.43f,Gold);
  Text(38,598,FString::Printf(TEXT("人物：%s    布景：%s    角度 %.0f° / %.0f°    距离 %.2f / %.2f"),
   P.Who==4?TEXT("老周"):P.Who==5?TEXT("小满"):TEXT("兰姨"),Backdrops[P.Backdrop],P.Yaw,P.TargetYaw(),P.Zoom,P.TargetZoom()),1.15f,Paper);
  Text(38,627,TEXT("1/2/3 人物    4/5/6 布景    Z/C 镜头    +/− 距离    F 拍摄"),1.18f,Mint);
  Box(477,611,326,66,FLinearColor(.055f,.17f,.19f));Text(521,628,TEXT("[F]  拍摄当前构图"),1.43f,Mint);
  Text(39,674,FString::Printf(TEXT("已完成 %d 张    酬劳累计 %d 元    高构图 %d 张"),P.Shots,P.Total,P.Good),1.16f,Gold);
 }else{
  Text(38,566,TEXT("三位街坊的摄影委托    /    人物与布景匹配、角度和距离共同评分"),1.28f,Gold);
  Text(38,604,TEXT("完成三单结算现金并推进两小时。按 1 开始，Q 离开不扣资源。"),1.23f,Paper);
  Box(477,611,326,66,FLinearColor(.055f,.17f,.19f));Text(536,628,TEXT("[1]  开始委托"),1.45f,Mint);
 }
 Text(39,674,Note,1.09f,Paper);
}
