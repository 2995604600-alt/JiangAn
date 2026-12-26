#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::BinderyTest()
{
 auto Tap=[&](int At,FKey K){
  if(TownFrame!=At&&TownFrame!=At+1)return;
  bool On=TownFrame==At;
  PlayerOwner->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),K,On?IE_Pressed:IE_Released,On?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Shot=[&](int At,const TCHAR* File){if(TownFrame==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(TownFrame==10130){
  Life=FLife{};Life.BookStep=7;Life.BookHelp=3;
  AtMarket=true;Town->Switch(true,{340,105});
 }
 Tap(10134,EKeys::E);Shot(10145,TEXT("Bookshop.png"));
 Tap(10152,EKeys::One);Tap(10156,EKeys::T);Tap(10248,EKeys::F);
 if(TownFrame==10254)FloorFlags=Town->Room==6&&Town->Carry&&Binding.State==2?1:0;
 Tap(10258,EKeys::Q);
 if(TownFrame==10263){
  bool Ok=FloorFlags==1&&!Town->Carry&&!Binding.State&&Life.Hour==7&&Life.Cash==60&&Life.BookStep==7;
  UE_LOG(LogTemp,Display,TEXT("CANAL BIND CANCEL %s room=%d flags=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Town->Room,FloorFlags);
 }
 Tap(10265,EKeys::One);
 for(int I=0;I<3;I++){
  int F=10270+I*620;
  Tap(F,EKeys::T);Tap(F+199,EKeys::F);Tap(F+205,EKeys::T);Tap(F+289,EKeys::F);
  if(I==0)Tap(F+295,EKeys::F);
  Tap(F+300,I==2?EKeys::Z:EKeys::C);
  if(I==1)Tap(F+305,EKeys::C);
  Tap(F+310,EKeys::F);
  if(!I)Shot(F+336,TEXT("BindPress.png"));
  Tap(F+373,I==0?EKeys::Three:I==1?EKeys::One:EKeys::Two);
  Tap(F+590,EKeys::F);
  if(I==1)Shot(F+608,TEXT("Shelved.png"));
 }
 Shot(12122,TEXT("BindPaid.png"));
 if(TownFrame==12125){
  bool Ok=Binding.Mask==7&&Binding.Bonus==8&&!Binding.State&&Life.Hour==9&&Life.Cash==102&&Life.BookStep==8&&Life.BookHelp==7&&Life.Energy==81;
  UE_LOG(LogTemp,Display,TEXT("CANAL BIND SHIFT %s state=%d mask=%d cash=%d step=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Binding.State,Binding.Mask,Life.Cash,Life.BookStep);
 }
 Tap(12130,EKeys::Two);Tap(12136,EKeys::Q);
 if(TownFrame==12143){
  bool Ok=Life.Hour==10&&Life.Cash==102&&Life.Energy==91&&Town->Room==-1&&AtMarket&&Town->MarketSide&&Town->Near()==2;
  UE_LOG(LogTemp,Display,TEXT("CANAL BIND RETURN %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
 }
 if(TownFrame==12150){
  Life=FLife{};Life.BookStep=9;Life.BookHelp=7;
 }
 Tap(12154,EKeys::E);Tap(12160,EKeys::Three);Tap(12166,EKeys::One);
 Tap(12264,EKeys::F);
 if(TownFrame==12269)FloorFlags=ReaderCarry&&Town->Carry?1:0;
 Tap(12276,EKeys::R);
 if(TownFrame==12281&&!ReaderCarry&&ReaderPick<0)FloorFlags|=2;
 Tap(12289,EKeys::Q);
 if(TownFrame==12295){
  bool Ok=!InStore.Active&&!Life.BookDay&&Life.Hour==7&&Life.Cash==60&&!Life.Recommended&&FloorFlags==3;
  UE_LOG(LogTemp,Display,TEXT("CANAL READER CANCEL %s flags=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FloorFlags);
 }
 Tap(12300,EKeys::Three);
 for(int K=0;K<3;K++){
  int F=12306+K*429;
  if(!K)Shot(F+118,TEXT("Wish.png"));
  if(InStore.Active&&InStore.Round==K){
   int Right=0;
   for(int J=0;J<3;J++)if(InStore.Options[K][J]==InStore.Visitors[K])Right=J;
   int Choice=K==1?(Right+1)%3:Right;
   Tap(F+122,Choice==0?EKeys::One:Choice==1?EKeys::Two:EKeys::Three);
  }
  Tap(F+252,EKeys::F);Tap(F+255,EKeys::T);
  if(!K)Shot(F+300,TEXT("InTransit.png"));
  if(TownFrame==F+310&&Town->Carry&&Town->GripWidth()>40&&Town->GripWidth()<63)FloorFlags|=4<<K;
  if(K==2)Shot(F+408,TEXT("Reader.png"));
  Tap(F+417,EKeys::F);
 }
 Shot(12753,TEXT("BookExchange.png"));
 if(TownFrame==12756&&Town->Loan>=0&&Town->Departing)FloorFlags|=32;
 Shot(13630,TEXT("ReadPaid.png"));Tap(13641,EKeys::Three);
 if(TownFrame==13650){
  int N=0;
  for(int K=0;K<6;K++)if(Life.ReaderReply(K)&&Life.Bond[K]==1)N++;
  bool Ok=Life.BookDay==1&&Life.Hour==9&&Life.Cash==108&&Life.Food==67&&Life.Energy==80&&N==2&&FloorFlags==63&&!InStore.Active&&!Town->Carry;
  UE_LOG(LogTemp,Display,TEXT("CANAL READER SHIFT %s readers=%d flags=%d round=%d cash=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),N,FloorFlags,InStore.Round,Life.Cash);
 }
 Tap(13760,EKeys::Q);
 if(TownFrame==13770){
  UE_LOG(LogTemp,Display,TEXT("CANAL LOAN RETURN %s"),Town->Loan<0&&Town->Visitor<0&&Town->Room==-1?TEXT("PASS"):TEXT("FAIL"));
 }
 if(TownFrame>=13771)BreakfastTest();
}

