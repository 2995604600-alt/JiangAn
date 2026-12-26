#include "River.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ARiverHUD::BookInput(int Button)
{
 if(Button<0){
  if(Cart.Active)Note=TEXT("已收起书车，今天还能重新出车。");
  Cart=FBookCart{};BookOpen=false;Feedback.Empty();return;
 }
 if(Cart.Active){
  FString Right;
  for(int I=0;I<3;++I)if(Cart.Options[Cart.Round][I]==Cart.Visitors[Cart.Round])Right=Cart.Title(I);
  bool Ok=Cart.Serve(Life,Button);
  Feedback=Ok?TEXT("上一本选对了！读者高兴地收下了书。"):FString::Printf(TEXT("上位读者想找的是《%s》。"),*Right);
  Cue(Ok?EStreetCue::Match:EStreetCue::Miss);
  if(!Cart.Active){
   Note=FString::Printf(TEXT("荐对 %d 本   共得 %d 元"),Cart.Matches,Cart.Wage());
   Feedback=FString::Printf(TEXT("已收摊    猜中 %d / 3    到手 %d 元    %d 位读者交情提升（上限 5）"),Cart.Matches,Cart.Wage(),Cart.Matches);
   Commit();Cue(EStreetCue::Paid);
  }
  return;
 }
 if(Life.BookStep==9){
  if(Button==0){
   Feedback=Cart.Begin(Life);
   return;
  }
  const int N=Button==1?3:8;
  Feedback=Life.GroupBuy(N);
  if(Feedback.IsEmpty()){
   Feedback=FString::Printf(TEXT("已领 %d 件   花费 %d 元   库存 %d / 30   明天可再合购"),N,Life.GroupPrice(N),Life.Stock);
   Note=TEXT("合购已入账，回江湾街按 B 查看。");Cue(EStreetCue::Drop);Commit();
  }
  return;
 }
 const int Place=Life.BookPlace(),Step=Life.BookStep%3;
 const int Before=Life.Cash;
 Feedback=Life.BookQuest(Place,Button);
 if(!Feedback.IsEmpty())return;
 Commit();
 Cue(Step==1&&Button==0?EStreetCue::Paid:EStreetCue::Match);
 if(Step==0)Feedback=TEXT("已接下。按 Q 可以先离开，进度会保留。");
 if(Step==1)Feedback=FString::Printf(TEXT("已办妥    现金 %+d 元    按 1 交差"),Life.Cash-Before);
 if(Step==2){
  if(Life.BookStep==9){
   Feedback=TEXT("书车修好了！手艺 +1（上限 5），每天可出车一次。");
   Note=TEXT("三位街坊一起修好了流动书车。");
  }else{
   BookOpen=false;
   Note=Place==0?TEXT("拿到车架，去果蔬摊找阿青。"):TEXT("木箱有了，去旧书店找沈师傅。");
   Target=FMarketRoute::Stops[Place+1];Feedback.Empty();
  }
 }
}

