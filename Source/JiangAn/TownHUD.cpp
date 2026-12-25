#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARiverHUD::DrawTown(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 if(FParse::Param(FCommandLine::Get(),TEXT("ArchitectureArtTest"))||FParse::Param(FCommandLine::Get(),TEXT("ReferenceArtTest"))||FParse::Param(FCommandLine::Get(),TEXT("ReferenceArtMovie"))||FParse::Param(FCommandLine::Get(),TEXT("CurrentCastArtTest")))return;
 Town->CheckOrders(Life.Day,Life.Hour);
 if(Town->Room>=0){RoomHUD(OX,OY,S,MX,MY,Click,Dt);return;}
 const TCHAR* Main[]={TEXT("江边"),TEXT("旅社"),TEXT("面馆"),TEXT("劳务市场"),TEXT("修车铺"),TEXT("快递站")};
 const TCHAR* Neighbors[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨"),TEXT("许师傅"),TEXT("老周"),TEXT("小满")};
 const TCHAR* South[]={TEXT("早点铺"),TEXT("果蔬摊"),TEXT("旧书店"),TEXT("渡口")};
 const FLinearColor Ink(.009f,.022f,.028f,.93f),Gold(1,.59f,.154f),Paper(1,.955f,.833f),Mint(.29f,.869f,.68f),Tile(.032f,.066f,.078f,.96f);
 auto Box=[&](float L,float T,float W,float H,FLinearColor C){DrawRect(C,OX+L*S,OY+T*S,W*S,H*S);};
 auto Title=[&](float L,float T,const FString& Str,float Size,FLinearColor C){DrawText(Str,C,OX+L*S,OY+T*S,GEngine->GetMediumFont(),Size*S);};
 auto Hit=[&](float L,float T,float W,float H){return MX>=L&&MX<L+W&&MY>=T&&MY<T+H;};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Tap=[&](float L,float T,float W,float H){return Click&&Hit(L,T,W,H);};
 auto NameAt=[&](int P){return AtMarket?South[P]:Main[P];};
 if(TownTesting&&TownFrame>=1064&&TownFrame<2650&&MapShown&&Route.Active){
  int Next=4;
  for(int I=0;I<3;I++)if(!Route.Done[I])Next=FMath::Min(Next,Route.Dest[I]);
  auto Dest=Town->Door(Next);
  MX=640+Dest.X*.218f;MY=345-Dest.Y*.184f;Click=Key(EKeys::LeftMouseButton);
 }
 bool Busy=Panel!=0||BookOpen;
 bool JustChanged=false;
 bool Rain=Life.Day%3==0;
 bool HadMap=MapShown;
 FVector2D Axis(0,0);
 FString Advice;
 int Recover=Life.RecoveryStop(Advice);
 int Goal=AtMarket?Life.BookPlace():Life.Contact();
 if(!Busy&&!MapShown&&!Route.Active&&Key(EKeys::V)){
  Town->Studio=false;Town->StudioPose=0;Town->CloseUp=398;Town->Portrait=!Town->Portrait;Town->Path.Reset();
  if(!Town->Portrait)Town->Yaw=-12;
 }
 if(Town->Portrait){
  if(Key(EKeys::Q)||Key(EKeys::Home)){Town->Portrait=false;Town->Studio=false;Town->Yaw=-12;}
  else if(Key(EKeys::P)){
   Town->Studio=!Town->Studio;Town->StudioPose=0;
   if(!Town->Studio)Town->CloseUp=FMath::Min(540.f,Town->CloseUp);
  }
  if(Town->Studio&&Key(EKeys::H))Town->MatchReference();
  if(Town->Studio&&Key(EKeys::K)){
   Town->StudioPose=(Town->StudioPose+1)%3;Town->StudioCycle=0;
   if(Town->StudioPose)Town->CloseUp=626;
  }
  if(Key(EKeys::M))Town->ShowMood(3.6f);
  int Zoom=int(Down(EKeys::Hyphen))-int(Down(EKeys::Equals));
  Town->CloseUp=FMath::Clamp(Town->CloseUp+Dt*164*Zoom+23*(int(Key(EKeys::MouseScrollDown))-int(Key(EKeys::MouseScrollUp))),250.f,Town->Studio?680.f:540.f);
  if(Down(EKeys::C))Town->Yaw+=Dt*62;
  if(Down(EKeys::Z))Town->Yaw-=Dt*62;
  Town->Step(Dt,{},false,Life.Hour,Rain,Life.BookStep==9);
  if(Town->Studio){
   Box(18,14,475,41,Ink);
   Title(32,20,FString::Printf(TEXT("试衣间    /    %s     K 切换动作    H 原画姿势"),Town->StudioPose==3?TEXT("侧身"):Town->StudioPose==1?TEXT("行走"):Town->StudioPose==2?TEXT("跑步"):TEXT("站立")),1.13f,Mint);
   Box(18,655,389,42,Ink);Title(32,662,TEXT("Z C 环绕    滚轮缩放    M 微笑    P 街景    Q 退出"),1.02f,Mint);
  }else{
   Box(20,653,819,45,Ink);Title(36,661,TEXT("人物近景    P  试衣间     Z / C  环绕    滚轮  缩放     M  微笑     V / Q  返回"),1.19f,Mint);
  }
  return;
 }
 int Door=Town->Near();
 bool CanEnter=!Busy&&!MapShown&&!Route.Active&&(AtMarket?(Door>=0&&Door<=3):Door>=1&&Door<=5);
 if(CanEnter&&(Key(EKeys::E)||Tap(19,191,232,41))){
  ServiceStage=BedMask=ServiceFails=0;ServiceTime=Pressure=0;Pumping=false;
  if(AtMarket){
   if(Door==3){
    Sailing=FCrossing{};Town->Enter(9);
    Note=Life.Story==18?TEXT("渡口已复航。可先免费练习，再接正式班。"):TEXT("可免费练习。完成旧渡口六章后可领薪或承包。");
    Town->Step(0,{},false,Life.Hour,false,false);Town->AtPier(Sailing,0);return;
   }
   if(Door==1){
    FruitShift=FOrchard{};Town->Enter(8);
    Note=TEXT("阿青在招人。按要求装果，第一次上秤就称准有奖金。");
    Town->Step(0,{},false,Life.Hour,false,false);Town->DisplayProduce(FruitShift,0);return;
   }
   if(Door==0){
    Kitchen=FBreakfast{};Town->Enter(7);
    Note=TEXT("帮厨有保底工资，自营按三碗实收减食材费结算。");
    Town->Step(0,{},false,Life.Hour,false,false);return;
   }
   Binding=FBindingShift{};Town->Enter(6);
   Note=TEXT("沈师傅在招短工。给三册旧书压平书脊，再按分类上架。");
   Town->Step(0,{},false,Life.Hour,false,false);return;
  }
  Town->Enter(Door);Town->Supplies(false,0,Door==4);Note=Door==2?TEXT("走到出餐台，按 1 或 2 点餐。"):TEXT("准备好了按 1 开工。");
  Town->Step(0,{},false,Life.Hour,false,false);return;
 }
 if(!Busy){
  if(Key(EKeys::Tab)||Tap(19,88,151,42)||(MapShown&&(Key(EKeys::Q)||Tap(954,166,108,42)))){
   MapShown=!MapShown;Click=false;
   Town->Path.Reset();
  }
  if(MapShown){
   for(int I=0;I<Town->Count();I++){
    auto Pt=Town->Door(I);
    if(Tap(576+Pt.X*.218f,322-Pt.Y*.184f,128,46)){
     Town->Navigate(I);MapShown=false;Click=false;
     Note=FString::Printf(TEXT("正在前往%s，按方向键可随时接管。"),NameAt(I));break;
    }
   }
  }else if(!HadMap){
   if(Key(EKeys::MouseScrollUp)||Key(EKeys::Equals))Town->Range=FMath::Max(785.f,Town->Range-185);
   if(Key(EKeys::MouseScrollDown)||Key(EKeys::Hyphen))Town->Range=FMath::Min(3240.f,Town->Range+185);
   if(Down(EKeys::C))Town->Yaw+=Dt*88;
   if(Down(EKeys::Z))Town->Yaw-=Dt*88;
   if(Key(EKeys::Home)){Town->Yaw=-12;Town->Range=2430;}
   Axis.X=int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left));
   Axis.Y=int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down));
   auto GoSouth=[&](bool Working){
    if(Working){
     Note=Route.Begin(Life);if(!Note.IsEmpty())return;
    }else Route=FMarketRoute{};
    Town->ReturnPos=Town->Here;AtMarket=true;JustChanged=true;
    Town->Switch(true,Working?FVector2D(0,-24):FVector2D(-1000,14));
    Note=Working?TEXT("三张单，按 Tab 查位置。"):TEXT("按 F 找街坊，一起修书车。");
   };
   if(!AtMarket&&!Route.Active&&(Key(EKeys::N)||Tap(715,88,185,42))){
    Town->Path.Reset();Town->DistrictStage=Community.Stage();Town->EnterChongqing(Community.Stage());
    Note=TEXT("欢迎来到山城社区。T 前往新地点，F 互动，Q 返回江湾街。");
    Town->Step(0,{},false,Life.Hour,false,false);return;
   }else if((Route.Active&&(Key(EKeys::Q)||Tap(179,88,205,42)))||(!Route.Active&&(Key(EKeys::G)||Tap(179,88,205,42)))){
    if(AtMarket){
     Note=Route.Active?TEXT("已取消派单，未扣时间和体力。"):TEXT("回到江湾街。");
     Route=FMarketRoute{};Town->Switch(false,Town->ReturnPos);JustChanged=true;AtMarket=false;
    }else GoSouth(false);
   }else if(!AtMarket&&(Key(EKeys::J)||Key(EKeys::B)||Key(EKeys::F1)||Tap(1111,88,148,42)||Tap(916,88,185,42))){
    Town->Path.Reset();Person=Town->Near()==Life.Contact()?Town->Near():Town->TalkTo()>=0?Town->TalkTo():Town->Near();Feedback.Empty();
    Panel=Key(EKeys::F1)?9:Key(EKeys::B)||Tap(1111,88,148,42)?5:4;
   }else if(!AtMarket&&Recover>=0&&(Key(EKeys::R)||Tap(22,541,465,39))){
    Town->Navigate(Recover);Note=Advice;
   }else if(!Route.Active&&Goal>=0&&(Key(EKeys::T)||Tap(19,141,370,40))){
    Town->Navigate(Goal);
    Note=FString::Printf(TEXT("到%s后按 %s 查看。"),NameAt(Goal),AtMarket?TEXT("F"):TEXT("J"));
   }else if(AtMarket&&!Route.Active&&(Key(EKeys::F)||Tap(26,597,366,40))){
    if(Town->Near()==Life.BookPlace()){
     Town->Path.Reset();BookOpen=true;Feedback.Empty();
    }else{Town->Navigate(Life.BookPlace());Note=TEXT("到店后按 F 交谈。");}
   }else if(Click&&MY>137&&MY<582){
    bool Found=false;
    for(int I=0;I<Town->Count();I++){
     auto Pt=Town->Door(I);
     FVector2D Screen;
     if(PlayerOwner->ProjectWorldLocationToScreen(FVector(Pt.Y+66,Pt.X-48,106),Screen)){
      if(FMath::Abs(Screen.X-OX-MX*S)<92*S&&FMath::Abs(Screen.Y-OY-MY*S)<110*S){
       Town->Navigate(I);Found=true;break;
      }
     }
    }
    if(!Found){
     FVector Ray,Dir;
     if(PlayerOwner->DeprojectScreenPositionToWorld(OX+MX*S,OY+MY*S,Ray,Dir)&&Dir.Z<-.01){
      auto Aim=Ray-Dir*(Ray.Z/Dir.Z);
      FVector2D Point(Aim.Y,Aim.X);
      if(!Town->Clear(Point)){
       for(int I=0;I<Town->Count();I++){
        auto Offset=Point-Town->Door(I);
        if(FMath::Abs(Offset.X)<280&&Offset.Y>0&&Offset.Y<750){Point=Town->Door(I);break;}
       }
      }
      Town->Plan(Point);
     }
    }
   }else if(!AtMarket&&Town->Near()==3&&(Key(EKeys::Two)||Tap(840,600,400,93)))GoSouth(true);
  }
 }
 if(Panel||BookOpen||MapShown||JustChanged)Axis=FVector2D::ZeroVector;
 Town->Step(Dt,Axis,Down(EKeys::LeftShift)||Down(EKeys::RightShift),Life.Hour,Rain,Life.BookStep==9);
 if(Route.Active)Route.Distance+=Town->StepLength*.29f;
 const int Place=Town->Near();
 if(!Busy&&!Panel&&!MapShown&&!BookOpen&&!JustChanged&&!HadMap){
  int Pick=-1;
  for(int I=0;I<(Route.Active?3:2);I++){
   bool Card=Route.Active?Tap(420+I*278,600,265,93):Tap(424+416*I,600,400,93);
   if(Card||Key(I==0?EKeys::One:I==1?EKeys::Two:EKeys::Three)||(I==0&&Key(EKeys::E)))Pick=I;
  }
  if((Place>=0||Town->TalkTo()>=0)&&!AtMarket&&(Key(EKeys::F)||Tap(26,597,366,40))){
   Town->Path.Reset();Open(Town->TalkTo()>=0?Town->TalkTo():Place,true);
  }else if(Pick>=0){
   if(Place<0)Note=TEXT("请先走到店门口。");
   else if(Route.Active){
    if(Route.Done[Pick])Note=TEXT("这张单已经签收。");
    else if(Route.Deliver(Place,Pick)){Note=FString::Printf(TEXT("%s已签收。"),NameAt(Place));Cue(EStreetCue::Match);}
    else{Note=TEXT("送错店，额外花了 5 分钟。");Cue(EStreetCue::Miss);}
   }else if(!AtMarket){
    Town->Path.Reset();
    if(!Pick&&(Place==3||Place==5)){
     Town->Enter(Place);StartFloor();
     Town->Step(0,{},false,Life.Hour,false,false);return;
    }
    if(!Pick)Open(Place,false);
    else if(Place==5)BeginLoading();
    else if(Place!=3)Do(Place,1);
   }else{
    const auto Job=Life.MarketOffer(Place,Pick);
    Note=Life.VisitMarket(Place,Pick);
    if(Note.IsEmpty()){
     Note=FString::Printf(TEXT("%s   %+d 元    心情 %+d"),Job.Label,Job.Income,Job.MoodChange);
     if(Job.Income>0)Cue(EStreetCue::Paid);
     Commit();
    }
   }
  }
 }
 if(Route.Active&&Route.Settle(Life)){
  Town->Path.Reset();
  Note=FString::Printf(TEXT("送达 %d 单   共得 %d 元（含奖金 %d 元）"),Route.Count,Route.Paid,Route.Bonus());
  Cue(EStreetCue::Paid);Commit();
 }
 if(Panel==10){DrawLoading(OX,OY,S,MX,MY,Click,Busy,Dt);return;}
 if(BookOpen){
  const int Before=Life.BookStep;
  DrawBooks(OX,OY,S,MX,MY,Click,Busy);
  if(!BookOpen&&Life.BookStep!=Before)Town->Navigate(Life.BookPlace());
  return;
 }
 Ambient=FMath::Fmod(Ambient+Dt,3600.f);
 if(Rain){
  for(int J=0;J<126;J++){
   float Y=FMath::Fmod(Ambient*(385+J%4*40)+139*J,720.f);
   float L=FMath::Fmod(J*131.f+1500.f-.21f*Y,1280.f);
   DrawLine(OX+L*S,OY+Y*S,OX+(L-3)*S,OY+(Y+16)*S,FLinearColor(.75f,.85f,1,.33f),S);
  }
 }
 Box(19,19,521,57,Ink);Box(19,19,5,57,Gold);
 Title(39,31,AtMarket?TEXT("南桥集市"):TEXT("江湾街"),1.55f,Gold);
 Title(177,34,FString::Printf(TEXT("第 %d 天   %02d:00   %s"),Life.Day,Life.Hour,Rain?TEXT("雨"):Life.Hour>=19?TEXT("夜"):TEXT("晴")),1.2f,Paper);
 Title(394,31,FString::Printf(TEXT("¥ %d"),Life.Cash),1.44f,Gold);
 const int V[]={Life.Energy,Life.Food,Life.Mood};
 const TCHAR* Stats[]={TEXT("体力"),TEXT("饱腹"),TEXT("心情")};
 Box(741,19,518,57,Ink);
 for(int I=0;I<3;++I){
  float Left=759+169*I;
  Title(Left,26,FString::Printf(TEXT("%s   %d"),Stats[I],V[I]),1.12f,Paper);
  Box(Left,59,140,4,Tile);Box(Left,59,V[I]*1.4f,4,V[I]<18?Gold:Mint);
 }
 auto Flag=[&](float L,float Top,float W,const FString& Txt,FLinearColor Col){
  bool Hot=Hit(L,Top,W,42);Box(L,Top,W,42,Hot?Gold:Ink);
  Title(L+14,Top+9,Txt,1.14f,Hot?Ink:Col);
 };
 Flag(19,88,151,TEXT("[Tab]  地图"),Paper);
 Flag(179,88,205,Route.Active?TEXT("[Q]  放弃派单"):AtMarket?TEXT("[G]  去江湾街"):TEXT("[G]  去南桥集市"),Mint);
 if(!AtMarket&&!Route.Active)Flag(715,88,185,TEXT("[N]  山城社区"),Mint);
 if(!AtMarket){
  Flag(916,88,185,FString::Printf(TEXT("[J]  旧渡口  %d/6"),Life.Story/3),Gold);
  Flag(1111,88,148,TEXT("[B]  账本"),Paper);
  if(Recover>=0)Flag(22,541,465,TEXT("[R]  ")+Advice,Gold);
 }
 if(!Route.Active&&Goal>=0){
  const TCHAR* Step=AtMarket?(Life.BookStep==9?TEXT("荐书与合购"):TEXT("流动书车")):Life.Story%3==0?TEXT("接委托"):Life.Story%3==1?TEXT("做委托"):TEXT("交差");
  Flag(19,141,370,FString::Printf(TEXT("[T]  %s    ·    %s    /    %s"),NameAt(Goal),AtMarket?TEXT("南桥"):Neighbors[Goal],Step),Gold);
 }
 if(CanEnter&&!JustChanged)Flag(19,191,232,FString::Printf(TEXT("[E]   进入%s"),AtMarket?South[Door]:Door==3?TEXT("码头货仓"):Main[Door]),Mint);
 if(!Town->Path.IsEmpty()){
  auto End=Town->Path.Last();FVector2D Dot;
  if(PlayerOwner->ProjectWorldLocationToScreen(FVector(End.Y,End.X,5),Dot)){
   for(int K=0;K<16;K++){
    float A=K*PI/8.f;
    DrawLine(Dot.X+22*S*FMath::Cos(A),Dot.Y+10*S*FMath::Sin(A),Dot.X+22*S*FMath::Cos(A+PI/8),Dot.Y+10*S*FMath::Sin(A+PI/8),Gold,2*S);
   }
  }
 }
 Box(19,589,1240,117,Ink);
 Box(19,589,5,117,Route.Active?Mint:Gold);
 if(Route.Active){
  Title(37,600,FString::Printf(TEXT("派单 %d/3    还剩 %d 分钟"),Route.Count,120-Route.Minutes()),1.3f,Gold);
  for(int I=0;I<3;++I){
   float L=420+I*278;
   Box(L,600,265,93,Tile);
   Title(L+14,613,FString::Printf(TEXT("[%d]  送到%s"),I+1,NameAt(Route.Dest[I])),1.25f,Paper);
   Title(L+14,653,Route.Done[I]?TEXT("已签收"):Place==Route.Dest[I]?TEXT("已到店，选择交单"):TEXT("按 Tab 查看位置"),1.06f,Mint);
  }
 }else{
  FString Prompt=AtMarket?TEXT("[F]  流动书车"):Place<0?TEXT("沿街探索"):FString::Printf(TEXT("%s    [F]  和%s聊聊"),Main[Place],Neighbors[Place]);
  int FriendID=Town->TalkTo();
  if(!AtMarket&&FriendID>=0)Prompt=FString::Printf(TEXT("%s   [F] %s · %s"),Place<0?TEXT("街头"):Main[Place],Neighbors[FriendID],*Town->Activity(FriendID));
  else if(!AtMarket&&Place>=0)Prompt=FString::Printf(TEXT("%s    [F] 找%s"),Main[Place],Neighbors[Place]);
  Title(37,599,Prompt,1.24f,Gold);
  if(Place>=0){
   for(int I=0;I<2;++I){
    const auto Job=AtMarket?Life.MarketOffer(Place,I):Life.Offer(Place,I);
    float L=424+I*416;
    bool Hover=Hit(L,600,400,93);
    Box(L,600,400,93,Hover?FLinearColor(.09f,.17f,.17f):Tile);Box(L,600,4,93,I?Mint:Gold);
    Title(L+17,610,FString::Printf(TEXT("[%d]  %s    %+d 元"),I+1,Job.Label,Job.Income),1.27f,Paper);
    FString Info=FString::Printf(TEXT("%d 小时    体力 %+d    饱腹 %+d"),Job.CostHours,Job.Stamina,Job.Satiety);
    if(!AtMarket&&Place==1)Info=TEXT("留宿至次日 7 点");
    if(!AtMarket&&Place==5&&I)Info=TEXT("17–20 点开工   3 小时   奖金最高 30 元");
    if(AtMarket&&Place==3&&I&&Life.Story<18)Info=TEXT("旧渡口复航后开放");
    else if(Life.Hour+Job.CostHours>Job.Close)Info=TEXT("今天已收工，明天再来");
    Title(L+17,651,Info,1.09f,I?Mint:Gold);
   }
  }else{
   Title(454,613,TEXT("点击地面前往目的地，或按 Tab 从地图选店。"),1.25f,Paper);
   Title(454,656,TEXT("Z / C    转动视角      滚轮    缩放      Home    复位      M    音效"),1.15f,Mint);
  }
 }
 Title(37,639,SaveFailed?TEXT("保存失败，请检查磁盘权限。"):Note,1.0f,Paper);
 Title(37,675,Route.Active?TEXT("走路计时，错投 +5 分钟，交单 +8 分钟"):(AtMarket?TEXT("WASD 移动    Shift 跑    按住 Z / C 转视角"):TEXT("WASD 移动    Shift 跑    V 近景    F1 指南")),.97f,Mint);
 if(MapShown){
  Box(0,0,1280,720,FLinearColor(.005f,.012f,.016f,.57f));
  Box(182,145,916,444,Ink);Box(182,145,916,4,Gold);
  Title(212,167,AtMarket?TEXT("南桥集市    /    步行地图"):TEXT("江湾街    /    步行地图"),1.52f,Gold);
  Title(948,170,TEXT("[Q]  关闭"),1.24f,Paper);
  Box(211,227,858,301,FLinearColor(.045f,.113f,.114f));
  Box(211,380,858,76,FLinearColor(.104f,.169f,.156f));
  for(int J=0;J<17;++J)Box(223+50*J,415,26,3,FLinearColor(.63f,.59f,.38f));
  Box(211,514,858,14,FLinearColor(.056f,.35f,.45f));
  for(int I=0;I<Town->Count();I++){
   auto P=Town->Door(I);
   float L=576+P.X*.218f,Y=322-P.Y*.184f;
   bool Selected=Hit(L,Y,128,46);
   Box(L,Y,128,46,Selected?Gold:Ink);
   Title(L+19,Y+9,NameAt(I),1.23f,Selected?Ink:Paper);
  }
  for(int I=0;I<Town->Count();I++){
   FVector2D Pt=Town->ResidentPos(I);Box(636+Pt.X*.218f,341-Pt.Y*.184f,8,8,Mint);
  }
  float PX=640+Town->Here.X*.218f,PY=345-Town->Here.Y*.184f;
  Box(PX-6,PY-6,12,12,Gold);Box(PX-3,PY-3,6,6,Paper);
  Title(212,543,TEXT("金色是你，绿色是街坊。点击店名自动步行，方向键可随时接管。"),1.16f,Mint);
 }
 DrawPanels(OX,OY,S,MX,MY,Click,Busy,Dt);
}

