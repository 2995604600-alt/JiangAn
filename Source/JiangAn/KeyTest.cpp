#include "River.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameViewportClient.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::TestKeys()
{
 auto Send=[this](FKey Key,bool Down){
  auto* Client=GetWorld()->GetGameViewport();
  PlayerOwner->InputKey(FInputKeyEventArgs(Client->Viewport,FInputDeviceId::CreateFromInternalId(0),Key,
   Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Tap=[&](int At,FKey Key){
  if(Frames==At||Frames==At+1)Send(Key,Frames==At);
 };
 if(Frames==215){
  Life=FLife{};X=Target=708;Panel=0;Note.Empty();
 }
 Tap(218,EKeys::J);
 Tap(222,EKeys::One);
 Tap(226,EKeys::One);
 // Use the rendered dial as the only timing cue.
 if(Frames>226&&Frames<340&&Panel==3){
  float Distance=FMath::Abs(FMath::Sin(Clock*2*PI));
  if(PlayerOwner->IsInputKeyDown(EKeys::SpaceBar))Send(EKeys::SpaceBar,false);
  else if(Distance<.16f)Send(EKeys::SpaceBar,true);
 }
 Tap(343,EKeys::J);
 Tap(347,EKeys::One);
 if(Frames==351||Frames==447)Send(EKeys::A,Frames==351);
 Tap(452,EKeys::F);
 if(Frames==457)FScreenshotRequest::RequestScreenshot(TEXT("Shift.png"),false,false);
 Tap(460,EKeys::Three);
 if(Frames==466){
  bool Pass=Life.Story==3&&Life.Hour==12&&Life.Cash==226&&Life.Visit[2]==1&&FMath::Abs(X-456)<68&&Panel==0;
  UE_LOG(LogTemp,Display,TEXT("RIVER INPUT TEST %s story=%d cash=%d hour=%d X=%.1f panel=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),Life.Story,Life.Cash,Life.Hour,X,Panel);
  Life=FLife{}; Life.Stall=1; Life.Skill=5; X=Target=946;
 }
 Tap(470,EKeys::LeftMouseButton);
 if(Frames==474)FScreenshotRequest::RequestScreenshot(TEXT("Order.png"),false,false);
 Tap(477,EKeys::LeftMouseButton);
 if(Frames==482)FScreenshotRequest::RequestScreenshot(TEXT("Diagnosis.png"),false,false);
 Tap(485,EKeys::LeftMouseButton);
 if(Frames==492){
  bool Pass=Life.Cash==225&&Life.Profit==165&&Life.Hour==11&&Life.Stock==3&&Life.Bond[3]==1&&Panel==0;
  UE_LOG(LogTemp,Display,TEXT("RIVER ORDER TEST %s cash=%d profit=%d stock=%d panel=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),Life.Cash,Life.Profit,Life.Stock,Panel);
 }
 Tap(494,EKeys::B);
 Tap(498,EKeys::One);
 Tap(501,EKeys::H);
 Tap(505,EKeys::One);
 if(Frames==509)FScreenshotRequest::RequestScreenshot(TEXT("Receipts.png"),false,false);
 if(Frames==513){
  bool Pass=Panel==8&&Life.Cash==165&&Life.Stock==9&&Life.Receipts.Num()==2&&Life.Receipts[1].Amount==165&&Life.Review(3);
  UE_LOG(LogTemp,Display,TEXT("RIVER HISTORY TEST %s"),Pass?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};Panel=0;X=Target=708;
  Slot=FPaths::ProjectSavedDir()/TEXT("RecoveryTests")/FGuid::NewGuid().ToString();
  StartLife();
 }
 if(Frames==517)FScreenshotRequest::RequestScreenshot(TEXT("Guide.png"),false,false);
 Tap(521,EKeys::One);
 Tap(525,EKeys::One);
 Tap(529,EKeys::F1);
 Tap(533,EKeys::Q);
 if(Frames==538){
  bool Pass=Life.Story==1&&Panel==0&&Life.Cash==60&&Life.Hour==7;
  UE_LOG(LogTemp,Display,TEXT("RIVER GUIDE TEST %s"),Pass?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};Life.Hour=19;X=Target=1170;Panel=0;Note=TEXT("小满在等最后一车货。");
 }
 if(Frames==541)FScreenshotRequest::RequestScreenshot(TEXT("Night.png"),false,false);
 Tap(545,EKeys::Two);
 Tap(550,EKeys::Two);
 Tap(553,EKeys::BackSpace);
 if(Frames>=556&&Frames<574){
  int I=(Frames-556)/3;
  int Mask=Van.Solution();
  Tap(556+3*I,Mask&(1<<I)?EKeys::Two:EKeys::One);
 }
 if(Frames==567)FScreenshotRequest::RequestScreenshot(TEXT("Loading.png"),false,false);
 if(Frames==576)FScreenshotRequest::RequestScreenshot(TEXT("Balanced.png"),false,false);
 Tap(580,EKeys::SpaceBar);
 if(Frames==585){
  bool Valid=Panel==0&&Life.Cash==165&&Life.Hour==22&&Life.Food==55&&Van.Dispatched&&Night&&Yard;
  UE_LOG(LogTemp,Display,TEXT("RIVER NIGHT TEST %s cash=%d hour=%d bonus=%d"),Valid?TEXT("PASS"):TEXT("FAIL"),Life.Cash,Life.Hour,Van.Bonus());
  Life.Energy=4;
 }
 if(Frames==589)FScreenshotRequest::RequestScreenshot(TEXT("Rest.png"),false,false);
 Tap(591,EKeys::R);
 if(Frames==596){
  bool Valid=Target==202&&X<1170&&Life.Cash==165&&Life.Hour==22;
  UE_LOG(LogTemp,Display,TEXT("RIVER REST TEST %s"),Valid?TEXT("PASS"):TEXT("FAIL"));
  Life=FLife{};X=Target=708;Panel=0;
 }
 Tap(600,EKeys::G);
 if(Frames==604)FScreenshotRequest::RequestScreenshot(TEXT("MarketStreet.png"),false,false);
 Tap(607,EKeys::One);
 Tap(611,EKeys::G);
 Tap(615,EKeys::Two);
 Tap(620,EKeys::Q);
 if(Frames==624){
  bool Valid=!AtMarket&&!Route.Active&&Life.Cash==55&&Life.Hour==8&&Life.Food==100&&X==708;
  UE_LOG(LogTemp,Display,TEXT("RIVER RETURN TEST %s"),Valid?TEXT("PASS"):TEXT("FAIL"));
 }
 Tap(626,EKeys::Two);
 if(Frames==633)FScreenshotRequest::RequestScreenshot(TEXT("MarketRun.png"),false,false);
 if(Frames>=638&&Frames<=1122){
  int Cards[]={0,1,2};
  for(int I=0;I<2;I++)for(int J=I+1;J<3;J++)if(Route.Dest[Cards[I]]>Route.Dest[Cards[J]])Swap(Cards[I],Cards[J]);
  if(FMarketRoute::Start-FMarketRoute::Stops[Route.Dest[Cards[0]]]>FMarketRoute::Stops[Route.Dest[Cards[2]]]-FMarketRoute::Start)Swap(Cards[0],Cards[2]);
  const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three};
  const int StartAt[]={638,768,947},DropAt[]={763,942,1120};
  for(int I=0;I<3;++I){
   if(Frames==StartAt[I])TestMarketX=FMarketRoute::Stops[Route.Dest[Cards[I]]];
   Tap(StartAt[I],EKeys::LeftMouseButton);
   Tap(DropAt[I],Keys[Cards[I]]);
  }
 }
 if(Frames==1125)FScreenshotRequest::RequestScreenshot(TEXT("MarketPaid.png"),false,false);
 Tap(1128,EKeys::G);
 if(Frames==1132){
  bool Valid=!AtMarket&&!Route.Active&&Route.Count==0&&X==708&&Life.Cash==105&&Life.Hour==10&&Life.Bond[3]==1&&Life.Energy==84;
  UE_LOG(LogTemp,Display,TEXT("RIVER DELIVERY TEST %s cash=%d hour=%d bond=%d"),Valid?TEXT("PASS"):TEXT("FAIL"),Life.Cash,Life.Hour,Life.Bond[3]);
  Life.Hour=19;Life.Story=18;
 }
 Tap(1135,EKeys::G);
 if(Frames==1140)X=Target=FMarketRoute::Stops[3];
 if(Frames==1144)FScreenshotRequest::RequestScreenshot(TEXT("MarketLights.png"),false,false);
 Tap(1147,EKeys::Two);
 if(Frames==1152){
  bool Valid=AtMarket&&!Route.Active&&Life.Cash==169&&Life.Hour==21;
  UE_LOG(LogTemp,Display,TEXT("RIVER FERRY TEST %s"),Valid?TEXT("PASS"):TEXT("FAIL"));
  AtMarket=false;Life=FLife{};Life.Skill=4;Life.Cash=640;X=Target=946;
 }
 Tap(1156,EKeys::G);
 Tap(1160,EKeys::F);
 if(Frames==1164)FScreenshotRequest::RequestScreenshot(TEXT("BookStory.png"),false,false);
 Tap(1167,EKeys::One);
 if(Frames==1171)FScreenshotRequest::RequestScreenshot(TEXT("BookChoice.png"),false,false);
 Tap(1174,EKeys::One);
 Tap(1179,EKeys::One);
 Tap(1272,EKeys::F);
 Tap(1276,EKeys::One);
 Tap(1280,EKeys::Two);
 Tap(1284,EKeys::One);
 Tap(1372,EKeys::F);
 Tap(1377,EKeys::One);
 Tap(1382,EKeys::One);
 Tap(1386,EKeys::One);
 if(Frames==1390)FScreenshotRequest::RequestScreenshot(TEXT("BookOpen.png"),false,false);
 Tap(1393,EKeys::One);
 if(Frames==1397)FScreenshotRequest::RequestScreenshot(TEXT("BookReader.png"),false,false);
 Tap(1400,EKeys::One);
 Tap(1404,EKeys::Q);
 if(Frames==1408){
  bool Valid=AtMarket&&!BookOpen&&!Cart.Active&&Life.BookStep==9&&Life.BookHelp==5&&Life.Cash==696&&Life.Hour==11&&Life.Skill==5&&!Life.BookDay;
  UE_LOG(LogTemp,Display,TEXT("RIVER CHAPTER TEST %s step=%d cash=%d hour=%d"),Valid?TEXT("PASS"):TEXT("FAIL"),Life.BookStep,Life.Cash,Life.Hour);
 }
 Tap(1411,EKeys::F);
 Tap(1415,EKeys::One);
 if(Frames>=1419&&Frames<=1428){
  const FKey Picks[]={EKeys::One,EKeys::Two,EKeys::Three};
  int Offset=(Frames-1419)%4;
  for(int I=0;I<3;++I){
   if(!Offset&&Cart.Active&&Cart.Options[Cart.Round][I]==Cart.Visitors[Cart.Round])Send(Picks[I],true);
   if(Offset==1)Send(Picks[I],false);
  }
 }
 if(Frames==1430){
  bool Valid=BookOpen&&!Cart.Active&&Cart.Matches==3&&Life.BookDay==1&&Life.Cash==756&&Life.Hour==13&&Life.Recommended;
  UE_LOG(LogTemp,Display,TEXT("RIVER READER TEST %s hits=%d cash=%d"),Valid?TEXT("PASS"):TEXT("FAIL"),Cart.Matches,Life.Cash);
 }
 Tap(1434,EKeys::Q);Tap(1438,EKeys::G);
 Tap(1443,EKeys::Two);Tap(1448,EKeys::G);
 Tap(1452,EKeys::F);Tap(1624,EKeys::F);
 if(Frames==1618)FScreenshotRequest::RequestScreenshot(TEXT("BookStreet.png"),false,false);
 if(Frames==1274)FScreenshotRequest::RequestScreenshot(TEXT("BookCitrus.png"),false,false);
 if(Frames==1375)FScreenshotRequest::RequestScreenshot(TEXT("BookShelf.png"),false,false);
 if(Frames==1627)FScreenshotRequest::RequestScreenshot(TEXT("BookCoop.png"),false,false);
 Tap(1630,EKeys::LeftMouseButton);Tap(1635,EKeys::Two);
 Tap(1640,EKeys::Q);Tap(1644,EKeys::G);Tap(1648,EKeys::B);
 if(Frames==1652)FScreenshotRequest::RequestScreenshot(TEXT("BookLedger.png"),false,false);
 Tap(1656,EKeys::H);
 if(Frames==1660)FScreenshotRequest::RequestScreenshot(TEXT("BookReceipt.png"),false,false);
 if(Frames==1665){
  bool Valid=Panel==8&&Life.Stall&&Life.Stock==14&&Life.Cash==100&&Life.PartsPaid==56&&Life.Profit==-56&&Life.Turnover()==0&&Life.Receipts.Num()==1&&Life.Receipts[0].Kind==6;
  UE_LOG(LogTemp,Display,TEXT("RIVER COOP TEST %s panel=%d stock=%d cash=%d paid=%d"),Valid?TEXT("PASS"):TEXT("FAIL"),Panel,Life.Stock,Life.Cash,Life.PartsPaid);
  FPlatformMisc::RequestExit(false);
 }
}