void ARiverHUD::DrawBooks(float OX,float OY,float S,float MX,float MY,bool Click,bool Ready)
{
 const FLinearColor Paper(1,.941f,.785f),Gold(1,.63f,.202f),Mint(.34f,.85f,.68f),Ink(.011f,.03f,.036f,.99f),Quiet(.54f,.65f,.61f);
 auto Box=[&](float L,float T,float W,float H,FLinearColor Col){DrawRect(Col,OX+L*S,OY+T*S,W*S,H*S);};
 auto Text=[&](float L,float T,const FString& Line,float Size,FLinearColor Col){
  DrawText(Line,Col,OX+L*S,OY+T*S,GEngine->GetMediumFont(),Size*S);
 };
 auto Hot=[&](float L,float Top,float W,float H){return Ready&&MX>=L&&MX<L+W&&MY>=Top&&MY<Top+H;};
 auto Key=[&](FKey K){return Ready&&PlayerOwner->WasInputKeyJustPressed(K);};
 int Choice=-2;
 if(Key(EKeys::Q)||(Click&&Hot(1012,158,124,43)))Choice=-1;
 Box(0,0,1280,720,FLinearColor(.001f,.009f,.011f,.66f));
 Box(118,132,1044,458,Ink);
 Box(118,132,1044,4,Gold);
 bool Close=Hot(1012,158,124,43);
 Box(1012,158,124,43,Close?Gold:FLinearColor(.034f,.085f,.093f));
 Text(1026,167,Cart.Active?TEXT("[Q] 放弃"):TEXT("[Q] 离开"),1.14f,Close?Ink:Paper);
 auto Tile=[&](int Id,float L,float W,const FString& Title,const FString& Hint,bool Enabled=true){
  bool Hover=Hot(L,467,W,92);
  FKey K=Id==0?EKeys::One:Id==1?EKeys::Two:EKeys::Three;
  if(Choice==-2&&(Key(K)||(Click&&Hover)))Choice=Id;
  Box(L,467,W,92,Hover?FLinearColor(.09f,.195f,.194f):FLinearColor(.037f,.081f,.086f));
  Box(L,467,4,92,Enabled?(Id?Mint:Gold):Quiet);
  Text(L+16,477,FString::Printf(TEXT("[%d]  %s"),Id+1,*Title),1.29f,Enabled?Paper:Quiet);
  Text(L+18,518,Hint,1.06f,Enabled?(Id?Mint:Gold):Quiet);
 };
 const bool Opened=Life.BookStep==9;
 int Who=Cart.Active?Cart.Patron():Opened?3:Life.BookPlace();
 Box(148,160,284,284,FLinearColor(.40f,.29f,.13f));
 if(Cart.Active&&Faces)DrawTexture(Faces,OX+151*S,OY+163*S,278*S,278*S,(Who%3)/3.f,(Who/3)*.5f,1.f/3,.5f);
 else if(BookArt)DrawTexture(BookArt,OX+151*S,OY+163*S,278*S,278*S,(Who%2)*.5f+.005f,(Who/2)*.5f+.005f,.49f,.49f);
 else if(MarketDay){
  const float Centers[]={234,681,1040,1415};
  const float Widths[]={246,250,245,426};
  float W=Widths[Who];
  DrawTexture(MarketDay,OX+151*S,OY+163*S,278*S,278*S,(Centers[Who]-W*.5f)/1672,(Who==3?240.f:485.f-W*.5f)/941,W/1672,W/941);
  if(Opened)DrawCart(OX+166*S,OY+226*S,.985f*S);
 }
 for(int I=0;I<3;I++){
  bool Lit=Cart.Active?I<=Cart.Round:Opened||I<=Who;
  Box(464+I*38,164,31,4,Lit?Gold:FLinearColor(.112f,.18f,.18f));
 }
 const FString& Detail=Feedback;
 if(Cart.Active){
  const TCHAR* Readers[]={TEXT("陈伯"),TEXT("吴姐"),TEXT("兰姨"),TEXT("许师傅"),TEXT("老周"),TEXT("小满")};
  Text(464,184,FString::Printf(TEXT("书车开张    /    第 %d 位读者"),Cart.Round+1),1.21f,Mint);
  Text(464,229,Readers[Who],1.9f,Gold);
  Text(464,288,Cart.Request(),1.37f,Paper);
  Text(464,339,TEXT("选一本合适的书。接待完三位读者才结算。"),1.15f,Quiet);
  Text(464,385,Detail.IsEmpty()?TEXT("底薪 24 元，每荐对一本加 12 元和 1 点交情。"):Detail,1.13f,Mint);
  for(int I=0;I<3;++I)Tile(I,148+332*I,320,Cart.Title(I),TEXT("把这本书递给读者"));
 }else if(Opened){
  Text(464,184,TEXT("南桥集市    /    沈师傅的旧书店"),1.21f,Mint);
  Text(464,226,TEXT("流动书车"),1.92f,Gold);
  Text(464,283,TEXT("“车铃一响，河这边也有小图书馆了。”"),1.35f,Paper);
  Text(464,332,FString::Printf(TEXT("亲自帮忙 %d 次    合购每天限一批    配件库存 %d / 30"),Life.Helpers(),Life.Stall?Life.Stock:0),1.16f,Quiet);
  Text(464,386,Detail.IsEmpty()?TEXT("荐书底薪 24 元，每本荐对加 12 元。修车摊开张后可合购。"):Detail,1.10f,Mint);
  FString Reason=Life.CanRead();
  Tile(0,148,320,TEXT("出车荐书"),Reason.IsEmpty()?TEXT("2 小时    体力 -10    饱腹 -8"):Life.BookDay==Life.Day?TEXT("今天已收摊"):TEXT("查看出车条件"),Reason.IsEmpty());
  for(int I=1;I<3;I++){
   const int N=I==1?3:8;
   int Cost=Life.GroupPrice(N);
   bool Valid=Life.Stall&&Life.GroupDay!=Life.Day&&Life.Stock+N<=30&&Life.Cash>=Cost;
   FString Status=!Life.Stall?TEXT("修车摊开张后开放"):Life.GroupDay==Life.Day?TEXT("今天已领货"):Life.Stock+N>30?TEXT("仓库空间不足"):Life.Cash<Cost?TEXT("现金不够"):FString::Printf(TEXT("比账本进货省 %d 元"),N*10-Cost);
   Tile(I,148+332*I,320,FString::Printf(TEXT("合购 %d 件   ¥%d"),N,Cost),Status,Valid);
  }
 }else{
  const TCHAR* Names[]={TEXT("方嫂"),TEXT("阿青"),TEXT("沈师傅")};
  const TCHAR* Titles[]={TEXT("后院的车架"),TEXT("橘子箱的新用处"),TEXT("一本书的路程")};
  const TCHAR* First[]={TEXT("“旧三轮还在后院。帮我看会儿灶，我去把它推来。”"),TEXT("“卸完这车蜜橘，木箱正好能给你做两层书架。”"),TEXT("“以前我挨巷送书。咱们把书理好，再跑一趟吧。”")};
  const TCHAR* Done[]={TEXT("“车铃还能响呢！去问问阿青，有没有空木箱。”"),TEXT("“钉子都拔干净了。快去找沈师傅把书摆上吧。”"),TEXT("“把车把扶正，再试试铃。你也算出师啦！”")};
  int Step=Life.BookStep%3;
  auto Job=Life.MarketOffer(Who,1);
  Text(464,183,FString::Printf(TEXT("流动书车    /    %02d    %s"),Who+1,Titles[Who]),1.22f,Mint);
  Text(464,227,Names[Who],1.93f,Gold);
  Text(464,286,Step==2?Done[Who]:First[Who],1.21f,Paper);
  Text(464,335,Step==2?TEXT("交差恢复 5 心情。三章办完还可获得 1 点修车手艺。"):TEXT("每亲自帮忙一次，书车开张后合购 8 件配件少花 4 元。"),1.15f,Quiet);
  Text(464,388,Detail.IsEmpty()?FString::Printf(TEXT("现金 %d 元    %02d:00    已亲自帮忙 %d 次"),Life.Cash,Life.Hour,Life.Helpers()):Detail,1.12f,Mint);
  if(Step==1){
   Tile(0,148,485,FString::Printf(TEXT("%s    +%d 元"),Job.Label,Job.Income),FString::Printf(TEXT("2 小时    体力 %d    饱腹 %d    最晚 %d 点开始"),Job.Stamina,Job.Satiety,Job.Close-2),Life.Hour+2<=Job.Close);
   Tile(1,646,486,TEXT("请人代班    -16 元"),TEXT("不占时间和体力，本章不增加合购优惠"),Life.Cash>=16);
  }else if(Step==0)Tile(0,148,984,TEXT("接下委托"),TEXT("下一步可以选择亲自帮忙或请人代班，委托不限天数。"));
  else Tile(0,148,984,Who==2?TEXT("挂上车铃，让书车开张"):TEXT("交差，步行去下一家"),Who==2?TEXT("解锁每日荐书和修车摊配件合购"):Who==0?TEXT("下一站    果蔬摊  ·  阿青"):TEXT("下一站    旧书店  ·  沈师傅"));
 }
 if(Choice!=-2)BookInput(Choice);
}

