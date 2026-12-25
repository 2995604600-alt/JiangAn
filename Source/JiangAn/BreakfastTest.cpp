#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::BreakfastTest()
{
 auto Hold=[&](int Start,int End,FKey K){
  if(TownFrame!=Start&&TownFrame!=End)return;
  bool On=TownFrame==Start;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Tap=[&](int At,FKey K){Hold(At,At+1,K);};
 auto Shot=[&](int At,const TCHAR* File){if(TownFrame==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(TownFrame==13771){
  UE_LOG(LogTemp,Display,TEXT("CANAL JOINTS %s"),Town->CheckJoints()?TEXT("PASS"):TEXT("FAIL"));
  UE_LOG(LogTemp,Display,TEXT("CANAL SOUP PRICING %s"),FBreakfast::Test()?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};Life.BookStep=1;AtMarket=true;Town->Switch(true,{-1000,105});KitchenFlags=0;
 }
 Tap(13776,EKeys::E);Shot(13810,TEXT("Dawn.png"));
 Tap(13815,EKeys::One);Tap(13820,EKeys::T);Tap(13952,EKeys::Three);Tap(13957,EKeys::T);
 Shot(13977,TEXT("FoldDough.png"));
 if(TownFrame==13977)UE_LOG(LogTemp,Display,TEXT("CANAL FOLD %s width=%.1f"),Town->Folding()?TEXT("PASS"):TEXT("FAIL"),Town->GripWidth());
 Hold(14030,14143,EKeys::F);Shot(14112,TEXT("Kitchen.png"));
 if(TownFrame==14146){
  if(Kitchen.Mistakes>=1&&Kitchen.Step==ESoupStep::Stove&&Town->Bystander()>=7&&Town->Eating()&&Town->SeatedGuest()==3&&Town->SteamOn())KitchenFlags=1;
  UE_LOG(LogTemp,Display,TEXT("CANAL KETTLE step=%d mistakes=%d ambient=%d guest=%d heat=%.2f room=%d"),int(Kitchen.Step),Kitchen.Mistakes,Town->Bystander(),Town->SeatedGuest(),Kitchen.Heat,Town->Room);
 }
 Tap(14148,EKeys::Q);
 if(TownFrame==14155){
  bool Ok=KitchenFlags==1&&!Kitchen.Active()&&Life.Cash==60&&Life.Hour==7&&Life.Energy==90&&Life.BookStep==1;
  UE_LOG(LogTemp,Display,TEXT("CANAL SOUP CANCEL %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
 }
 Tap(14160,EKeys::Two);
 const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three};
 const int Hot[]={77,65,71};
 for(int K=0;K<3;K++){
  int Base=14165+K*650;
  Tap(Base,EKeys::T);
  if(K==1)Tap(Base+147,EKeys::Two);
  Tap(Base+153,Keys[(2+K)%3]);Tap(Base+158,EKeys::T);
  int Off=Base+232+Hot[K];
  Hold(Base+232,Off,EKeys::F);Hold(Off+20,Off+31,EKeys::F);Hold(Off+51,Off+62,EKeys::F);
  Tap(Base+389,EKeys::T);Tap(Base+463,Keys[(2*K)%3]);Tap(Base+470,EKeys::T);
  if(TownFrame==Base+518&&Town->Carry&&Town->GripWidth()>40&&Town->GripWidth()<63)KitchenFlags|=2<<K;
  Tap(Base+570,EKeys::F);
  if(K==0){Shot(Base+310,TEXT("Simmer.png"));Shot(Base+511,TEXT("Tray.png"));Shot(Base+606,TEXT("FirstBowl.png"));}
  if(TownFrame==Base+615){
   UE_LOG(LogTemp,Display,TEXT("CANAL BOWL %d stage=%d served=%d heat=%.2f simmer=%.2f guest=%d flags=%d pos=%.0f %.0f"),K,int(Kitchen.Step),Kitchen.Round,Kitchen.Heat,Kitchen.Simmer,Town->SeatedGuest(),KitchenFlags,Town->Here.X,Town->Here.Y);
  }
 }
 Shot(16082,TEXT("BreakfastPaid.png"));
 if(TownFrame==16091){
  bool Ok=!Kitchen.Active()&&Kitchen.Round==3&&Kitchen.Perfect==2&&KitchenFlags==15&&Life.Cash==109&&Life.Hour==9&&Life.Energy==77&&Life.Food==65&&Life.BookStep==2&&Life.BookHelp==1&&Town->TableTurns>=2;
  UE_LOG(LogTemp,Display,TEXT("CANAL SOUP SHIFT %s turns=%d perfect=%d flags=%d cash=%d food=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Town->TableTurns,Kitchen.Perfect,KitchenFlags,Life.Cash,Life.Food);
 }
 Tap(16098,EKeys::Three);Tap(16108,EKeys::Q);
 if(TownFrame==16115){
  bool Ok=Life.Hour==10&&Life.Cash==104&&Life.Energy==83&&Life.Food==93&&Town->Near()==0&&Town->Room==-1&&AtMarket;
  UE_LOG(LogTemp,Display,TEXT("CANAL SOUP RETURN %s cash=%d near=%d hour=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Life.Cash,Town->Near(),Life.Hour);
 }
 if(TownFrame>16115)FruitTest();
}
