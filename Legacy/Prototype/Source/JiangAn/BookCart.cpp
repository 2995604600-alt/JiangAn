#include "BookCart.h"
#include "Misc/FileHelper.h"

FString FLife::BookQuest(int Place,int Action)
{
 if(BookStep>=9||Place!=BookPlace())return TEXT("先找到这章的委托人");
 const int Step=BookStep%3;
 if(Action!=0&&!(Step==1&&Action==1))return TEXT("这项选择还不能用");
 if(Step==1){
  if(Action==0)return VisitMarket(Place,1);
  if(Cash<16)return TEXT("代班要 16 元，钱不够可以自己帮忙");
  Cash-=16;
 }
 if(Step==2){
  Mood=FMath::Min(100,Mood+5);
  if(Place==2)Skill=FMath::Min(5,Skill+1);
 }
 ++BookStep;
 return {};
}
FString FLife::GroupBuy(int N)
{
 if(!Stall)return TEXT("先在江湾街修车铺开摊，再来合购配件。");
 if(BookStep!=9||!(N==3||N==8))return TEXT("书车修好才能合购");
 if(GroupDay==Day)return TEXT("今天的配件已领走，明天再来吧。");
 if(Stock+N>30)return TEXT("仓库只能放 30 件，先消耗一些配件。");
 const int Cost=GroupPrice(N);
 if(Cash<Cost)return TEXT("现金不够，试试先经营书车。");
 Cash-=Cost;Profit-=Cost;PartsPaid+=Cost;
 Stock+=N;GroupDay=Day;
 Record(6,-1,N,-Cost);
 return {};
}
FString FLife::CanRead() const
{
 if(BookStep!=9)return TEXT("先帮三位街坊修好书车。");
 if(BookDay==Day)return TEXT("今天已经出过车，明天再来。");
 if(Hour>20)return TEXT("最晚 20 点出车，明早再来。");
 if(Energy<10||Food<8)return TEXT("出车需要 10 体力、8 饱腹。");
 if(Mood<10)return TEXT("心情太低，先坐下来读本书吧。");
 return {};
}
const TCHAR* FLife::ReaderReply(int P) const
{
 if(!BookDay||Day-BookDay>1||P<0||P>=6||!(Recommended&(1<<P)))return nullptr;
 const TCHAR* Replies[]={
  TEXT("昨天那本书，我在船头一口气读完了。"),
  TEXT("你挑的书，房客看完了都来找我借。"),
  TEXT("那本书真好，我给它包了层牛皮纸。"),
  TEXT("你送来的书，工友们都排着队借呢。"),
  TEXT("给我挑的书？正摊在工具箱上呢。"),
  TEXT("昨晚刚翻两页，就舍不得合上了。")
 };
 if(Day==BookDay&&P==0)return TEXT("那本书我带上船了，正好等潮时看。");
 if(Day==BookDay&&P==5)return TEXT("收工就翻你选的书，等不及啦！");
 return Replies[P];
}

