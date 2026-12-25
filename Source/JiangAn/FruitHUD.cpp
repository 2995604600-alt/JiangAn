#include "River.h"
#include "TownStage.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace {
const TCHAR* OrchardNames[]={TEXT("蜜橘"),TEXT("香梨"),TEXT("苹果")};
const TCHAR* Buyers[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨"),TEXT("许师傅"),TEXT("老周"),TEXT("小满")};
const TCHAR* Occasion[]={TEXT("带上船吃"),TEXT("给客房备些水果"),TEXT("给厨房添点鲜果"),TEXT("分给码头工友"),TEXT("收工带回家"),TEXT("路上当点心")};
FVector2D ProduceGoal(const FOrchard& Job)
{
 if(Job.Stage==EProduce::Pick)return FVector2D(FMath::Max(-350,-372+195*Job.Fruit()),22);
 if(Job.Stage==EProduce::Deliver)return {242,-159};
 return {296,23};
}
}

void ARiverHUD::FruitHUD(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 auto& J=FruitShift;
 const FLinearColor Ink(.013f,.03f,.024f,.97f),Green(.045f,.122f,.081f,.98f),Gold(1,.66f,.22f),Mint(.38f,.93f,.68f),White(1,.94f,.84f);
 auto Box=[&](float X,float Y,float W,float H,FLinearColor Color){DrawRect(Color,OX+X*S,OY+Y*S,W*S,H*S);};
 auto Text=[&](float X,float Y,const FString& Msg,float Size,FLinearColor Color){DrawText(Msg,Color,OX+X*S,OY+Y*S,GEngine->GetMediumFont(),Size*S);};
 auto Over=[&](float X,float Y,float W,float H){return MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
 auto Hit=[&](float X,float Y,float W,float H){return Click&&Over(X,Y,W,H);};
 auto Key=[&](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
 auto Down=[&](FKey K){return PlayerOwner->IsInputKeyDown(K);};
 auto Button=[&](int K,const FString& Caption){
  int X=636+K*203;
  bool Hot=Over(X,635,192,51);
  Box(X,635,192,51,Hot?Gold:Green);Text(X+13,646,Caption,1.17f,Hot?Ink:White);
 };
 int Choice=-1;
 for(int K=0;K<3;K++)if(Key(K==0?EKeys::One:K==1?EKeys::Two:EKeys::Three)||Hit(636+K*203,635,192,51))Choice=K;
 bool Action=Key(EKeys::F)||Key(EKeys::SpaceBar)||Choice==1;
 if(Key(EKeys::Q)||Hit(1045,17,215,56)){
  if(!J.Active()){
   Town->Leave();Note=TEXT("回到阿青的果蔬摊前。");Town->Step(0,{},false,Life.Hour,Life.Day%3==0,Life.BookStep==9);return;
  }
  J=FOrchard{};Town->Farewell();
  Note=TEXT("已撤销三单，进货款、体力和交情均未变化。");
 }else if(!J.Active()){
  if(Choice==0||Choice==1){
   Note=J.Begin(Life,Choice==1);
   if(Note.IsEmpty()){Town->Path.Reset();Note=TEXT("按 T 去货架，按大小选果。R 可以撤回最后一个。");}
  }else if(Choice==2){
   Note=Life.VisitMarket(1,0);
   if(Note.IsEmpty()){Note=TEXT("花 9 元买了蜜橘，饱腹 +32，心情 +10。");Commit();Town->ShowMood(2);Cue(EStreetCue::Match);}
  }
 }else{
  FVector2D Goal=ProduceGoal(J);
  bool Close=(Town->Here-Goal).Size()<49;
  if(Key(EKeys::T)||Hit(19,86,266,48)||Hit(18,140,1242,388)){
   Town->Path.Reset();Town->Path.Add(Goal);
  }
  if(Close&&Town->Path.IsEmpty())Town->FaceWork(J.Stage==EProduce::Deliver?90:0);
  if((Key(EKeys::R)||(Choice==0&&J.Stage==EProduce::Carry))&&J.Undo()){
   Town->Path.Reset();Note=TEXT("已取出最后一个。到原货架重新挑选。");
  }else if(!Close){
   if(Choice>=0||Key(EKeys::F))Note=TEXT("先走到标记旁。按 T 自动过去。");
  }else if(J.Stage==EProduce::Pick&&Choice>=0){
   if(Town->Giving)Note=TEXT("稍等，上一位客人正在出门。");
   else if(J.Pick(Choice)){
    Town->Path.Reset();Town->FaceWork(0);Town->ReachFruit();
    Note=J.Stage==EProduce::Carry?TEXT("装满了。按 T 到公平秤旁，按 F 放到右盘。"):TEXT("再挑几个，装满后去公平秤称重。");
    Cue(EStreetCue::Drop);
   }
  }else if(J.Stage==EProduce::Carry&&Action&&J.Place()){
   Town->Path.Reset();Town->FaceWork(0);Town->ReachFruit();
   Note=J.First?TEXT("一秤就准！待秤杆放平，按 F 封箱。"):TEXT("重量有偏差。用 1 换小、3 换大，调到正好。");
   Cue(J.First?EStreetCue::Match:EStreetCue::Miss);
  }else if(J.Stage==EProduce::Weigh){
   if(Choice==0||Choice==2){
    if(J.Resize(Choice-1)){
     Town->ReachFruit();Cue(EStreetCue::Drop);
     Note=J.Grams()==J.Target()?TEXT("正好！待秤杆放平，按 F 封箱。"):TEXT("继续调整，让两边一样重。");
    }else Note=J.Grams()==J.Target()?TEXT("已经称准了。按 F 封箱。"):TEXT("这种大小已换完，试试反方向。");
   }else if(Action){
    if(J.Grams()!=J.Target())Note=TEXT("还不能封箱，左右的重量要相等。");
    else if(FMath::Abs(Town->Tilt)>.6f)Note=TEXT("等秤杆停稳，再按 F。");
    else if(J.Seal()){Note=TEXT("按 T 到右侧顾客身边，再按 F 交货。");Cue(EStreetCue::Match);}
   }
  }else if(J.Stage==EProduce::Deliver&&Action){
   if(Town->Visitor!=J.Shopper()||Town->Departing||Town->Arrival<.999f)Note=TEXT("等客人站好再交货。");
   else if(J.Deliver(Life)){
    Town->SendBox();Town->ShowMood(2.f);
    if(J.Active()){Note=TEXT("交货成功。按 T 走向下一单的货架。");Cue(EStreetCue::Match);}
    else{
     Note=FString::Printf(TEXT("三单收入 %d 元，成本 %d 元，净赚 %d 元。%d 单一秤准。"),J.Revenue(),J.Fee,J.Net(),J.Accurate);
     Town->RememberBuyers(J);Commit();Cue(EStreetCue::Paid);
    }
   }
  }
 }
 if(J.Active()&&Town->Visitor<0)Town->Receive(J.Shopper());
 Town->Carry=J.Stage==EProduce::Carry||J.Stage==EProduce::Deliver;
 Town->FruitWeight(Town->Carry?J.Grams()*.001f:0);
 FVector2D Axis(int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)));
 Town->Step(Dt,Axis,Down(EKeys::LeftShift),Life.Hour,false,false);
 Town->DisplayProduce(J,Dt);
 Box(19,17,525,56,Ink);Box(19,17,5,56,Gold);
 Text(35,29,FString::Printf(TEXT("阿青果蔬行    /    第 %d 天   %02d:00   ¥ %d"),Life.Day,Life.Hour,Life.Cash),1.33f,Gold);
 Box(1045,17,215,56,Ink);Text(1061,30,J.Active()?TEXT("[Q]  取消整班"):TEXT("[Q]  返回南桥"),1.26f,Mint);
 Box(19,547,1242,157,Ink);Box(19,547,5,157,Gold);
 Text(37,656,SaveFailed?TEXT("保存失败，请检查磁盘。"):Note,1.16f,White);
 if(!J.Active()){
  int Cost=36+FOrchard::Loss(Life);
  Text(37,563,FString::Printf(TEXT("水果零售   /   三单两小时   ·   最晚 17 点开工   ·   本班进货 36 元，时段和天气损耗 %d 元"),Cost-36),1.29f,Gold);
  Text(37,606,FString::Printf(TEXT("帮工 58 元，每单一秤准加 4 元。自营每单收 28 元，一秤准加 12 元，扣成本后净赚 %d 至 %d 元。"),84-Cost,120-Cost),1.13f,Mint);
  Button(0,TEXT("[1]  帮工"));Button(1,FString::Printf(TEXT("[2]  自营  ¥ %d"),Cost));Button(2,TEXT("[3]  吃蜜橘  ¥ 9"));return;
 }
 Box(566,17,457,56,Ink);
 Text(585,29,FString::Printf(TEXT("%s   /   第 %d 单    一秤准 %d    成本 ¥ %d"),J.Retail?TEXT("自营"):TEXT("帮工"),J.Round+1,J.Accurate,J.Fee),1.25f,Gold);
 bool Pick=J.Stage==EProduce::Pick,Seal=J.Stage==EProduce::Weigh,Give=J.Stage==EProduce::Deliver;
 const TCHAR* Goal=Pick?OrchardNames[J.Fruit()]:Give?TEXT("交货处"):TEXT("公平秤");
 Box(19,86,266,48,Ink);Text(35,96,FString::Printf(TEXT("[T]   前往%s"),Goal),1.24f,Mint);
 FVector2D Point;
 if(PlayerOwner->ProjectWorldLocationToScreen(FVector(Give?-159:132,Give?348:Pick?-372+J.Fruit()*195:278,Give?214:Pick?177:241),Point)){
  float Left=(Point.X-OX)/S-56,Top=(Point.Y-OY)/S;
  Box(Left,Top,112,35,Gold);Text(Left+28,Top+5,Goal,1.15f,Ink);
 }
 Text(37,563,FString::Printf(TEXT("%s   /   %s，想要 %d 个%s，共 %d 克。"),Buyers[J.Shopper()],Occasion[J.Shopper()],J.Needed(),OrchardNames[J.Fruit()],J.Target()),1.32f,Gold);
 Text(37,607,FString::Printf(TEXT("已装 %d / %d 个    净重 %d 克    %s"),J.Count,J.Needed(),J.Grams(),Pick?TEXT("按 R 撤回"):Give?TEXT("送到客人手里"):Seal?TEXT("左盘砝码，右盘水果"):TEXT("到公平秤放上右盘")),1.24f,Mint);
 if(Pick){
  const TCHAR* Labels[]={TEXT("小"),TEXT("中"),TEXT("大")};
  for(int K=0;K<3;K++)Button(K,FString::Printf(TEXT("[%d]  %s果  %d 克"),K+1,Labels[K],(2+K)*J.Unit()));
 }else if(Seal){
  int Delta=J.Grams()-J.Target();
  Text(641,580,Delta?FString::Printf(TEXT("%s %d 克    /    每次换果差 %d 克"),Delta>0?TEXT("超重"):TEXT("还差"),FMath::Abs(Delta),J.Unit()):FMath::Abs(Town->Tilt)>.6f?TEXT("等待秤杆停稳"):TEXT("重量正好，可以封箱"),1.27f,Delta?Gold:Mint);
  Button(0,TEXT("[1]  换小"));Button(1,TEXT("[F]  封箱"));Button(2,TEXT("[3]  换大"));
 }else{
  if(!Give)Button(0,TEXT("[R]  撤回"));
  Button(1,Give?TEXT("[F]  交货"):TEXT("[F]  上秤"));
 }
}
