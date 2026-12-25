#include "River.h"
#include "TownStage.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
#include "UnrealClient.h"
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl,JiangAn,"JiangAn");
ARiverMode::ARiverMode(){HUDClass=ARiverHUD::StaticClass();DefaultPawnClass=nullptr;}

void ARiverHUD::StartLife()
{
 using E=FLife::EResume;
 const auto Status=Life.Resume(Slot);
 if(Status==E::Current){Note=TEXT("已接续上次生活");return;}
 if(Status==E::Backup||Status==E::Pending){
  Note=Status==E::Pending?TEXT("已恢复上次未写完的进度"):TEXT("主存档不可用，已恢复上一份备份");
  if(!Testing)SaveFailed=!Life.Save(Slot);
  return;
 }
 Panel=9;Person=3;
 Note=Status==E::Damaged?TEXT("存档无法读取，原文件会单独保留"):TEXT("先跟许师傅聊聊旧渡口的事吧");
}
void ARiverHUD::BeginPlay()
{
 Super::BeginPlay();
 PlayerOwner->bShowMouseCursor=true;
 PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
 TownTesting=FParse::Param(FCommandLine::Get(),TEXT("TownTest"));
 Testing=TownTesting||FParse::Param(FCommandLine::Get(),TEXT("RiverTest"));
 Slot=FPaths::ProjectSavedDir()/TEXT("JiangAn.dat");
 if(!Testing)StartLife();
 if(Testing&&!TownTesting){
  UE_LOG(LogTemp,Display,TEXT("RIVER RECOVERY TEST %s"),FLife::RecoveryTest()?TEXT("PASS"):TEXT("FAIL"));
  UE_LOG(LogTemp,Display,TEXT("RIVER CUE TEST %s"),CueTest()?TEXT("PASS"):TEXT("FAIL"));
  UE_LOG(LogTemp,Display,TEXT("RIVER COUNTER TEST %s"),FCounterJob::Test()?TEXT("PASS"):TEXT("FAIL"));
  bool Passed=FLife::Test();
  bool Loads=FVanLoad::Test();
  Life.Hour=16;BeginLoading();Loads &= Panel==0;
  Life.Hour=17;Life.Energy=23;BeginLoading();Loads &= Panel==0;
  Life.Energy=24;BeginLoading();Loads &= Panel==10;
  LoadInput(0);LoadInput(-1);
  Loads &= Panel==0&&Life.Hour==17&&Life.Cash==60&&Life.Energy==24;
  Life=FLife{};
  UE_LOG(LogTemp,Display,TEXT("RIVER CARGO TEST %s"),Loads?TEXT("PASS"):TEXT("FAIL"));
  const FLife Original=Life;
  Open(5,false); Select(0); Select(-1);
  bool Checks=Panel==0 && Life.Cash==60 && Life.Hour==7;
  Open(5,false);
  for(int I=0;I<5;I++){
   Address=I%2?101:100;
   Select(0);
  }
  Checks &= Panel==0 && Life.Cash==108 && Life.Hour==9 && Hits==3;
  Open(3,false);Clock=0;Select(0);Select(0);Select(0);
  Checks &= Panel==0 && Hits==1 && Life.Cash==212 && Life.Hour==13;
  Open(3,false);Select(0);Select(-1);
  Checks &= Panel==0 && Life.Cash==212 && Life.Hour==13;
  Life=Original;Note=TEXT("先去劳务市场接一份日结吧");
  UE_LOG(LogTemp,Display,TEXT("RIVER PARTIAL TEST %s"),Checks?TEXT("PASS"):TEXT("FAIL"));
  UE_LOG(LogTemp,Display,TEXT("RIVER LIFE TEST %s"),Passed?TEXT("PASS"):TEXT("FAIL"));
 }
 const FString Dir=FPaths::ProjectContentDir()/TEXT("Street");
 const bool OriginalArt=FParse::Param(FCommandLine::Get(),TEXT("ArchitectureArtTest"))||FParse::Param(FCommandLine::Get(),TEXT("ReferenceArtTest"))||FParse::Param(FCommandLine::Get(),TEXT("ReferenceArtMovie"))||FParse::Param(FCommandLine::Get(),TEXT("CurrentCastArtTest"));
 if(!OriginalArt){
  if(FPaths::FileExists(Dir/TEXT("BookCart.png")))BookArt=FImageUtils::ImportFileAsTexture2D(Dir/TEXT("BookCart.png"));
  Faces=FImageUtils::ImportFileAsTexture2D(Dir/TEXT("Neighbors.png"));
 }
 if((TownTesting||!Testing)&&!FParse::Param(FCommandLine::Get(),TEXT("Classic"))){
  Town=GetWorld()->SpawnActor<ATownStage>();
  if(Town&&Town->Create(PlayerOwner)){
   if(!Testing){
    Community.Load(FPaths::ProjectSavedDir()/TEXT("Chongqing.dat"));
    Town->Dress(Community.Outfit);
   }
   if(TownTesting&&!OriginalArt){
    bool Result=Town->TravelTest();
    UE_LOG(LogTemp,Display,TEXT("CANAL ROUTES %s"),Result?TEXT("PASS"):TEXT("FAIL"));
    Town->Switch(false,{0,12});
   }
   if(Panel==9)Panel=0;
   if(Note.IsEmpty()||Note.Contains(TEXT("许师傅")))Note=TEXT("找许师傅接委托，或按 1 先挣份日结。");
   return;
  }
  if(TownTesting){FPlatformMisc::RequestExit(false);return;}
  Town=nullptr;Note=TEXT("三维街区未载入，已切换横版。");
 }
 MarketDay=FImageUtils::ImportFileAsTexture2D(Dir/TEXT("MarketDay.png"));
 MarketNight=FImageUtils::ImportFileAsTexture2D(Dir/TEXT("MarketNight.png"));
 if(Testing)UE_LOG(LogTemp,Display,TEXT("RIVER BOOK TEST %s"),BookArt&&MarketDay&&FBookCart::Test()?TEXT("PASS"):TEXT("FAIL"));
 if(Testing)UE_LOG(LogTemp,Display,TEXT("RIVER MARKET TEST %s"),MarketDay&&MarketNight&&FMarketRoute::Test()?TEXT("PASS"):TEXT("FAIL"));
 Night=FImageUtils::ImportFileAsTexture2D(Dir/TEXT("Night.png"));
 Yard=FImageUtils::ImportFileAsTexture2D(Dir/TEXT("Yard.png"));
 Street=FImageUtils::ImportFileAsTexture2D(Dir/TEXT("street.png"));
 Hero=FImageUtils::ImportFileAsTexture2D(Dir/TEXT("Walk.png"));
 UE_LOG(LogTemp,Display,TEXT("RIVER TEXTURES %d %d"),Street?Street->GetSizeX():0,Hero?Hero->GetSizeX():0);
}
void ARiverHUD::Do(int P,int C)
{
 const FShift A=Life.Offer(P,C);
 Note=Life.Apply(P,C);
 if(Note.IsEmpty()){
  Note=FString::Printf(TEXT("%s   %+d 元   心情 %+d"),A.Label,A.Income,A.MoodChange);
  if(A.Income>0)Cue(EStreetCue::Paid);
  Commit();
 }
}
namespace {
 const float Stops[]={56,202,456,708,946,1170};
}
bool ARiverHUD::Walk(float Dt)
{
 if(Target!=X){
  int Dir=Target>X?1:-1;
  if(Dir!=Facing)Phase=0;
  Facing=Dir;
 }
 float Old=X;
 X=FMath::FInterpConstantTo(X,Target,Dt,AtMarket?222.f:156.f);
 bool Moving=Old!=X;
 if(Route.Active)Route.Distance+=FMath::Abs(X-Old);
 Phase=Moving?FMath::Fmod(Phase+FMath::Abs(X-Old),128.f):0;
 return Moving;
}
void ARiverHUD::DrawStreet(float OX,float OY,float S,float Dt,bool Moving)
{
 const FLinearColor Ink(.009f,.025f,.03f,.94f),Gold(1,.62f,.20f),White(1,.95f,.81f),Mint(.32f,.85f,.67f);
 auto Box=[&](float A,float B,float W,float H,FLinearColor Col){DrawRect(Col,OX+A*S,OY+B*S,W*S,H*S);};
 auto Label=[&](float A,float B,const FString& T,float Size,FLinearColor Col){
  DrawText(T,Col,OX+A*S,OY+B*S,GEngine->GetMediumFont(),Size*S);
 };
 bool Dark=Life.Hour>=19;
 if(AtMarket)DrawTexture(Dark?MarketNight.Get():MarketDay.Get(),OX,OY,1280*S,720*S,0,0,1,1);
 else if(Dark&&Night)DrawTexture(Night,OX,OY,1280*S,720*S,0,0,1,1);
 else if(Street)DrawTexture(Street,OX,OY,1280*S,720*S,0,0,1,1);
 if(!Dark&&Life.Hour>=17)Box(0,0,1280,720,FLinearColor(.01f,.035f,.11f,Life.Hour>=18?.35f:.19f));
 Ambient=FMath::Fmod(Ambient+Dt,3600.f);
 bool Rain=Life.Day%3==0;
 if(Rain){
  Box(0,0,1280,720,FLinearColor(.02f,.04f,.09f,.29f));
  for(int I=0;I<145;I++){
   float Y=FMath::Fmod(I*137.f+Ambient*(285+I%5*30),720.f);
   float L=FMath::Fmod(I*187.f+1440-Y*.22f,1280.f);
   DrawLine(OX+L*S,OY+Y*S,OX+(L-3)*S,OY+(Y+13)*S,FLinearColor(.69f,.83f,1,.31f),S);
  }
 }else for(int I=0;I<22;I++){
  float A=Ambient*(.65f+.03f*(I%5))+I*39;
  float Y=FMath::Fmod(A*58,555.f);
  float L=FMath::Fmod(50+I*351.f+Y*.32f+22*FMath::Sin(A*2),1280.f);
  DrawLine(OX+L*S,OY+Y*S,OX+(L+6*FMath::Cos(A*4))*S,OY+(Y+3)*S,FLinearColor(1,.55f,.09f,.72f),2*S);
 }
 if(!AtMarket){
 for(int I=0;I<26;I++){
  float T=Ambient*2+I;
  Box(14+I%6*12+4*FMath::Sin(T),289+I*2,5+5*FMath::Sin(T),1.5f,FLinearColor(1,.81f,.46f,.52f));
 }
 if(!Dark&&Life.Hour>=17)for(float L:Stops){
  for(int I=1;I<=36;I++){
   float W=I*1.7f;
   Box(L-W,242-I,W*2,I*2,FLinearColor(1,.42f,.07f,.009f));
  }
 }
 // Fine steam above the broth pot, drifting with the breeze.
 for(int Strand=0;Strand<4;Strand++){

  for(int J=1;J<=16;J++){
   float Rise=J/16.f;
   float Flow=Ambient*1.9f+Strand*1.56f-Rise*5.f;
   FVector2D Point(361+Strand*4+Rise*(11*FMath::Sin(Flow)-8),377-Rise*(45+5*Strand));
   float Radius=1.5f+Rise*6;
   Box(Point.X-Radius,Point.Y,Radius*2,4.8f,FLinearColor(1,.93f,.79f,.095f*(1-Rise)));
  }
 }
 }else{
  // Small wakes on the river, clear of the pier.
  for(int I=0;I<18;++I){
   float Ripple=Ambient*1.6f+I;
   Box(1169+I%5*22+6*FMath::Sin(Ripple),399+I*2,7+5*FMath::Cos(Ripple),1.5f,FLinearColor(1,.76f,.42f,.43f));
  }
 }
 if(AtMarket&&Life.BookStep==9)DrawCart(OX+831*S,OY+382*S,.61f*S);
 if(Hero){
  int Frame=Moving?int(Phase/16)+1:0;
  Seen|=1<<Frame;
  const int Centers[]={275,628,990,1347,1702,628,990,1347,1702};
  const float U=(Centers[Frame]-Facing*150)/1983.f;
  float Span=Moving?14+16*FMath::Square(FMath::Cos(Phase*PI/64.f)):13;
  for(int I=0;I<5;I++){
   float Radius=Span*(1-I*.12f);
   Box(X-Radius,513-I,2*Radius,2+2*I,FLinearColor(0,0,0,.13f));
  }
  // Reduce slide during ground contact without stopping forward motion.
  const float Plant=Moving?-Facing*1.45f*FMath::Sin(Phase*PI/8.f):0.f;
  const float Lift=Moving?1.4f*FMath::Sin(Phase*PI/32.f):0.f;
  DrawTexture(Hero,OX+(X-51+Plant)*S,OY+(386-Lift)*S,102*S,132*S,U,Frame>4?397.f/793:0,300.f*Facing/1983,388.f/793);
 }
 Box(0,0,1280,80,Ink);
 Label(28,20,AtMarket?TEXT("南桥集市"):TEXT("江岸谋生记"),1.8f,Gold);
 Label(235,25,FString::Printf(TEXT("第 %d 天    %02d:00"),Life.Day,Life.Hour),1.4f,White);
 Label(438,22,FString::Printf(TEXT("￥%d"),Life.Cash),1.7f,Gold);
 const int V[]={Life.Energy,Life.Food,Life.Mood};
 const TCHAR* StatLabels[]={TEXT("体力"),TEXT("饱腹"),TEXT("心情")};
 for(int I=0;I<3;I++){
  float Left=640+I*210;
  Label(Left,13,FString::Printf(TEXT("%s    %d"),StatLabels[I],V[I]),1.25f,White);
  Box(Left,50,160,5,FLinearColor(.12f,.16f,.16f));
  Box(Left,50,V[I]*1.6f,5,V[I]<20?Gold:Mint);
 }
}
void ARiverHUD::DrawHUD()
{
 Super::DrawHUD();
 if(!Canvas||!PlayerOwner||Canvas->SizeX<1||Canvas->SizeY<1)return;
 const float S=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
 const float OX=(Canvas->SizeX-S*1280)*.5f,OY=(Canvas->SizeY-S*720)*.5f;

 const TCHAR* Names[]={TEXT("江边"),TEXT("旅社"),TEXT("面馆"),TEXT("劳务市场"),TEXT("修车铺"),TEXT("快递站")};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 if(Key(EKeys::M)){
  Muted=!Muted;
  Note=Muted?TEXT("已关闭游戏音效"):TEXT("已开启游戏音效");
  if(!Muted)Cue(EStreetCue::Match);
 }
 float MX=-1,MY=-1;
 bool Click=PlayerOwner->GetMousePosition(MX,MY)&&Key(EKeys::LeftMouseButton);
 if(Testing&&Frames>=466&&Frames<538){
  // Use virtual screen coordinates in offscreen tests without moving the OS pointer.
  MX=OX+S*(Panel==6?608:Panel==7?850:550);
  MY=OY+S*(Panel?472:644);
  Click=Key(EKeys::LeftMouseButton);
 }
 if(Testing&&Frames>=638&&Frames<=950&&AtMarket){
  MX=OX+S*TestMarketX; MY=OY+S*184;
  Click=Key(EKeys::LeftMouseButton);
 }
 if(Testing&&Frames>=1629&&Frames<=1632){
  MX=OX+S*960;MY=OY+S*510;Click=Key(EKeys::LeftMouseButton);
 }
 MX=(MX-OX)/S; MY=(MY-OY)/S;
 const float Dt=FMath::Min(GetWorld()->GetDeltaSeconds(),0.1f);
 if(Town){
  DrawTown(OX,OY,S,MX,MY,Click,Dt);
  if(TownTesting)TownTest();
  return;
 }
 if(AtMarket){
  DrawMarket(OX,OY,S,MX,MY,Click,Dt);
  if(Testing){++Frames;TestKeys();}
  return;
 }
 bool Busy=Panel!=0;
 if(!Busy&&(Key(EKeys::G)||(Click&&MX>=1018&&MX<1250&&MY>=515&&MY<562))){
  EnterMarket(false);Click=false;Busy=AtMarket;
 }
 FString Advice;
 int Rest=Life.RecoveryStop(Advice);
 if(!Busy&&Rest>=0&&(Key(EKeys::R)||(Click&&MX>=432&&MX<890&&MY>=515&&MY<562))){
  Target=Stops[Rest];Click=false;
 }
 if(!Busy&&Click&&Life.Story<18&&MX>=312&&MX<=794&&MY>=96&&MY<140){
  Target=Stops[Life.Contact()];Click=false;
 }
 bool Guide=Key(EKeys::F1)||(Click&&MY>=96&&MY<140&&MX>=810&&MX<1015);
 bool Journal=Key(EKeys::J)||(Click&&MY>=96&&MY<140&&MX>=26&&MX<=300);
 bool Ledger=Key(EKeys::B)||(Click&&MY>=96&&MY<140&&MX>=1030&&MX<=1250);
 if(!Busy&&!Guide&&!Journal&&!Ledger&&Click&&MY>80&&MY<572){
  Target=FMath::Clamp(MX,36.f,1244.f);
  if(MY<460)for(float Stop:Stops)if(FMath::Abs(Stop-MX)<80){Target=Stop;break;}
 }
 const int Axis=int(PlayerOwner->IsInputKeyDown(EKeys::D)||PlayerOwner->IsInputKeyDown(EKeys::Right))-int(PlayerOwner->IsInputKeyDown(EKeys::A)||PlayerOwner->IsInputKeyDown(EKeys::Left));

 if(!Busy&&Axis)Target=FMath::Clamp(X+Axis*Dt*156,36.f,1244.f);
 if(Testing&&Frames==4){Do(3,0);Target=946;}
 bool Moving=Walk(Dt);
 if(Testing){
  if(Frames==142)Open(4,true);
  if(Frames==150)Select(1);
  if(Frames==152)Open(5,false);
  if(Frames>=162&&Frames<167)Select((Address-1)/100);
  if(Frames==170)Open(3,false);
  if(Frames>=180&&Frames<183){Clock=0;Select(0);}
 }
 int Place=-1;
 for(int I=0;I<6;I++)if(FMath::Abs(Stops[I]-X)<68)Place=I;
 if(!Busy&&(Guide||Journal||Ledger)){
  Target=X;Person=Place;Feedback.Empty();Panel=Guide?9:Journal?4:5;
 }
 else if(!Busy&&Place>=0&&X==Target){
  if(Key(EKeys::F)||(Click&&MX>=432&&MX<824&&MY>=573&&MY<604))Open(Place,true);
  else if(Key(EKeys::One)||Key(EKeys::E)||(Click&&MY>=604&&MY<692&&MX>=432&&MX<824))Open(Place,false);
  else if(Key(EKeys::Two)||(Click&&MY>=604&&MY<692&&MX>=836&&MX<1248)){
   if(Place==5)BeginLoading();
   else if(Place==3)EnterMarket(true);
   else Do(Place,1);
  }
 }
 const FLinearColor Ink(.009f,.025f,.03f,.94f),Gold(1,.62f,.20f),White(1,.95f,.81f),Mint(.32f,.85f,.67f);
 auto Box=[&](float A,float B,float W,float H,FLinearColor Col){DrawRect(Col,OX+A*S,OY+B*S,W*S,H*S);};
 auto Label=[&](float A,float B,const FString& T,float Size,FLinearColor Col){
  DrawText(T,Col,OX+A*S,OY+B*S,GEngine->GetMediumFont(),Size*S);
 };
 if(Panel==10){
  DrawLoading(OX,OY,S,MX,MY,Click,Busy,Dt);
  if(Testing){++Frames;TestKeys();}
  return;
 }
 if(AtMarket){
  DrawMarket(OX,OY,S,MX,MY,false,0);
  if(Testing){++Frames;TestKeys();}
  return;
 }
 DrawStreet(OX,OY,S,Dt,Moving);
 bool Rain=Life.Day%3==0;
 for(int I=0;I<6;I++){
  float W=I==3?124:96;
  int Close=Life.Errand(I).Close;
  if(Life.Visit[I]!=Life.Day&&Life.Hour>=Close-3&&Life.Hour<Close){
   Box(Stops[I]-47,200,94,27,Ink);
   Label(Stops[I]-38,203,TEXT("忙时招工"),1.08f,Mint);
  }
  Box(Stops[I]-W/2,156,W,40,I==Place?Gold:Ink);
  Label(Stops[I]-W/2+16,164,Names[I],1.2f,I==Place?Ink:White);
 }
 Box(26,96,274,44,Ink);
 Label(40,106,FString::Printf(TEXT("[J]  旧渡口   %d / 6    %s"),Life.Story/3,Rain?TEXT("雨"):TEXT("晴")),1.25f,Gold);
 Box(810,96,205,44,Ink);
 Label(827,106,TEXT("[F1]  街区指南"),1.25f,White);
 Box(1030,96,220,44,Ink);
 Label(1044,106,TEXT("[B]  修车摊账本"),1.25f,Mint);
 if(!Panel){
  bool Hover=MX>=1018&&MX<1250&&MY>=515&&MY<562;
  Box(1018,515,232,47,Hover?Gold:Ink);
  Box(1018,515,4,47,Mint);
  Label(1037,524,TEXT("[G]  去南桥集市"),1.31f,Hover?Ink:Mint);
 }
 if(Rest>=0&&!Panel){
  bool Hot=MX>=432&&MX<890&&MY>=515&&MY<562;
  Box(432,515,458,47,Hot?Gold:Ink);
  Box(432,515,4,47,Gold);
  Label(450,525,TEXT("[R]  ")+Advice,1.17f,Hot?Ink:Gold);
 }
 Box(0,572,1280,148,Ink);
 Label(28,588,Life.Stall?TEXT("江湾修车摊  ·  已开张"):FString::Printf(TEXT("开摊目标   手艺 %d/5   本金 600 元"),Life.Skill),1.17f,Gold);
 Label(28,632,Note,1.03f,White);
 Label(28,674,SaveFailed?TEXT("保存失败，请检查磁盘空间和写入权限"):(Muted?TEXT("A / D 步行    [M] 音效关    行动后自动保存"):TEXT("A / D 步行    [M] 音效开    行动后自动保存")),.96f,SaveFailed?Gold:Mint);
 const TCHAR* People[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨"),TEXT("许师傅"),TEXT("老周"),TEXT("小满")};
 if(Life.Story<18){
  const TCHAR* Goals[]={TEXT("码头搬货"),TEXT("买红烧肉饭"),TEXT("包裹分拣"),TEXT("学徒或出摊"),TEXT("住多人间"),TEXT("江边散心")};
  int Dest=Life.Contact();
  const TCHAR* Next=Life.Story%3==1?Goals[Life.Story/3]:Life.Story%3==2?TEXT("交差领报酬"):TEXT("接委托");
  Box(312,96,482,44,Ink);
  Label(329,106,FString::Printf(TEXT("%s   /   %s    ·    %s"),Names[Dest],People[Dest],Next),1.22f,White);
  Box(Stops[Dest]-32,196,64,4,Gold);
 }
 if(Place>=0&&X==Target){
  Label(434,575,FString::Printf(TEXT("[F]  和%s聊聊    交情 %d / 5"),People[Place],Life.Bond[Place]),1.12f,Gold);
  for(int I=0;I<2;I++){
   float Left=432+I*404;
   FShift A=Life.Offer(Place,I);
   Box(Left,604,392,88,FLinearColor(.037f,.083f,.088f));
   Box(Left,604,4,88,I?Mint:Gold);
   Label(Left+17,612,FString::Printf(TEXT("[%d]  %s    %+d 元"),I+1,A.Label,A.Income),1.3f,White);
   FString Time=Place==1?TEXT("次日 7 点"):FString::Printf(TEXT("%d 小时"),A.CostHours);
   if(Place==3&&I==1){
    Label(Left+17,652,Life.Hour>18?TEXT("今天已停单，明天 7 点再来"):TEXT("南桥 2 小时   体力 -12   饱腹 -12   奖金至多 18 元"),1.05f,Gold);
   }else if(Place==5&&I==1&&Life.Hour>20){
    Label(Left+17,652,TEXT("今天已停单，明天 17 点再来"),1.03f,Gold);
   }else if(Place==5&&I==1&&Life.Hour<17){
    Label(Left+17,652,TEXT("17–20 点开工   /   3 小时   奖金最高 30 元"),1.02f,Gold);
   }else{
    Label(Left+17,652,FString::Printf(TEXT("%s    体力 %+d    饱腹 %+d"),*Time,A.Stamina,A.Satiety),1.06f,Mint);
   }
  }
 }else Label(480,623,TEXT("靠近店门后，按 1 或 2 选择行动"),1.4f,White);
 DrawPanels(OX,OY,S,MX,MY,Click,Busy,Dt);

 if(Testing){
  ++Frames;
  if(Frames==3)FScreenshotRequest::RequestScreenshot(TEXT("RiverStart.png"),false,false);
  if(Frames==140){
   UE_LOG(LogTemp,Display,TEXT("RIVER WALK X=%.1f cash=%d"),X,Life.Cash);
   FScreenshotRequest::RequestScreenshot(TEXT("RiverEnd.png"),false,false);
  }
  if(Frames==147)FScreenshotRequest::RequestScreenshot(TEXT("Meet.png"),false,false);
  if(Frames==158)FScreenshotRequest::RequestScreenshot(TEXT("Sort.png"),false,false);
  if(Frames==176)FScreenshotRequest::RequestScreenshot(TEXT("Dock.png"),false,false);
  if(Frames==186){Panel=4;Person=3;Feedback.Empty();}
  if(Frames==190)FScreenshotRequest::RequestScreenshot(TEXT("Journal.png"),false,false);
  if(Frames==192){
   UE_LOG(LogTemp,Display,TEXT("RIVER QUEST frames=%d bond=%d cash=%d hour=%d portraits=%d"),Seen,Life.Bond[4],Life.Cash,Life.Hour,Faces?1:0);
   Life.Day=3;Life.Skill=5;Life.Stall=1;Panel=5;
  }
  if(Frames==199)FScreenshotRequest::RequestScreenshot(TEXT("Market.png"),false,false);
  if(Frames==201)Panel=0;
  if(Frames==207)FScreenshotRequest::RequestScreenshot(TEXT("Rain.png"),false,false);
  if(Frames>=215)TestKeys();
 }
}

void ARiverHUD::DrawPanels(float OX,float OY,float S,float MX,float MY,bool Click,bool Busy,float Dt)
{
 const TCHAR* Names[]={TEXT("江边"),TEXT("旅社"),TEXT("面馆"),TEXT("劳务市场"),TEXT("修车铺"),TEXT("快递站")};
 const TCHAR* People[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨"),TEXT("许师傅"),TEXT("老周"),TEXT("小满")};
 const FLinearColor Ink(.009f,.025f,.03f,.94f),Gold(1,.62f,.20f),White(1,.95f,.81f),Mint(.32f,.85f,.67f);
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Box=[&](float A,float B,float W,float H,FLinearColor Col){DrawRect(Col,OX+A*S,OY+B*S,W*S,H*S);};
 auto Label=[&](float A,float B,const FString& T,float Size,FLinearColor Col){
  DrawText(T,Col,OX+A*S,OY+B*S,GEngine->GetMediumFont(),Size*S);
 };
 if(Panel){
  Box(0,0,1280,720,FLinearColor(.002f,.01f,.015f,.57f));
  Box(204,164,872,392,Ink);Box(204,164,872,4,Gold);
  Box(926,182,128,40,FLinearColor(.06f,.1f,.11f));
  Label(937,191,TEXT("[Q]  离开"),1.14f,White);
  int Pick=-2;
  if(Key(EKeys::Q)||(Click&&MY>180&&MY<224&&MX>925&&MX<1055))Pick=-1;
  else if(Key(EKeys::One)||Key(EKeys::SpaceBar))Pick=0;
  else if(Key(EKeys::Two))Pick=1;
  else if(Key(EKeys::Three))Pick=2;
  auto Btn=[&](int Id,float Left,float Width,const FString& Text){
   bool Hover=MX>=Left&&MX<Left+Width&&MY>=448&&MY<515;
   Box(Left,448,Width,67,Hover?Gold:FLinearColor(.051f,.13f,.13f));
   Label(Left+16,467,Text,1.23f,Hover?Ink:White);
   if(Click&&Hover)Pick=Id;
  };
  if((Panel==5||Panel==8)&&Life.Stall){
   Box(719,182,194,40,FLinearColor(.04f,.11f,.12f));
   Label(733,191,Panel==5?TEXT("[H]  最近流水"):TEXT("[H]  返回账本"),1.13f,Mint);
   if(Key(EKeys::H)||(Click&&MX>=719&&MX<913&&MY>=182&&MY<222)){
    Panel=Panel==5?8:5;Pick=-2;Feedback.Empty();
   }
  }
  if(Panel==9){
   Label(241,198,TEXT("初到江湾街"),1.92f,Gold);
   Label(241,250,Town?TEXT("WASD 行走，Shift 奔跑，滚轮缩放，Z / C 调整视角。"):TEXT("你带着 60 元来到江边。先挣一份日结，再跟老周学门手艺。"),1.32f,White);
   Label(241,303,Town?TEXT("01    J 接委托，1 进货仓。走到传送台按 F 取货，送到对应货位按 F。"):TEXT("01    在劳务市场按 J 接委托，按 1 搬货。指针进入绿区时按空格。"),1.19f,Mint);
   Label(241,344,Town?TEXT("02    按 Tab 打开地图，点店名自动步行。到店按 F 找街坊聊天。"):TEXT("02    做完再按 J 交差。点击店名步行过去，按 F 找街坊聊聊或接短工。"),1.19f,White);
   Label(241,385,TEXT("03    按 G 去南桥，按 F 接书车委托。劳务市场按 2 可接跑腿单。"),1.19f,White);
   Btn(0,240,388,TEXT("[1]  查看旧渡口委托"));
   Btn(-1,646,394,TEXT("[Q]  自由探索"));
  }else if(Panel==8){
   Label(242,195,TEXT("江湾修车摊   /   最近五笔"),1.55f,Gold);
   Label(243,251,TEXT("时间"),1.15f,Mint);
   Label(452,251,TEXT("项目"),1.15f,Mint);
   Label(637,251,TEXT("顾客"),1.15f,Mint);
   Label(782,251,TEXT("数量"),1.15f,Mint);
   Label(924,251,TEXT("收支"),1.15f,Mint);
   const TCHAR* Kinds[]={TEXT("常规交车"),TEXT("精修成功"),TEXT("街坊优惠"),TEXT("返工交车"),TEXT("购入配件"),TEXT("升级工具"),TEXT("南桥合购")};
   if(!Life.Receipts.Num())Label(245,319,TEXT("暂无流水。首次进货、升级工具或出摊后显示。"),1.21f,White);
   int Row=0;
   for(const auto& R:Life.Receipts){
    float Y=293+Row++*43;
    Box(240,Y-6,798,1,FLinearColor(.06f,.15f,.16f));
    Label(243,Y,FString::Printf(TEXT("第%d天  %02d:00"),R.Day,R.Hour),1.14f,White);
    Label(452,Y,Kinds[R.Kind],1.14f,White);
    Label(637,Y,R.Customer>=0?People[R.Customer]:TEXT("—"),1.14f,White);
    Label(782,Y,FString::Printf(TEXT("%d %s"),R.Quantity,R.Kind==5?TEXT("级"):R.Kind>=4?TEXT("件"):TEXT("单")),1.14f,White);
    Label(924,Y,FString::Printf(TEXT("%+d 元"),R.Amount),1.14f,R.Amount>0?Mint:Gold);
   }
  }else if(Panel==6||Panel==7){
   int Rider=Life.Rider();
   if(Faces)DrawTexture(Faces,OX+240*S,OY+205*S,206*S,206*S,(Rider%3)/3.f,(Rider/3)*.5f,1.f/3,.5f);
   Label(472,205,FString::Printf(TEXT("%s的车    /    交情 %d"),People[Rider],Life.Bond[Rider]),1.55f,Gold);
   if(Panel==6){
    int Pay=Life.Offer(4,0).Income;
    Label(472,257,FString::Printf(TEXT("本班 %d 单   耗时 3 小时   配件 %d / %d"),Life.Clients(),Life.Clients(),Life.Stock),1.19f,White);
    Label(472,299,FString::Printf(TEXT("精修多花 1 小时和 6 体力，答对加 %d 元。"),Life.Tip()),1.12f,Mint);
    Label(472,338,TEXT("街坊价少收 18 元，交情 +2，心情 +10。"),1.12f,Mint);
    Label(472,381,Feedback.IsEmpty()?TEXT("按 Q 收起工单，不扣配件。"):Feedback,1.08f,Gold);
    Btn(0,240,248,FString::Printf(TEXT("[1] 常规  %d 元"),Pay));
    Btn(1,500,264,TEXT("[2] 精修诊断"));
    Btn(2,776,264,FString::Printf(TEXT("[3] 街坊价  %d 元"),Pay-18));
   }else{
    const TCHAR* Faults[]={TEXT("昨晚刚打足气，今早后轮又瘪了。"),TEXT("捏紧刹把，车轮还是照转不误。"),TEXT("踩踏时链条往下垂，过坎就掉。")};
    Label(472,266,Faults[Life.Fault()],1.34f,White);
    Label(472,322,TEXT("先检查哪里？选对可赚精修费，交情 +1。"),1.15f,Mint);
    Label(472,368,TEXT("选错需返工，保留基础收入，心情 -3。"),1.1f,Gold);
    Btn(0,240,250,TEXT("[1] 内胎漏点"));
    Btn(1,504,250,TEXT("[2] 刹车线"));
    Btn(2,768,270,TEXT("[3] 链条松紧"));
   }
  }else if(Panel==4){
   const TCHAR* Titles[]={TEXT("最后一船木料"),TEXT("给船工留碗饭"),TEXT("迟到的船票"),TEXT("锈住的链条"),TEXT("留一盏灯"),TEXT("听见汽笛")};
   const TCHAR* StoryLines[]={TEXT("渡口要复航了，还缺人把木料搬上岸。"),TEXT("老船工忙到现在，替他点份热饭吧。"),TEXT("首航船票混进了包裹，帮我找出来。"),TEXT("送票的车掉链子了，来搭把手？"),TEXT("首航前得试住一晚，看看船员房漏不漏雨。"),TEXT("陪我去江边坐坐，等第一声汽笛。")};
   const TCHAR* Tasks[]={TEXT("劳务市场 · 完成码头搬货"),TEXT("面馆 · 买红烧肉饭"),TEXT("快递站 · 完成包裹分拣"),TEXT("修车铺 · 当学徒或出摊修车"),TEXT("旅社 · 住多人间一晚"),TEXT("江边 · 散心一次")};
   int Who=Life.Contact(),I=Life.Story/3,Step=Life.Story%3;
   if(Who<0){
    Label(250,210,TEXT("旧渡口   /   首航"),1.92f,Gold);
    Label(250,293,TEXT("陈伯把第一张船票塞给你。对岸的灯，一盏接一盏亮起来。"),1.39f,White);
    Label(250,360,TEXT("渡船恢复通航。修车摊每班多一位客人，按 G 可去南桥渡口检票。"),1.25f,Mint);
    Btn(-1,245,790,TEXT("回到江湾街"));
   }else{
    if(Faces)DrawTexture(Faces,OX+240*S,OY+205*S,208*S,208*S,(Who%3)/3.f,(Who/3)*.5f,1.f/3,.5f);
    Label(476,204,FString::Printf(TEXT("旧渡口  %02d    %s"),I+1,Titles[I]),1.6f,Gold);
    Label(476,253,FString::Printf(TEXT("%s   /   %s     报酬 %d 元"),People[Who],Names[Who],30+I*10),1.16f,Mint);
    Label(476,300,StoryLines[I],1.16f,White);
    Label(476,346,Step==2?TEXT("事情办妥了，回去交差吧。"):Tasks[I],1.19f,Gold);
    Label(476,389,Feedback,1.04f,Mint);
    if(Person!=Who || Step==1)Btn(-1,242,796,FString::Printf(TEXT("返回街道    /    前往%s"),Names[Who]));
    else Btn(0,242,796,Step?TEXT("[1]  交差领报酬    交情 +1    心情 +8"):TEXT("[1]  接下委托"));
   }
  }else if(Panel==5){
   Label(245,201,TEXT("江湾修车摊   /   账本"),1.65f,Gold);
   if(!Life.Stall){
    Label(245,277,TEXT("找老周当学徒或帮南桥修书车。手艺满 5 点可开摊，送六份配件。"),1.3f,White);
    Label(245,350,FString::Printf(TEXT("手艺   %d / 5         本金   %d / 600 元"),Life.Skill,Life.Cash),1.44f,Mint);
    Btn(-1,245,790,TEXT("返回街道"));
   }else{
    Label(245,263,FString::Printf(TEXT("库存 %d / 30      工具 Lv.%d      累计接单 %d      经营净收支 %+d 元（不含开摊）"),Life.Stock,Life.Tools,Life.Sales,Life.Profit),1.15f,White);
    Label(245,301,FString::Printf(TEXT("营业额 %d 元      配件支出 %d 元      工具支出 %d 元"),Life.Turnover(),Life.SupplyCost(),Life.UpgradeCost()),1.16f,Mint);
    Label(245,339,FString::Printf(TEXT("单价 %d 元     下一班预计 %d 单    收入 %d 元"),32+15*Life.Price,Life.Clients(),Life.Stock?Life.Offer(4,0).Income:0),1.35f,Gold);
    Label(245,389,Feedback.IsEmpty()?(Life.BookStep==9?FString::Printf(TEXT("南桥旧书店合购   3 件 27 元 / 8 件 %d 元   %s"),Life.GroupPrice(8),Life.GroupDay==Life.Day?TEXT("今天已进货"):TEXT("按 G 后按 F 前往")):FString(TEXT("提价减少客流，升级工具能多接单。去南桥按 F 修好书车可合购。"))):Feedback,1.15f,Mint);
    Btn(0,245,240,TEXT("[1]  进 6 件   ¥60"));
    Btn(1,500,220,TEXT("[2]  切换售价"));
    Btn(2,735,300,Life.Tools==3?TEXT("工具已升满"):FString::Printf(TEXT("[3]  升工具   ¥%d"),180+Life.Tools*120));
   }
  }else if(Panel==1){
   const TCHAR* Lines[]={TEXT("潮水要涨了，趁现在把网收上来。"),TEXT("河风好，晒的床单一会儿就干。"),TEXT("今晚码头加班，得多备两盆面。"),TEXT("这摞招工单，明早得贴到渡口去。"),TEXT("补胎先找漏点，别一上来就抹胶。"),TEXT("末班车快到了，空筐还没码好。")};
   const TCHAR* Help[]={TEXT("收渔网"),TEXT("收床单"),TEXT("揉面团"),TEXT("理招工单"),TEXT("找漏点"),TEXT("码空筐")};
   const TCHAR* Perks[]={TEXT("捡瓶多赚 3 元"),TEXT("住宿减 5 元"),TEXT("吃饭减 3 元"),TEXT("日结加 8 元"),TEXT("学徒或出摊多赚 10 元"),TEXT("快递工作加 6 元")};
   if(Faces)DrawTexture(Faces,OX+238*S,OY+203*S,212*S,212*S,(Person%3)/3.f,(Person/3)*.5f,1.f/3,.5f);
   Label(482,208,People[Person],1.95f,Gold);
   Label(612,218,FString::Printf(TEXT("交情   %d / 5"),Life.Bond[Person]),1.18f,Mint);
   const TCHAR* Friends[]={TEXT("你来啦，今早给你留了个好钓位。"),TEXT("靠江的床铺，我特地给你留着。"),TEXT("面还是少放辣？给你多搁把葱。"),TEXT("码头缺个熟手，我先写了你的名。"),TEXT("你上回补的胎，车主说一点不漏。"),TEXT("你来得正好，咱俩一人守一排。")};
   const TCHAR* Sail[]={TEXT("听见了吗？还是从前那声汽笛。"),TEXT("这两天，住店的船员可多了。"),TEXT("头班船一到，面就要下锅啦。"),TEXT("渡口活多了，大家都有盼头了。"),TEXT("船一靠岸，修车摊就排起了队。"),TEXT("有了船，对岸的包裹当天就到。")};
   const TCHAR* Reply=Life.Story==18?Sail[Person]:Life.Bond[Person]>=2?Friends[Person]:Lines[Person];
   if(const TCHAR* Review=Life.Review(Person))Reply=Review;
   if(const TCHAR* Reader=Life.ReaderReply(Person))Reply=Reader;
   if(const TCHAR* TeaLine=TeaReview(Person))Reply=TeaLine;
   FString FruitReply=Town?Town->GroceryReply(Person):FString();
   Label(482,272,FruitReply.IsEmpty()?FString(Reply):FruitReply,1.36f,White);
   Label(482,323,FString(Life.Bond[Person]>=2?TEXT("熟客待遇    "):TEXT("交情达到 2    "))+Perks[Person],1.15f,Gold);
   bool Done=Life.Visit[Person]==Life.Day;
   FShift Job=Life.Errand(Person);
   bool Active=Life.Hour>=Job.Close-3&&Life.Hour<Job.Close;
   Label(482,358,Done?TEXT("今天聊过了，明天再来吧。"):Feedback.IsEmpty()?TEXT("帮忙花 1 小时、5 体力，恢复 8 心情。"):Feedback,1.1f,Mint);
   if(!Done){
    Label(482,392,FString::Printf(TEXT("%02d–%02d 点   %s   1小时  体力%d  饱腹%+d"),Job.Close-3,Job.Close,Job.Label,Job.Stamina,Job.Satiety),1.02f,Active?Mint:White);
    Btn(0,238,230,TEXT("[1]  闲聊  交情 +1"));
    Btn(1,478,286,FString::Printf(TEXT("[2]  %s  交情 +2"),Help[Person]));
    Btn(2,774,270,FString::Printf(TEXT("[3]  %s  +%d元"),Active?TEXT("接班"):TEXT("未开班"),Job.Income));
   }else Btn(-1,238,802,TEXT("回到街上"));
  }else{
   bool Sort=Panel==2;
   Label(245,198,Sort?TEXT("快递站   /   分拣包裹"):TEXT("码头   /   落货入位"),1.75f,Gold);
   Label(245,252,FString::Printf(TEXT("第 %d / %d 件      已完成 %d 件正确操作      底薪 %d 元，正确每件 +%d 元"),Round+1,Sort?5:3,Hits,Life.Offer(Person,0).Income,Sort?4:8),1.16f,White);
   if(Sort){
    Box(245,302,790,72,White);
    Label(270,319,FString::Printf(TEXT("收件地址      江湾街   %03d 号"),Address),1.85f,Ink);
    Btn(0,245,250,TEXT("[1]   1 — 100 号"));
    Btn(1,515,250,TEXT("[2]   101 — 200 号"));
    Btn(2,785,250,TEXT("[3]   201 — 300 号"));
   }else{
    Clock=FMath::Fmod(Clock+Dt*(.48f+.09f*Round),1.f);
    Box(250,316,780,34,FLinearColor(.12f,.17f,.18f));
    Box(520,316,240,34,Mint);
    Box(633+375*FMath::Sin(Clock*2*PI),303,14,60,Gold);
    Btn(0,245,790,TEXT("[空格]   指针进入绿色区域时落货"));
   }
   Label(245,392,Feedback.IsEmpty()?TEXT("完成本班才结算，提前离开不扣时间。"):Feedback,1.15f,Mint);
  }
  if(Pick!=-2&&Busy)Select(Pick);
 }

}