// The book cart lives in screen-space like the walking characters.
// Coordinates are local to the frame so the wheels stay planted when the awning sways.
void ARiverHUD::DrawCart(float SX,float SY,float Zoom)
{
 const FLinearColor Coal(.014f,.013f,.015f),Steel(.39f,.45f,.415f),Teal(.01f,.176f,.178f),Edge(.08f,.43f,.39f),Wood(.22f,.085f,.025f),Honey(.74f,.37f,.07f),Cloth(.98f,.77f,.42f);
 auto Bar=[&](float A,float B,float C,float D,float Thick,FLinearColor Color){
  DrawLine(SX+A*Zoom,SY+B*Zoom,SX+C*Zoom,SY+D*Zoom,Color,Zoom*Thick);
 };
 auto Rect=[&](float A,float B,float C,float D,FLinearColor Color){
  DrawRect(Color,SX+A*Zoom,SY+B*Zoom,C*Zoom,D*Zoom);
 };
 auto Ring=[&](float CX,float CY,float Radius,float W,FLinearColor Color){
  for(int I=0;I<32;++I){
   float T=I*PI/16.f;
   Bar(CX+Radius*FMath::Cos(T),CY+Radius*FMath::Sin(T),CX+Radius*FMath::Cos(T+.201f),CY+Radius*FMath::Sin(T+.201f),W,Color);
  }
 };
 for(int I=0;I<7;++I)Rect(8+I*9,174-I,221-18*I,2+I*2,FLinearColor(.006f,.007f,.008f,.09f));
 for(float CX:{66.f,211.f}){
  for(int I=0;I<9;++I){
   float A=27*FMath::Sin(I*PI/9.f),B=27*FMath::Cos(I*PI/9.f);
   Bar(CX-A,144-B,CX+A,144+B,1,Steel);
  }
  Ring(CX,144,28,6,Coal);Ring(CX,144,25,1.6f,Cloth);
  Ring(CX,144,3,5,Steel);
  Rect(CX-2,142,4,4,Honey);
 }
 Bar(66,144,124,98,5,Teal);Bar(66,144,146,144,5,Teal);
 Bar(124,98,146,144,6,Teal);Bar(146,144,196,101,6,Teal);
 Bar(125,104,192,89,6,Teal);Bar(126,102,192,87,1.5f,Edge);
 Bar(188,77,211,144,6,Teal);Bar(185,73,191,88,4,Steel);
 Bar(175,70,198,70,5,Coal);Bar(186,70,186,76,3,Steel);
 Bar(123,101,119,85,4,Steel);Bar(107,84,134,82,8,Coal);
 Bar(106,81,132,79,2,Wood);Ring(146,144,11,3,Steel);
 Bar(141,131,151,157,2,Coal);Rect(146,156,14,4,Coal);
 Bar(66,149,146,154,1.8f,Coal);Bar(66,139,146,133,1.8f,Coal);
 Rect(8,35,105,91,Coal);Rect(11,38,99,87,Wood);
 Rect(9,20,5,102,Wood);Rect(106,20,5,102,Wood);
 if(BookArt){
  // Reuse the painted bookshelf inset from the cart portrait in the street view.
  DrawTexture(BookArt,SX+10*Zoom,SY+34*Zoom,102*Zoom,90*Zoom,852.f/1254,795.f/1254,317.f/1254,245.f/1254);
 }else{
 const FLinearColor Spines[]={Cloth,Teal,FLinearColor(.49f,.046f,.02f),Honey,FLinearColor(.06f,.125f,.27f),Edge};
 for(int Row=0;Row<2;++Row){
  float Y=72+Row*31;
  for(int I=0;I<16;I++){
   float H=16+(I*7+Row*3)%11,L=15+I*5.6f;
   Rect(L,Y-H,5,H,Spines[(I+Row*5)%6]);
   Rect(L+.5f,Y-H+2,4,2,Cloth);
  }
  Rect(12,Y,97,4,Honey);Rect(12,Y+3,97,3,Wood);
 }
 Rect(7,109,107,16,Teal);Rect(7,109,107,2,Edge);Rect(5,125,112,4,Coal);
 Rect(14,113,5,6,Cloth);Rect(102,113,5,6,Cloth);
 }
 Rect(5,15,111,21,Wood);
 for(int I=0;I<10;I++){
  float End=37+1.8f*FMath::Sin(Ambient*2.f+I*.41f);
  FLinearColor Tint=I%2?Cloth:Honey;
  Rect(4+I*11,13,11,End-13,Tint);
  Rect(5+I*11,End,9,2.5f,Tint);
 }
 Rect(4,12,110,3,Wood);Rect(4,16,110,2,FLinearColor(1,.81f,.5f,.52f));
 Rect(7,30,106,5,FLinearColor(.15f,.04f,.01f,.30f));
 Rect(11,37,101,8,FLinearColor(.06f,.02f,.004f,.30f));
 if(Life.Hour>=19){
  float Glow=.15f+.02f*FMath::Sin(3*Ambient);
  Rect(12,39,98,62,FLinearColor(.9f,.39f,.04f,Glow));
  Rect(16,39,88,2,Cloth);
 }
}
