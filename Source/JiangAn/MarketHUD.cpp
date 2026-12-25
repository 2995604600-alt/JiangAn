#include "River.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARiverHUD::EnterMarket(bool Working)
{
 if(!MarketDay||!MarketNight){Note=TEXT("南桥街景未能载入");return;}
 if(Working){
  Note=Route.Begin(Life);
  if(!Note.IsEmpty())return;
 }
 StreetReturn=X;
 AtMarket=true;
 X=Target=Working?FMarketRoute::Start:FMarketRoute::Stops[0];
 Phase=0; Facing=1;
 Note=Working?TEXT("先点店名，走到门口再选对应的单。"):TEXT("沿街逛一逛，点店名就能走过去。");
}
void ARiverHUD::DrawMarket(float OX,float OY,float S,float MX,float MY,bool Click,float Dt)
{
 const TCHAR* Shops[]={TEXT("早点铺"),TEXT("果蔬摊"),TEXT("旧书店"),TEXT("渡口")};
 const TCHAR* Orders[]={Life.Hour<14?TEXT("吴姐的早点单"):TEXT("吴姐的预订单"),TEXT("兰姨的果蔬单"),TEXT("老周的旧书单"),Life.Story==18?TEXT("陈伯的船票单"):TEXT("陈伯的复航告示")};
 const float* Locations=FMarketRoute::Stops;
 const FLinearColor Ink(.009f,.025f,.03f,.95f),Gold(1,.62f,.2f),White(1,.95f,.81f),Mint(.32f,.85f,.67f),Dim(.39f,.48f,.48f);
 auto Box=[&](float A,float B,float W,float H,FLinearColor Col){DrawRect(Col,OX+A*S,OY+B*S,W*S,H*S);};
 auto Label=[&](float A,float B,const FString& T,float Size,FLinearColor Col){
  DrawText(T,Col,OX+A*S,OY+B*S,GEngine->GetMediumFont(),Size*S);
 };
 auto Hover=[&](float L,float Top,float W,float H){return MX>=L&&MX<L+W&&MY>=Top&&MY<Top+H;};
 auto Key=[&](FKey K){return Dt>0&&PlayerOwner->WasInputKeyJustPressed(K);};
 if(BookOpen){
  DrawStreet(OX,OY,S,Dt,false);
  DrawBooks(OX,OY,S,MX,MY,Click,true);
  return;
 }
 const bool BookHot=Hover(26,517,478,44);
 if(!Route.Active&&(Key(EKeys::F)||(Click&&BookHot))){
  Click=false;
  const float Dest=Locations[Life.BookPlace()];
  Target=Dest;
  if(FMath::Abs(X-Dest)<70){
   X=Target=Dest;Feedback.Empty();BookOpen=true;Route=FMarketRoute{};
   DrawStreet(OX,OY,S,Dt,false);
   DrawBooks(OX,OY,S,MX,MY,false,false);
   return;
  }
  Note=TEXT("到金色标记的店门前，按 F 交谈。");
 }
 const bool Back=Hover(1018,96,232,46);
 const bool Leave=(Click&&Back)||(Route.Active?Key(EKeys::Q):Key(EKeys::G)||Key(EKeys::Q));
 if(Click&&!Leave&&Hover(0,145,1280,421)){
  Target=FMath::Clamp(MX,36.f,1244.f);
  for(int I=0;I<4;++I)if(FMath::Abs(Locations[I]-MX)<=103){Target=Locations[I];break;}
  Click=false;
 }
 const int Axis=int(PlayerOwner->IsInputKeyDown(EKeys::D)||PlayerOwner->IsInputKeyDown(EKeys::Right))-int(PlayerOwner->IsInputKeyDown(EKeys::A)||PlayerOwner->IsInputKeyDown(EKeys::Left));
 if(Axis)Target=FMath::Clamp(X+Axis*222*Dt,36.f,1244.f);
 bool Moving=Walk(Leave?0.f:Dt);
 int Place=-1;
 for(int I=0;I<4;++I)if(FMath::Abs(X-Locations[I])<70&&Target==X)Place=I;
 int Pick=-1;
 if(Key(EKeys::One)||(!Route.Active&&Key(EKeys::E)))Pick=0;
 else if(Key(EKeys::Two))Pick=1;
 else if(Key(EKeys::Three)&&Route.Active)Pick=2;
 if(Click&&MY>=603&&MY<696){
  for(int I=0;I<(Route.Active?3:2);++I){
   if(Route.Active?Hover(424+I*278,603,265,93):Hover(424+I*414,603,400,93))Pick=I;
  }
 }
 if(!Leave&&Pick>=0){
  if(Place<0)Note=TEXT("先走到店门口，停下再选。");
  else if(Route.Active){
   if(Route.Done[Pick])Note=TEXT("这张单已经签收了。");
   else if(Route.Deliver(Place,Pick)){
    Note=FString::Printf(TEXT("%s已签收，交单用时 8 分钟。"),Shops[Place]);
    Cue(EStreetCue::Match);
   }else{
    Note=TEXT("送错店了！核对地址多花了 5 分钟。");Cue(EStreetCue::Miss);
   }
  }else{
   Route=FMarketRoute{};
   const FShift Job=Life.MarketOffer(Place,Pick);
   Note=Life.VisitMarket(Place,Pick);
   if(Note.IsEmpty()){
    Note=FString::Printf(TEXT("%s   %+d 元   心情 %+d"),Job.Label,Job.Income,Job.MoodChange);
    if(Job.Income>0)Cue(EStreetCue::Paid);
    Commit();
   }
  }
 }
 if(!Leave&&Route.Active){
  if(Route.Settle(Life)){
   Target=X;
   Note=Route.Count==3
    ?FString::Printf(TEXT("三单送达   共得 %d 元（含奖金 %d 元）"),Route.Paid,Route.Bonus())
    :FString::Printf(TEXT("时间到   送达 %d 单   共得 %d 元"),Route.Count,Route.Paid);
   Cue(Route.Count?EStreetCue::Paid:EStreetCue::Miss);Commit();
  }
 }
 DrawStreet(OX,OY,S,Dt,Moving);
 Box(1018,96,232,46,Back?Gold:Ink);
 Label(1036,105,Route.Active?TEXT("[Q]  放弃派单"):TEXT("[G]  返回江湾街"),1.3f,Back?Ink:White);
 Box(26,96,966,46,Ink);
 if(Route.Active){
  const int Left=FMarketRoute::Limit-Route.Minutes();
  Label(42,106,FString::Printf(TEXT("街头派单    %d / 3    剩 %d 分钟"),Route.Count,Left),1.24f,Left<30?Gold:Mint);
  Box(348,116,176,6,Dim); Box(348,116,176*Left/120.f,6,Left<30?Gold:Mint);
  Label(552,107,TEXT("走路计时    /    交单 8 分钟    /    错投加 5 分钟"),1.1f,White);
 }else if(Route.Paid>=0){
  if(Faces)DrawTexture(Faces,OX+28*S,OY+98*S,42*S,42*S,0,.5f,1.f/3,.5f);
  const TCHAR* Reply=Route.Count<3?TEXT("下回先看好哪头近，少走回头路。"):Route.Bonus()==18?TEXT("跑得真利索！下回我还找你。"):TEXT("三张回执都在，辛苦了！");
  Label(84,107,FString::Printf(TEXT("许师傅    %s"),Reply),1.16f,White);
  Label(566,107,FString::Printf(TEXT("用时 %d 分钟    错投 %d 次    交情 %d / 5"),Route.Minutes(),Route.Errors,Life.Bond[3]),1.17f,Mint);
 }else{
  const TCHAR* Ferry=Life.Hour<=20?TEXT("渡口已复航    /    检票招工中"):TEXT("渡口已复航    /    今日检票班次已满");
  Label(42,106,Life.Story==18?Ferry:TEXT("旧渡口停航中    /    帮街坊完成六章委托可复航"),1.22f,Gold);
  Label(614,107,Life.Hour<=18?TEXT("回劳务市场按 2 接跑腿单"):TEXT("劳务市场明早 7 点开始派单"),1.14f,Mint);
 }
 for(int I=0;I<4;++I){
  float L=Locations[I]-66;
  bool Needed=false;
  for(int J=0;J<3;++J)if(Route.Active&&!Route.Done[J]&&Route.Dest[J]==I)Needed=true;
  bool Selected=Place==I||Hover(L,163,132,43);
  Box(L,163,132,43,Selected?Gold:Ink);
  Label(L+(I==3?43:31),171,Shops[I],1.33f,Selected?Ink:White);
  if(Needed){
   float Pulse=FMath::Sin(4*Ambient)*2;
   Box(L,206,132,4,Mint);
   for(int K=0;K<10;K++)Box(Locations[I]-10+K,215+K+Pulse,20-K*2,1.5f,Mint);
  }
 }
 if(!Route.Active){
  const int Here=Life.BookPlace();
  const TCHAR* Contacts[]={TEXT("方嫂"),TEXT("阿青"),TEXT("沈师傅")};
  const TCHAR* Next=Life.BookStep==9?TEXT("荐书与合购"):Life.BookStep%3==2?TEXT("交差"):Life.BookStep%3==1?TEXT("帮忙"):TEXT("接委托");
  Box(26,517,478,44,BookHot?Gold:Ink);Box(26,517,4,44,Gold);
  Label(41,527,FString::Printf(TEXT("[F]  流动书车   /   %s · %s    %s"),Shops[Here],Contacts[Here],Next),1.16f,BookHot?Ink:Gold);
  Box(Locations[Here]-46,206,92,4,Gold);
 }
 Box(0,572,1280,148,Ink);
 Label(28,588,Route.Active?TEXT("南桥派单   /   按单号交给对应店家"):Place<0?TEXT("南桥集市    /    沿街探索"):FString::Printf(TEXT("南桥集市    /    %s"),Shops[Place]),1.18f,Gold);
 Label(28,632,Note,1.03f,White);
 Label(28,673,SaveFailed?TEXT("保存失败，请检查磁盘空间"):Route.Active?TEXT("全送达奖 10 元，105 分内无错投奖 18 元"):TEXT("A / D 步行    1 / 2 行动    M 音效"),1.f,SaveFailed?Gold:Mint);
 if(Route.Active){
  Label(426,575,TEXT("先点带绿色标记的店名，到店后选单。超时每张已送达的单结算 9 元。"),1.04f,White);
  for(int I=0;I<3;++I){
   const float L=424+278*I;
   const bool Done=Route.Done[I];
   Box(L,603,265,93,Hover(L,603,265,93)&&!Done?FLinearColor(.06f,.16f,.15f):FLinearColor(.037f,.083f,.088f));
   Box(L,603,4,93,Done?Dim:Mint);
   Label(L+16,615,FString::Printf(TEXT("[%d]  %s"),I+1,Orders[Route.Dest[I]]),1.19f,Done?Dim:White);
   Label(L+16,655,Done?TEXT("已签收"):FString::Printf(TEXT("送到   %s"),Shops[Route.Dest[I]]),1.09f,Done?Dim:Mint);
  }
 }else if(Place>=0){
  const TCHAR* Hints[]={TEXT("兰姨的熟客买早点能省 2 元。"),TEXT("傍晚先收货筐，水果能卖到晚上九点。"),TEXT("坐到窗边翻两页书，免费歇一会儿。"),TEXT("和陈伯交情达到 2，检票每班加 8 元。")};
  Label(425,575,Hints[Place],1.04f,Mint);
  for(int I=0;I<2;++I){
   auto Job=Life.MarketOffer(Place,I);
   float L=424+414*I;
   bool Locked=Place==3&&I==1&&Life.Story<18;
   bool Closed=Life.Hour+Job.CostHours>Job.Close;
   Box(L,603,400,93,Hover(L,603,400,93)?FLinearColor(.06f,.16f,.15f):FLinearColor(.037f,.083f,.088f));
   Box(L,603,4,93,Locked||Closed?Dim:Gold);
   Label(L+16,615,FString::Printf(TEXT("[%d]  %s    %+d 元   /   %d 小时"),I+1,Job.Label,Job.Income,Job.CostHours),1.15f,White);
   Label(L+16,655,Locked?TEXT("复航后开放"):Closed?TEXT("今天已收摊"):FString::Printf(TEXT("体力 %+d    饱腹 %+d    心情 %+d"),Job.Stamina,Job.Satiety,Job.MoodChange),1.06f,Locked||Closed?Gold:Mint);
  }
 }else Label(484,620,TEXT("点击店名，走到店前查看行动"),1.39f,White);
 if(Leave){
  if(Route.Paid<0)Note=Route.Active?TEXT("已放弃派单，未扣时间与体力。"):TEXT("回到了江湾街。");
  Route=FMarketRoute{};AtMarket=false;X=Target=StreetReturn;Phase=0;
 }
}

