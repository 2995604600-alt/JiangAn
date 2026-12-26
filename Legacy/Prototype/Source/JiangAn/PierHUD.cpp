#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace {
const TCHAR* PierPeople[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨"),TEXT("许师傅"),TEXT("老周"),TEXT("小满")};
const TCHAR* PierReason[]={TEXT("去对岸买渔线"),TEXT("去接旅社的客人"),TEXT("要去赶集买菜"),TEXT("去对岸交接班"),TEXT("得去取零件"),TEXT("去送最后一件快递")};
const TCHAR* CabinNames[]={TEXT("西舱"),TEXT("中舱"),TEXT("东舱")};
const TCHAR* DutyNames[]={TEXT("练习"),TEXT("跟班"),TEXT("承包")};
const TCHAR* UnloadCargo[]={TEXT("零件"),TEXT("新茶"),TEXT("鲜果")};
const TCHAR* UnloadWho[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨")};
const TCHAR* UnloadShop[]={TEXT("渡口"),TEXT("早点铺"),TEXT("果蔬摊")};
}

void ARiverHUD::PierHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 auto& J=Sailing;
 const FLinearColor Ink(.012f,.029f,.043f,.97f),Blue(.041f,.112f,.133f,.98f),Gold(1,.66f,.22f),Mint(.38f,.93f,.78f),White(1,.94f,.84f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor Color){DrawRect(Color,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Msg,float Size,FLinearColor Color){DrawText(Msg,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Over=[&](float X,float Y,float W,float H){return MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto Hit=[&](float X,float Y,float W,float H){return Click&&Over(X,Y,W,H);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Button=[&](int K,const FString& Caption){
  int X=622+K*210;
  bool Hot=Over(X,635,202,51);
  Box(X,635,202,51,Hot?Gold:Blue);Text(X+12,646,Caption,1.2f,Hot?Ink:White);
 };
 int Choice=-1;
 for(int K=0;K<3;K++)if(Key(K==0?EKeys::One:K==1?EKeys::Two:EKeys::Three)||Hit(622+K*210,635,202,51))Choice=K;
 bool F=Key(EKeys::F)||Key(EKeys::SpaceBar)||Hit(1023,86,237,48);
 bool T=Key(EKeys::T)||Hit(19,86,266,48);
 FVector2D Counter(-226,-153);
 auto Lane=[](int Index){return FVector2D((Index-1)*310+61,18);};
 if(Key(EKeys::Q)||Hit(1045,17,215,56)){
  if(!J.Active()){
   Unload.Defer();
   Town->Leave();Note=TEXT("回到南桥渡口。");Town->Step(0,{},false,Life.Hour,Life.Day%3==0,Life.BookStep==9);return;
  }
  J=FCrossing{};Town->ClearPier();Town->Path.Reset();Note=TEXT("航次已取消，不结算、不扣费。");
 }else if(Unload.Mode){
  bool AtDock=(Town->Here-ATownStage::UnloadDock()).Size()<62;
  bool AtBuyer=(Town->Here-ATownStage::UnloadBuyer()).Size()<96;
  bool Guide=T||Hit(622,635,202,51);
  bool Act=F||Hit(832,635,202,51);
  if(Key(EKeys::U)||Hit(19,148,330,48)){Unload.Defer();Town->Path.Reset();Note=TEXT("回程货留在船上，稍后按 U 再卸。");}
  else if(Guide){
   Town->Path.Reset();
   Town->Path.Add(Unload.Held>=0?ATownStage::UnloadHand():ATownStage::UnloadDock());
   Note=Unload.Held>=0?TEXT("正往买家那边走，到了按 F 交货。"):TEXT("正往中舱卸货点走，到了按 F 卸箱。");
  }else if(Act){
   if(Unload.Held<0){
    if(!AtDock)Note=TEXT("按 T 走到中舱卸货点，再按 F 卸箱。");
    else{Unload.Held=Unload.Moved;Town->Path.Reset();Cue(EStreetCue::Drop);Note=TEXT("已从船上卸下一箱。");}
   }else if(!AtBuyer)Note=TEXT("按 T 走到买家身边，再按 F 交货。");
   else{
    Unload.Moved++;Unload.Held=-1;Unload.Give=0;Town->Path.Reset();
    Cue(EStreetCue::Match);
    if(Unload.Moved>=2){
     int Paid=Unload.Net;
     if(Unload.Next())Note=FString::Printf(TEXT("这批 %d 元已结清。船上还有下一批，接着卸。"),Paid);
     else Note=FString::Printf(TEXT("两箱都签收了，货款 %d 元装船时已入账。"),Paid);
    }else Note=TEXT("买家签收了一箱，再去船上卸第二箱。");
   }
  }
  if(Choice>=0)Note=TEXT("先把回程货卸完，再接检票班。");
  Unload.Give=FMath::Min(1.f,Unload.Give+Dt/.6f);
 }else if(!J.Active()){
  if(Unload.Active&&(Key(EKeys::U)||Hit(19,148,330,48))){
   Unload.Mode=true;Unload.Held=-1;Unload.Give=1;Town->Path.Reset();
   Note=TEXT("去中舱卸货点按 F 卸箱，再送到买家手里。");
  }else if(Key(EKeys::G)||Key(EKeys::B)||Hit(555,17,468,56)){
   bool Preview=Key(EKeys::B)||Hit(555,17,159,56);
   Note=Preview?FString{}:FTeaShift::Cross(Life);
   if(Note.IsEmpty()){
    if(!Preview)Commit();
    Favor=FQuayFavor{};TeaPreview=Preview;Tea=FTeaShift{};J=FCrossing{};
    Town->CrossBank(true);Town->Step(0,{},false,Life.Hour,false,false);
    Note=Preview?TEXT("试做不花钱，只开放免费练习。"):TEXT("船已靠岸，返程票已含在船费中。");
    return;
   }
  }else if(Choice>=0){
   Note=J.Start(Life,Choice);
   if(Note.IsEmpty()){Town->ClearPier();Town->Path.Reset();Note=TEXT("按 T 走到旅客身边，对照船票和本班信息。");}
  }else if(Key(EKeys::R)||Hit(19,86,266,48)){
   Note=Life.VisitMarket(3,0);
   if(Note.IsEmpty()){Note=TEXT("听了一小时汽笛，体力 +16，心情 +12。");Commit();}
  }
 }else if(J.Stage==EPierWork::Inspect){
  if(T||Hit(17,148,1243,370)){
   Town->Path.Reset();
   Town->Path.Add({-226,Town->Here.Y});Town->Path.Add(Counter);
  }
  bool Near=(Town->Here-Counter).Size()<50;
  if(Near&&Town->Path.IsEmpty())Town->FaceWork(-90);
  if(Choice>=0){
   if(!Near||!Town->CheckingIn())Note=TEXT("请到左边接待处，等旅客站好。");
   else if(J.Inspect(Choice)){
    Town->Path.Reset();Town->FaceWork(-90);
    Note=TEXT("接好箱子，按座号挑选舱门。到门前按 F 放行。");Cue(EStreetCue::Match);
   }else{
    Note=TEXT("日期或班次没对上。再看一下本班与船票。");Cue(EStreetCue::Miss);
   }
  }
 }else if(J.Stage==EPierWork::Transfer){
  if(Hit(17,148,1243,370))Choice=MX<485?0:MX<795?1:2;
  if(Choice>=0){
   Town->Path.Reset();Town->Path.Add({Town->Here.X,18});Town->Path.Add(Lane(Choice));
  }
  int At=-1;
  for(int K=0;K<3;K++)if((Town->Here-Lane(K)).Size()<60)At=K;
  if(At>=0&&Town->Path.IsEmpty())Town->FaceWork(0);
  if(F){
   if(At<0)Note=TEXT("按 1、2、3 到舱门右侧，再按 F 放行。");
   else if(J.OpenGate(At)){
    Town->Path.Reset();Town->FaceWork(0);Note=TEXT("舱门已开，请等待旅客入座。");Cue(EStreetCue::Drop);
   }else{
    Note=TEXT("座号与舱门不符。按下方区间换一扇门。");Cue(EStreetCue::Miss);
   }
  }
 }else if(Town->OnDeck()){
  if(J.Aboard(Life)){
   Town->ShowMood(2.1f);
   if(J.Active())Note=TEXT("旅客已入座。按 T 回到接待处。");
   else{
    if(J.Mode){Note=FString::Printf(TEXT("三人已登船，一次做对 %d 单，净赚 %d 元。"),J.Exact,J.Net());Commit();Cue(EStreetCue::Paid);}
    else{Note=FString::Printf(TEXT("练习完成，一次做对 %d 单，不计时间和收入。"),J.Exact);Cue(EStreetCue::Match);}
   }
  }else{
   J=FCrossing{};Town->ClearPier();Note=TEXT("状态有变，本班取消，未扣任何费用。");
  }
 }
 Town->Carry=J.Stage==EPierWork::Transfer||(J.Stage==EPierWork::Boarding&&Town->WaitingForBag)||Unload.Held>=0;
 Town->FruitWeight(Town->Carry?.86f:0);
 FVector2D Axis(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
 if(J.Stage==EPierWork::Boarding)Axis=FVector2D::ZeroVector;
 Town->Step(Dt,Axis,Down(EKeys::LeftShift),Life.Hour,false,false);
 Town->AtPier(J,Dt);
 if(Unload.Active)Town->UnloadView(Unload.Type,Unload.Buyer,Unload.Moved,Unload.Held,Unload.Give,Dt);
 Box(19,17,517,56,Ink);Box(19,17,5,56,Gold);
 Text(35,29,FString::Printf(TEXT("南桥渡口   /   第 %d 天   %02d:00   ¥ %d"),Life.Day,Life.Hour,Life.Cash),1.34f,Gold);
 Box(1045,17,215,56,Ink);Text(1061,30,J.Active()?TEXT("[Q]  取消航次"):TEXT("[Q]  返回南桥"),1.23f,Mint);
 Box(19,547,1242,157,Ink);Box(19,547,5,157,Gold);
 Text(37,656,SaveFailed?TEXT("保存失败，请检查磁盘。"):Note,1.14f,White);
 if(Unload.Mode){
  Box(554,17,470,56,Ink);
  Text(571,29,FString::Printf(TEXT("回程货   /   %s   已签收 %d / 2"),UnloadCargo[Unload.Type],Unload.Moved),1.26f,Gold);
  Box(19,148,330,48,Ink);Text(35,158,TEXT("[U]   稍后再卸"),1.21f,Mint);
  Text(37,563,FString::Printf(TEXT("%s（%s）来收货   /   %s两箱   /   货款 %d 元装船时已结算"),UnloadWho[Unload.Type],UnloadShop[Unload.Type],UnloadCargo[Unload.Type],Unload.Net),1.2f,Gold);
  Text(37,605,Unload.Held>=0?TEXT("按 T 走到买家身边，按 F 交货。"):TEXT("按 T 走到中舱卸货点，按 F 从船上卸下一箱。"),1.22f,Mint);
  Button(0,Unload.Held>=0?TEXT("[T]  找买家"):TEXT("[T]  去卸货点"));
  Button(1,Unload.Held>=0?TEXT("[F]  交货"):TEXT("[F]  卸箱"));
  return;
 }
 if(!J.Active()){
  Box(19,86,266,48,Ink);Text(35,96,TEXT("[R]   听汽笛休息"),1.21f,Mint);
  Box(555,17,155,56,Blue);Text(567,30,TEXT("[B] 东岸试做"),1.18f,Mint);
  Box(714,17,309,56,Ink);Text(726,30,TEXT("[G] 东岸船票   6 元 / 1 小时"),1.17f,Gold);
  int Pay=Life.MarketOffer(3,1).Income,Cost=Life.Day%3==0?38:30;
  Text(37,563,Life.Story==18?TEXT("渡口已复航    /    三位旅客，两小时，最晚 20 点开工"):TEXT("复航准备中    /    完成旧渡口六章后解锁正式工作，练习不扣状态"),1.3f,Gold);
  Text(37,605,FString::Printf(TEXT("跟班底薪 %d 元，每单全对加 4 元。承包费 %d 元，本班收入 %d 元，每单全对加 14 元。"),Pay,Cost,Pay+14),1.18f,Mint);
  if(Unload.Active){
   Box(19,148,330,48,Blue);
   Text(35,158,FString::Printf(TEXT("[U]   卸回程货   %s %d / 2"),UnloadCargo[Unload.Type],Unload.Moved),1.18f,Mint);
   Text(37,206,FString::Printf(TEXT("回程货还在船上，%s在栈桥边等。"),UnloadWho[Unload.Type]),1.14f,Mint);
  }
  Button(0,TEXT("[1]  免费练习"));Button(1,TEXT("[2]  跟班"));Button(2,TEXT("[3]  承包"));return;
 }
 Box(554,17,470,56,Ink);
 Text(571,29,FString::Printf(TEXT("%s   /   第 %d 位    全对 %d    失误 %d"),DutyNames[J.Mode],J.Round+1,J.Exact,J.Errors),1.26f,Gold);
 Text(37,563,FString::Printf(TEXT("%s   /   %s。    船票   第 %d 天   %02d 班   %02d 座"),PierPeople[J.Rider(J.Round)],PierReason[J.Rider(J.Round)],J.Stage==EPierWork::Inspect?J.PrintedDay():J.Day,J.Stage==EPierWork::Inspect?J.PrintedTrip():J.Trip(),J.Ticket()),1.31f,Gold);
 if(J.Stage==EPierWork::Inspect){
  Box(19,86,266,48,Ink);Text(35,96,TEXT("[T]   去接待处"),1.21f,Mint);
  Text(37,605,FString::Printf(TEXT("本班   第 %d 天   %02d 班    /    核对日期和班次"),Life.Day,J.Trip()),1.27f,Mint);
  Button(0,TEXT("[1]  票面正确"));Button(1,TEXT("[2]  改日期"));Button(2,TEXT("[3]  改班次"));
 }else if(J.Stage==EPierWork::Transfer){
  Box(1023,86,237,48,Ink);Text(1040,96,TEXT("[F]   开门放行"),1.22f,Mint);
  Text(37,605,FString::Printf(TEXT("请把 %02d 座的箱子送到正确的舱门。"),J.Ticket()),1.28f,Mint);
  for(int K=0;K<3;K++)Button(K,FString::Printf(TEXT("[%d] %s  %02d–%02d"),K+1,CabinNames[K],K*20+1,K*20+20));
 }else Text(37,605,TEXT("旅客正在登船，入座后自动关闭舱门。"),1.24f,Mint);
}