void ARiverHUD::TownTest()
{
 ++TownFrame;
 if(TownFrame==1&&FParse::Param(FCommandLine::Get(),TEXT("TeaTest")))TownFrame=21776;
 if(TownFrame==1&&FParse::Param(FCommandLine::Get(),TEXT("NeighborTest")))TownFrame=27900;
 if(TownFrame==1&&FParse::Param(FCommandLine::Get(),TEXT("RivetTest")))TownFrame=31767;
 if(TownFrame==1&&FParse::Param(FCommandLine::Get(),TEXT("PhotoTest")))TownFrame=36736;
 if(TownFrame==1&&(FParse::Param(FCommandLine::Get(),TEXT("ChongqingTest"))||FParse::Param(FCommandLine::Get(),TEXT("ArchitectureArtTest"))||FParse::Param(FCommandLine::Get(),TEXT("ReferenceArtTest"))||FParse::Param(FCommandLine::Get(),TEXT("ReferenceArtMovie"))||FParse::Param(FCommandLine::Get(),TEXT("CurrentCastArtTest"))))TownFrame=36840;
 if(TownFrame>=36840){ChongqingTest();return;}
 if(TownFrame>=36736){PhotoTest();return;}
 if(TownFrame>=31767){FitTest();return;}
 if(TownFrame>=31001){PumpTest();return;}
 if(TownFrame>=27900){NeighborTest();return;}
 if(TownFrame>=23968){FreightTest();return;}
 if(TownFrame>=21776){TeaTest();return;}
 auto Send=[this](FKey Key,bool Pressed){
  auto* Client=GetWorld()->GetGameViewport();
  PlayerOwner->InputKey(FInputKeyEventArgs(Client->Viewport,FInputDeviceId::CreateFromInternalId(0),Key,
    Pressed?IE_Pressed:IE_Released,Pressed?1.f:0.f,false,FPlatformTime::Cycles64()));
 };
 auto Hold=[&](int Start,int Stop,FKey Key){if(TownFrame==Start||TownFrame==Stop)Send(Key,TownFrame==Start);};
 auto Tap=[&](int Start,FKey Key){Hold(Start,Start+1,Key);};
 auto Shot=[&](int At,const TCHAR* File){if(TownFrame==At)FScreenshotRequest::RequestScreenshot(File,false,false);};
 if(FParse::Param(FCommandLine::Get(),TEXT("PortraitTest"))){
  if(TownFrame==1){Town->Switch(false,{-29,-349});Town->FaceWork(180);Town->Yaw=0;}
  Tap(4,EKeys::V);
  Hold(9,70,EKeys::Equals);
  Shot(80,TEXT("HeadOn.png"));
  Tap(86,EKeys::M);
  Shot(116,TEXT("Smile.png"));
  if(Town->Lid()>.96f&&TownFrame<150){
   Shot(TownFrame,TEXT("Blink.png"));
   UE_LOG(LogTemp,Display,TEXT("CANAL BLINK VALUE %.3f"),Town->Lid());
  }
  if(TownFrame==152)Town->Yaw=53;
  Shot(204,TEXT("ThreeQuarter.png"));
  if(TownFrame==211)Town->Yaw=90;
  Shot(255,TEXT("SideView.png"));
  Tap(267,EKeys::P);Shot(289,TEXT("StudioSide.png"));
  if(TownFrame==295)Town->Yaw=39;
  Shot(345,TEXT("StudioHead.png"));
  Tap(349,EKeys::K);Shot(384,TEXT("StudioWalk.png"));
  if(TownFrame==386&&Town->InStudio()&&Town->StudioPose==1&&Town->CloseUp>600)FreightFlags|=1;
  Tap(393,EKeys::K);Shot(416,TEXT("StudioRun.png"));
  if(TownFrame==422&&Town->InStudio()&&Town->StudioPose==2)FreightFlags|=2;
  Tap(427,EKeys::H);Shot(449,TEXT("ReferencePose.png"));
  if(TownFrame==454&&Town->InStudio()&&Town->StudioPose==3&&FMath::Abs(Town->StudioCycle-1.5f*PI)<.001f)FreightFlags|=4;
  Tap(460,EKeys::P);Tap(469,EKeys::Q);
  if(TownFrame>=484){
   bool Ok=FreightFlags==7&&!Town->InStudio()&&!Town->Portrait&&Town->Here.Equals({-29,-349},.01);
   UE_LOG(LogTemp,Display,TEXT("CANAL STUDIO %s bits=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),FreightFlags);
   FPlatformMisc::RequestExit(false);
  }
  return;
 }
 Shot(28,TEXT("Quay.png"));
 Tap(33,EKeys::F);Shot(39,TEXT("QuayTalk.png"));Tap(43,EKeys::Q);
 Tap(47,EKeys::J);Tap(50,EKeys::One);
 if(TownFrame==55){
  UE_LOG(LogTemp,Display,TEXT("CANAL CONTACT %s"),Life.Story==1&&Panel==0?TEXT("PASS"):TEXT("FAIL"));
 }
 Hold(58,148,EKeys::S);Shot(118,TEXT("Crossing.png"));
 if(TownFrame==25)PreviousNPC=Town->ResidentPos(0);
 if(TownFrame==149)UE_LOG(LogTemp,Display,TEXT("CANAL RESIDENT %s"),(Town->ResidentPos(0)-PreviousNPC).Size()>70?TEXT("PASS"):TEXT("FAIL"));
 if(TownFrame==150)Hits=Town->Here.Y< -350;
 Hold(152,220,EKeys::A);
 if(TownFrame==222)Hits+=Town->Here.X< -170;
 Hold(224,292,EKeys::D);
 if(TownFrame==294)Hits+=Town->Here.X>0;
 Hold(296,386,EKeys::W);
 if(TownFrame==389)UE_LOG(LogTemp,Display,TEXT("CANAL WALK %s east=%.1f north=%.1f"),Hits==3&&Town->Near()==3?TEXT("PASS"):TEXT("FAIL"),Town->Here.X,Town->Here.Y);
 Hold(392,399,EKeys::C);Hold(416,429,EKeys::C);Tap(400,EKeys::Tab);Shot(409,TEXT("QuayMap.png"));Tap(414,EKeys::Q);
 Shot(429,TEXT("QuaySide.png"));
 Tap(434,EKeys::G);Shot(448,TEXT("Bazaar.png"));Tap(451,EKeys::F);Shot(456,TEXT("QuayBook.png"));Tap(460,EKeys::One);
 Tap(464,EKeys::Q);
 if(TownFrame==470){
  UE_LOG(LogTemp,Display,TEXT("CANAL SOUTH %s"),AtMarket&&Life.BookStep==1&&!BookOpen?TEXT("PASS"):TEXT("FAIL"));
  Life.Hour=19;Life.BookStep=9;Town->Switch(true,{340,10});
 }
 Shot(504,TEXT("QuayNight.png"));Tap(510,EKeys::G);
 if(TownFrame==517){Life.Hour=11;Town->Switch(false,{-993,-923});Town->Yaw=173;}
 Shot(628,TEXT("QuayRiver.png"));
 Tap(638,EKeys::T);Tap(641,EKeys::Home);
 if(TownFrame==1044){
  UE_LOG(LogTemp,Display,TEXT("CANAL AUTOWALK %s"),Town->Near()==3?TEXT("PASS"):TEXT("FAIL"));
 }
 Tap(1048,EKeys::Two);
 if(TownFrame==1056){
  UE_LOG(LogTemp,Display,TEXT("CANAL DISPATCH %s"),AtMarket&&Route.Active?TEXT("PASS"):TEXT("FAIL"));
 }
 Shot(1059,TEXT("QuayRoute.png"));
 if(TownFrame>=1064&&FloorTestStep==0){
  if(!Route.Active||TownFrame>=2640){
   bool Good=AtMarket&&Route.Count==3&&Route.Errors==0&&Route.Paid==50&&Life.Cash==110&&Life.Hour==13;
   UE_LOG(LogTemp,Display,TEXT("CANAL DELIVERY %s stops=%d cost=%d cash=%d"),Good?TEXT("PASS"):TEXT("FAIL"),Route.Count,Route.Minutes(),Life.Cash);
   if(!Good){FPlatformMisc::RequestExit(false);return;}
   FloorTestStep=1;TownFrame=2700;
   Send(EKeys::One,false);Send(EKeys::Two,false);Send(EKeys::Three,false);
   Send(EKeys::Tab,false);Send(EKeys::LeftMouseButton,false);
   return;
  }
  const FKey Buttons[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Tab,EKeys::LeftMouseButton};
  if(TownFrame%4==1){for(auto K:Buttons)Send(K,false);}
  if(TownFrame%4==0&&Town->Path.IsEmpty()){
   int Next=-1;
   for(int I=0;I<3;I++)if(!Route.Done[I]&&(Next<0||Route.Dest[I]<Route.Dest[Next]))Next=I;
   if(Next>=0)Send(Buttons[MapShown?4:Town->Near()==Route.Dest[Next]?Next:3],true);
  }
 }

 if(!FloorTestStep)return;
 Tap(2704,EKeys::G);Tap(2710,EKeys::E);Shot(2716,TEXT("Warehouse.png"));
 Tap(2719,EKeys::One);
 Hold(2724,2776,EKeys::A);Hold(2778,2818,EKeys::W);
 Tap(2822,EKeys::F);Shot(2828,TEXT("InHand.png"));
 if(TownFrame==2831){
  if(Town->Carry&&FloorActive)FloorFlags|=1;
  Town->Here=Town->Dock((FloorTarget+1)%3);
 }
 Tap(2835,EKeys::F);
 if(TownFrame==2839&&FloorMistakes==1&&Town->Carry&&FloorDone==0)FloorFlags|=2;
 Tap(2841,EKeys::Q);
 if(TownFrame==2845){
  if(!FloorActive&&!Town->Carry&&Life.Cash==110&&Life.Hour==13&&Life.Story==1)FloorFlags|=4;
  UE_LOG(LogTemp,Display,TEXT("CANAL CANCEL %s flags=%d"),FloorFlags==7?TEXT("PASS"):TEXT("FAIL"),FloorFlags);
 }
 Tap(2851,EKeys::One);
 if(TownFrame>=2855&&TownFrame<6100&&FloorActive){
  if(FloorTestStep==1&&FloorDone==0&&Town->Carry&&FMath::Abs(Town->Here.X)<5&&FloorFlags==7){
    FloorFlags|=16;FScreenshotRequest::RequestScreenshot(TEXT("OnShift.png"),false,false);
   }
   if(TownFrame%5==0){
   auto TargetSpot=Town->Dock(Town->Carry?FloorTarget:-1);
   if((Town->Here-TargetSpot).Size()<2)Send(EKeys::F,true);
   else if(Town->Path.IsEmpty())Town->Path.Add(TargetSpot);
  }
  if(TownFrame%5==1)Send(EKeys::F,false);
 }
 if(TownFrame>=2860&&FloorTestStep==1&&!FloorActive){
  Send(EKeys::F,false);
  UE_LOG(LogTemp,Display,TEXT("CANAL WAREHOUSE %s cash=%d hour=%d"),Life.Cash==230&&Life.Hour==17&&Life.Story==2&&FloorGood==3?TEXT("PASS"):TEXT("FAIL"),Life.Cash,Life.Hour);
  FloorTestStep=2;TownFrame=4050;
 }
 Tap(4054,EKeys::Q);
 if(TownFrame==4059){
  if(Town->Room==-1&&Town->Near()==3)FloorFlags|=8;
  Town->Switch(false,Town->Door(5));
 }
 Tap(4063,EKeys::One);Shot(4071,TEXT("Sorting.png"));
 if(TownFrame>=4075&&FloorTestStep==2&&!FloorActive){
  Send(EKeys::F,false);
  UE_LOG(LogTemp,Display,TEXT("CANAL SORT %s cash=%d hour=%d"),Life.Cash==286&&Life.Hour==19&&FloorGood==5?TEXT("PASS"):TEXT("FAIL"),Life.Cash,Life.Hour);
  FloorTestStep=3;TownFrame=6200;
 }
 Tap(6204,EKeys::Q);
 if(TownFrame==6208)Town->Switch(false,Town->Door(2));
 Tap(6211,EKeys::E);Hold(6217,6285,EKeys::W);Shot(6288,TEXT("Noodles.png"));Tap(6292,EKeys::One);
 Tap(6297,EKeys::Q);
 if(TownFrame==6303){
  UE_LOG(LogTemp,Display,TEXT("CANAL DINNER %s cash=%d hour=%d"),FloorFlags==31&&Life.Cash==278&&Life.Hour==20&&Town->Room==-1&&Town->Near()==2?TEXT("PASS"):TEXT("FAIL"),Life.Cash,Life.Hour);
  Town->Switch(false,{-29,-349});Town->Range=960;Town->Yaw=42;Life.Hour=10;
 }
 Shot(6354,TEXT("Newcomer.png"));
 Tap(6361,EKeys::V);Shot(6381,TEXT("Tailor.png"));
 // Test-only close-ups of the traveler's face while the street camera is idle.
 if(TownFrame==6310){Town->Lens=-2;Town->LensRange=124;}
 Shot(6318,TEXT("HeroFace.png"));
 if(TownFrame==6322)Town->LensRange=76;
 Shot(6330,TEXT("HeroFaceTight.png"));
 if(TownFrame==6334)Town->Lens=-1;
 Hold(6387,6430,EKeys::C);Shot(6448,TEXT("Profile.png"));Tap(6451,EKeys::V);
 if(TownFrame>=6460)ServiceTest();
}