namespace {
struct FReaderWish {const TCHAR* Clue;const TCHAR* Book;};
// Each row of six follows the street portrait order.
const FReaderWish Wishes[]={
 {TEXT("我想认认清早落在船头的白鸟。"),TEXT("江滩鸟谱")},
 {TEXT("床单总洗得发硬，想学点洗护窍门。"),TEXT("布草洗护手册")},
 {TEXT("想做碗凉面，把那勺红油熬香。"),TEXT("川味小吃")},
 {TEXT("名册密密麻麻的，怎么排班才省心？"),TEXT("工班排表入门")},
 {TEXT("车铺那台老收音机，光响不出声。"),TEXT("收音机检修")},
 {TEXT("巷子改了名，送件总找不到门。"),TEXT("江湾新街图")},
 {TEXT("想知道爷爷那辈，哪儿能乘船过江。"),TEXT("老城渡口志")},
 {TEXT("旅社窗台背阴，养什么才开花？"),TEXT("窗边花草")},
 {TEXT("面馆墙上想挂幅我自己写的字。"),TEXT("毛笔楷书帖")},
 {TEXT("等工的时候，想给大伙讲几个笑话。"),TEXT("民间笑谈")},
 {TEXT("孙女爱看星星，我也想认几个星座。"),TEXT("四季星空图")},
 {TEXT("想把雨后街灯拍下来，快门怎么调？"),TEXT("夜景摄影课")}
};
}
const TCHAR* FBookCart::Request() const {return Wishes[Visitors[Round]].Clue;}
const TCHAR* FBookCart::Title(int Card) const {return Wishes[Options[Round][Card]].Book;}
FString FBookCart::Begin(const FLife& Life)
{
 if(Active)return TEXT("书车已经开张。");
 FString Error=Life.CanRead();
 if(!Error.IsEmpty())return Error;
 *this=FBookCart{};
 FRandomStream Stream(4321+Life.Day*97);
 int Pool[]={0,1,2,3,4,5};
 for(int I=0;I<3;I++){
  Swap(Pool[I],Pool[Stream.RandRange(I,5)]);
  Visitors[I]=Pool[I]+6*Stream.RandRange(0,1);
  Options[I][0]=Visitors[I];
  for(int J=1;J<3;J++){
   int K;
   do K=Stream.RandRange(0,11);
   while(K==Visitors[I]||(J>1&&K==Options[I][1]));
   Options[I][J]=K;
  }
  Swap(Options[I][0],Options[I][Stream.RandRange(0,2)]);
 }
 Active=true;
 return {};
}
bool FBookCart::Serve(FLife& Life,int Choice)
{
 if(!Active||Choice<0||Choice>2||!Life.CanRead().IsEmpty())return false;
 const int P=Patron();
 const bool Correct=Options[Round][Choice]==Visitors[Round];
 if(Correct){Matches++;Mask|=1<<P;}
 ++Round;
 if(Round==3){
  // A cancelled session must leave all three readers and the daily allowance untouched.
  Active=false;
  Life.BookDay=Life.Day;Life.Recommended=Mask;
  Life.Hour+=2;Life.Food-=8;Life.Energy-=10;Life.Cash+=Wage();
  for(int I=0;I<6;I++)if(Mask&(1<<I))Life.Bond[I]=FMath::Min(5,Life.Bond[I]+1);
 }
 return Correct;
}

bool FBookCart::Test()
{
 FLife L; FBookCart C;
 if(C.Begin(L).IsEmpty()||L.GroupBuy(3).IsEmpty()||L.BookQuest(2,0).IsEmpty())return false;
 const FString Path=FPaths::ProjectSavedDir()/TEXT("RecoveryTests")/FGuid::NewGuid().ToString();
 if(!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true))return false;
 for(int Bits=0;Bits<8;++Bits){
  FLife Player;Player.Cash=800;
  for(int I=0;I<3;++I){
   if(!Player.BookQuest(I,0).IsEmpty()||!Player.BookQuest(I,(Bits&(1<<I))?0:1).IsEmpty()||
      !Player.Save(Path)||!Player.Load(Path)||!Player.BookQuest(I,0).IsEmpty())return false;
  }
  if(Player.Skill!=1||Player.BookStep!=9||Player.BookHelp!=Bits||Player.GroupBuy(8).IsEmpty())return false;
  Player.Stall=1;Player.Skill=5;
  if(!Player.Manage(0).IsEmpty()||!Player.GroupBuy(8).IsEmpty()||Player.GroupBuy(3).IsEmpty())return false;
  int Expected=60+Player.GroupPrice(8);
  if(Player.Stock!=20||Player.Profit!=-Expected||Player.SupplyCost()!=Expected||Player.Turnover()!=0)return false;
  if(!Player.Save(Path)||!L.Load(Path)||L.GroupDay!=1||L.PartsPaid!=Expected||L.BookHelp!=Bits)return false;
  FLife Trading=L;
  int Income=Trading.Offer(4,0).Income;
  if(!Trading.Repair(0,0).IsEmpty()||Trading.Turnover()!=Income||Trading.Profit!=Income-Expected)return false;
  L.Day++;
  if(!L.GroupBuy(3).IsEmpty()||L.PartsPaid!=Expected+27||L.Stock!=23)return false;
  L.Day++;if(L.GroupBuy(8).IsEmpty()||L.GroupDay==L.Day)return false;
 }
 FLife Regular;
 if(!Regular.BookQuest(0,0).IsEmpty()||!Regular.VisitMarket(0,1).IsEmpty()||Regular.BookStep!=2||Regular.BookHelp!=1)return false;
 if(!Regular.Apply(1,1).IsEmpty()||!Regular.BookQuest(0,0).IsEmpty()||Regular.BookStep!=3||Regular.BookQuest(0,0).IsEmpty())return false;
 FLife Poor;Poor.Cash=0;Poor.BookStep=1;Poor.Hour=17;
 if(Poor.BookQuest(0,1).IsEmpty()||Poor.BookQuest(0,0).IsEmpty()||Poor.BookStep!=1||Poor.Hour!=17)return false;
 FString Old=TEXT("JA4,2,9,70,70,70,70,5,1,0,0,0,0,0,0,0,0,0,0,0,0,0,9,0,1,3,81,1,2,9,4,-1,6,-60");
 if(!FFileHelper::SaveStringToFile(Old,*Path)||!L.Load(Path)||L.PartsPaid!=60||L.Turnover()!=141||L.BookStep)return false;
 if(!L.Save(Path)||!L.Load(Path)||L.PartsPaid!=60||L.Receipts[0].Kind!=4)return false;
 FString Invalid=Old.Replace(TEXT("JA4"),TEXT("JA5"))+TEXT(",1,7,0,0,0,60");
 if(!FFileHelper::SaveStringToFile(Invalid,*Path)||L.Load(Path)||L.Cash!=70)return false;
 for(int D=1;D<=365;D++){
  FLife Player;Player.BookStep=9;Player.Day=D;
  if(!C.Begin(Player).IsEmpty())return false;
  FBookCart Retry;
  if(!Retry.Begin(Player).IsEmpty())return false;
  int Seen=0;
  for(int I=0;I<3;++I){
   int PatronId=C.Patron();
   if(Seen&(1<<PatronId))return false;
   Seen|=1<<PatronId;
   int Right=-1;
   for(int J=0;J<3;++J){
    if(C.Options[I][J]!=Retry.Options[I][J])return false;
    if(C.Options[I][J]==C.Visitors[I])Right=J;
   }
   if(Right<0||!C.Serve(Player,Right))return false;
   if(I<2&&(Player.Cash!=60||Player.BookDay||Player.Hour!=7||Player.Bond[PatronId]))return false;
  }
  if(C.Active||C.Serve(Player,0)||C.Begin(Player).IsEmpty()||Player.Cash!=120||Player.Hour!=9||Player.Recommended!=Seen)return false;
  if(!Player.ReaderReply(C.Visitors[0]%6)||Player.Food!=67||Player.Energy!=80)return false;
  if(D==1){
   FLife Saved;
   if(!Player.Save(Path)||!Saved.Load(Path)||Saved.BookStep!=9||Saved.BookDay!=1||Saved.Recommended!=Seen||!Saved.ReaderReply(C.Visitors[0]%6))return false;
   ++Saved.Day;if(!Saved.ReaderReply(C.Visitors[0]%6))return false;
   ++Saved.Day;if(Saved.ReaderReply(C.Visitors[0]%6))return false;
  }
  ++Player.Day;
  if(!C.Begin(Player).IsEmpty())return false;
  for(int I=0;I<3;I++)if(C.Serve(Player,C.Options[I][0]==C.Visitors[I]?1:0))return false;
  if(Player.Cash!=144||Player.Recommended||Player.BookDay!=D+1)return false;
 }
 return true;
}
