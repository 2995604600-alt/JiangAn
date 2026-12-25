#include "Life.h"
#include "Freight.h"
#include "Misc/FileHelper.h"

void FLife::Record(int Kind,int Customer,int Count,int Amount)
{
 Receipts.Insert(FStreetReceipt{Day,Hour,Kind,Customer,Count,Amount},0);
 if(Receipts.Num()>5)Receipts.Pop();
}
const TCHAR* FLife::Review(int P) const
{
 static const TCHAR* Comments[]={
  TEXT("你上回调过的车，骑起来轻快多了。"),
  TEXT("上回那毛病真让你找准了，佩服！"),
  TEXT("还记着你给的街坊价呢，多谢啦。"),
  TEXT("上回等得有点久，好在车修好了。")
 };
 for(const auto& R:Receipts)
  if(R.Customer==P && R.Kind<4 && Day-R.Day<=2)return Comments[R.Kind];
 return nullptr;
}
int FLife::Clients() const
{
 return FMath::Min(Stock, 4+Tools-Price+(Day%3==0?-1:0)+(Story==18?1:0));
}
FString FLife::Repair(int Option,int Answer)
{
 if(!Stall || Option<0 || Option>2)return TEXT("请先开摊");
 const int Customer=Rider();
 const int Bonus=Tip();
 const bool Correct=Answer==Fault();
 // Apply to a copy first. Declined work must never advance story or consume parts.
 FLife Next=*this;
 FString Reason=Next.Apply(4,0);
 if(!Reason.IsEmpty())return Reason;
 int Delta=0;
 if(Option==1){
  if(Next.Hour>=21)return TEXT("精修需多一小时，最晚 17 点开工");
  if(Next.Energy<6)return TEXT("精修还需额外 6 体力");
  Next.Hour++; Next.Energy-=6;
  if(Correct){
   Delta=Bonus;
   Next.Bond[Customer]=FMath::Min(5,Next.Bond[Customer]+1);
  }else Next.Mood=FMath::Max(0,Next.Mood-3);
 }else if(Option==2){
  Delta=-18;
  Next.Mood=FMath::Min(100,Next.Mood+10);
  Next.Bond[Customer]=FMath::Min(5,Next.Bond[Customer]+2);
 }
 Next.Profit+=Delta;Next.Cash+=Delta;
 auto& R=Next.Receipts[0];
 R.Kind=Option==1&&!Correct?3:Option;
 R.Amount+=Delta;
 R.Hour=Next.Hour;
 *this=Next;
 return {};
}
FString FLife::Manage(int C)
{
 if(!Stall)return TEXT("先在老周处置办摊位");
 if(C==0){
  if(Stock>24)return TEXT("仓库最多放 30 件");
  if(Cash<60)return TEXT("进货需要 60 元");
  Stock+=6;Cash-=60;Profit-=60;PartsPaid+=60;Record(4,-1,6,-60);
 }else if(C==1){
  Price=(Price+1)%3;
 }else{
  if(Tools>=3)return TEXT("工具已升满");
  int Cost=180+Tools*120;
  if(Cash<Cost)return TEXT("升级资金不足");
  Cash-=Cost;Profit-=Cost;Tools++;Record(5,-1,Tools,-Cost);
 }
 return {};
}
int FLife::Contact() const
{
 const int Who[]={3,2,5,4,1,0};
 return Story==18?-1:Who[Story/3];
}
FString FLife::Quest(int P)
{
 if(Story>=18)return TEXT("旧渡口已复航");
 if(P!=Contact())return TEXT("请先走到委托人身边");
 if(Story%3==1)return TEXT("还没办完，看看任务目标");
 if(Story%3==2){
  Cash+=30+10*(Story/3);Bond[P]=FMath::Min(5,Bond[P]+1);
  Mood=FMath::Min(100,Mood+8);
 }
 Story++;
 return {};
}
int FLife::RecoveryStop(FString& Suggestion) const
{
 if(Hour>=23 || (Hour>=21&&Energy<24)){
  Suggestion=Cash+Offer(1,0).Income>=0?TEXT("到旅社过夜，明早恢复体力"):TEXT("到旅社选 2，免费借宿");
  return 1;
 }
 if(Food<20){
  if(Cash+Offer(2,0).Income>=0){
   Suggestion=TEXT("去面馆吃面，恢复 45 饱腹");
   return 2;
  }
  if(Hour>=11&&Hour<14&&Visit[2]!=Day&&Energy>=8){
   Suggestion=TEXT("面馆按 F 选 3，端面包饭");
   return 2;
  }
  if(Hour>=22){
   Suggestion=TEXT("到旅社选 2，免费借宿");
   return 1;
  }
  Suggestion=TEXT("到江边捡瓶子，攒钱吃面");
  return 0;
 }
 if(Energy<24||Mood<15){
  Suggestion=TEXT("去江边散心，恢复体力和心情");
  return 0;
 }
 Suggestion.Empty();return -1;
}
FShift FLife::Errand(int P) const
{
 // The close hour is exclusive. Each job takes one hour.
 static const FShift Shifts[]={
  {TEXT("帮陈伯送鱼"),1,24,-8,-6,3,10},
  {TEXT("铺夜班床位"),1,26,-9,-6,2,22},
  {TEXT("午市端面"),1,16,-8,25,3,14},
  {TEXT("登记早班工友"),1,22,-5,-4,4,11},
  {TEXT("试骑修好的车"),1,25,-8,-5,5,17},
  {TEXT("赶末班邮车"),1,32,-12,-8,1,20}
 };
 FShift Job=Shifts[P];
 if(Bond[P]>=2)Job.Income+=5;
 if(Day%3==0&&(P==0||P==5))Job.Income+=8;
 return Job;
}
FString FLife::RunErrand(int P)
{
 FShift Job=Errand(P);
 if(Visit[P]==Day)return TEXT("今天已经见过了，明天再来吧。");
 if(Hour<Job.Close-3||Hour>=Job.Close)return TEXT("还没到忙时，或今天这班已结束。");
 if(Energy+Job.Stamina<0||Food+Job.Satiety<0)return TEXT("先补充体力和饱腹再来。");
 Hour+=Job.CostHours;Cash+=Job.Income;Energy+=Job.Stamina;
 Food=FMath::Min(100,Food+Job.Satiety);Mood=FMath::Min(100,Mood+Job.MoodChange);
 Visit[P]=Day;Bond[P]=FMath::Min(5,Bond[P]+1);
 return {};
}
bool FLife::Talk(int P,bool Help)
{
 if(Visit[P]==Day || (Help && (Hour>=23 || Energy<5)))return false;
 Visit[P]=Day;
 Bond[P]=FMath::Min(5,Bond[P]+(Help?2:1));
 if(Help){Hour++;Energy-=5;}
 Mood=FMath::Min(100,Mood+(Help?8:4));
 return true;
}
FShift FLife::Offer(int P,int C) const
{
 auto A=Base(P,C);
 if(P==4 && Stall && !C)A.Income=Clients()*(32+Price*15);
 if(Bond[P]>=2){
  const int Extra[]={3,5,3,8,10,6};
  if(!C || P==2 || P==3 || P==5)A.Income+=Extra[P];
 }
 return A;
}
FShift FLife::Base(int P,int C) const
{
 switch(P){
 case 0:return C?FShift{TEXT("江边散心"),1,0,14,0,20,23}:FShift{TEXT("捡瓶换钱"),1,6,0,0,-2,23};
 case 1:return C?FShift{TEXT("候车亭借宿"),0,0,48,-10,-12,23}:FShift{TEXT("住多人间"),0,-20,90,-10,15,23};
 case 2:return C?FShift{TEXT("红烧肉饭"),1,-16,12,70,12,23}:FShift{TEXT("阳春面"),1,-8,5,45,4,23};
 case 3:return C?FShift{TEXT("街头派单"),2,32,-12,-12,-3,20}:FShift{TEXT("码头搬货"),4,Day%2?96:80,-36,-28,-8,18};
 case 4:
  if(C) return Stall?FShift{TEXT("独立补胎"),2,55,-12,-12,2,21}:FShift{TEXT("置办摊位"),0,-600,0,0,20,23};
  return Stall?FShift{TEXT("出摊修车"),3,138,-20,-16,5,21}:FShift{TEXT("修车学徒"),3,25,-18,-15,4,19};
 default:return C?FShift{TEXT("夜班装车"),3,75,-24,-20,-6,23}:FShift{TEXT("包裹分拣"),2,36,-13,-12,0,21};
 }
}
FString FLife::Apply(int P,int C)
{
 const auto A=Offer(P,C);
 if(P==4 && Stall && !C && Stock==0)return TEXT("按 B 进货，或先独立补胎");
 if(P==4 && C && !Stall && Skill<5) return TEXT("手艺要满 5 点，找老周学修车或去南桥修书车");
 if(P==5 && C && Hour<17) return TEXT("夜班从 17 点开始");
 if(Hour+A.CostHours>A.Close) return TEXT("时间不够了，明天再来");
 if(Cash+A.Income<0) return TEXT("现金不够，江边可以捡瓶换钱");
 if(Energy+A.Stamina<0) return TEXT("体力不足，去江边歇一歇");
 if(P!=1 && Food+A.Satiety<0) return TEXT("肚子饿了，去面馆吃点东西");
 if(A.Stamina<0 && Mood<10) return TEXT("心情太低，去江边散心");
 if(Story<18 && Story%3==1){
  const int Jobs[]={30,21,50,40,10,1};
  if(P*10+C==Jobs[Story/3])Story++;
 }
 if(P==4 && Stall && !C){
  int N=Clients();
  Record(0,Rider(),N,A.Income);
  Receipts[0].Hour+=A.CostHours;
  Stock-=N;Sales+=N;Profit+=A.Income;
 }
 Cash+=A.Income;
 Energy=FMath::Clamp(Energy+A.Stamina,0,100);
 Food=FMath::Clamp(Food+A.Satiety,0,100);
 Mood=FMath::Clamp(Mood+A.MoodChange,0,100);
 Hour+=A.CostHours;
 if(P==1){++Day;Hour=7;}
 if(P==4 && !Stall){
  if(C) Stall=1;
  else Skill=FMath::Min(5,Skill+1);
 }
 return {};
}
bool FLife::Save(const FString& Path) const
{
 FString Data=FString::Printf(TEXT("%s,%d,%d,%d,%d,%d,%d,%d,%d"),Freight.Trips?TEXT("JA6"):TEXT("JA5"),Day,Hour,Cash,Energy,Food,Mood,Skill,Stall);
 for(int I=0;I<6;I++) Data+=FString::Printf(TEXT(",%d,%d"),Bond[I],Visit[I]);
 Data+=FString::Printf(TEXT(",%d,%d,%d,%d,%d,%d"),Story,Stock,Tools,Price,Sales,Profit);
 Data+=FString::Printf(TEXT(",%d"),Receipts.Num());
 for(const auto& R:Receipts)
  Data+=FString::Printf(TEXT(",%d,%d,%d,%d,%d,%d"),R.Day,R.Hour,R.Kind,R.Customer,R.Quantity,R.Amount);
 Data+=FString::Printf(TEXT(",%d,%d,%d,%d,%d,%d"),BookStep,BookHelp,BookDay,Recommended,GroupDay,PartsPaid);
 if(Freight.Trips){
  Data+=FString::Printf(TEXT(",%d,%d,%d,%d,%d,%d,%d"),Freight.Trips,Freight.Total,Freight.Day,Freight.Hour,Freight.Type,Freight.Stars,Freight.Paid);
 }
 auto& Files=IFileManager::Get();
 const FString Temp=Path+TEXT(".tmp"),Backup=Path+TEXT(".bak");
 FLife Check;
 if(Files.FileExists(*Path)){
  if(Check.Load(Path)){
   const FString Stage=Backup+TEXT(".tmp");
   if(Files.Copy(*Stage,*Path,true)!=COPY_OK||!Check.Load(Stage)||!Files.Move(*Backup,*Stage,true))return false;
  }else{
   // Never overwrite an unrecognized save without retaining the original bytes.
   const FString Archive=Path+TEXT(".unreadable-")+FGuid::NewGuid().ToString();
   if(Files.Copy(*Archive,*Path,false)!=COPY_OK)return false;
  }
 }
 const FString Draft=Path+TEXT(".writing");
 if(!FFileHelper::SaveStringToFile(Data,*Draft)||!Check.Load(Draft)||!Files.Move(*Temp,*Draft,true))return false;
 return Files.Move(*Path,*Temp,true);
}
FLife::EResume FLife::Resume(const FString& Path)
{
 if(Load(Path))return EResume::Current;
 const FString Temp=Path+TEXT(".tmp"),Backup=Path+TEXT(".bak");
 if(Load(Temp))return EResume::Pending;
 if(Load(Backup))return EResume::Backup;
 auto& F=IFileManager::Get();
 return F.FileExists(*Path)||F.FileExists(*Temp)||F.FileExists(*Backup)?EResume::Damaged:EResume::Fresh;
}
bool FLife::RecoveryTest()
{
 const FString Path=FPaths::ProjectSavedDir()/TEXT("RecoveryTests")/FGuid::NewGuid().ToString();
 if(!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true))return false;
 FLife Writer,Reader;
 if(Reader.Resume(Path)!=EResume::Fresh||!Writer.Save(Path))return false;
 Writer.Cash=129;
 if(!Writer.Save(Path)||Reader.Resume(Path)!=EResume::Current||Reader.Cash!=129)return false;
 if(!FFileHelper::SaveStringToFile(TEXT("partial"),*Path)||Reader.Resume(Path)!=EResume::Backup||Reader.Cash!=60)return false;
 if(!Writer.Save(Path+TEXT(".tmp"))||Reader.Resume(Path)!=EResume::Pending||Reader.Cash!=129)return false;
 if(!Reader.Save(Path)||Writer.Resume(Path)!=EResume::Current||Writer.Cash!=129)return false;
 if(!Writer.Load(Path+TEXT(".bak"))||Writer.Cash!=60)return false;
 if(!FFileHelper::SaveStringToFile(TEXT("bad"),*Path)||!FFileHelper::SaveStringToFile(TEXT("bad"),*(Path+TEXT(".bak"))))return false;
 return Reader.Resume(Path)==EResume::Damaged && Reader.Cash==129;
}
bool FLife::Load(const FString& Path)
{
 const int64 Bytes=IFileManager::Get().FileSize(*Path);
 if(Bytes<=0||Bytes>4096)return false;
 FString Data;
 TArray<FString> Items;
 if(!FFileHelper::LoadFileToString(Data,*Path))return false;
 Data.ParseIntoArray(Items,TEXT(","),false);
 FFreightLedger Ledger;
 const bool HasFreight=Items.Num()>=41&&Items[0]==TEXT("JA6");
 if(HasFreight){
  int* Tail[]={&Ledger.Trips,&Ledger.Total,&Ledger.Day,&Ledger.Hour,&Ledger.Type,&Ledger.Stars,&Ledger.Paid};
  for(int I=0;I<7;I++){
   auto& Field=Items[Items.Num()-7+I];
   int V=FCString::Atoi(*Field);
   if(V<0||FString::FromInt(V)!=Field)return false;
   *Tail[I]=V;
  }
  Items.SetNum(Items.Num()-7);
  Items[0]=TEXT("JA5");
 }
 bool Legacy=Items.Num()==9 && Items[0]==TEXT("JA1");
 const bool HasBooks=Items.Num()>=34 && Items[0]==TEXT("JA5");
 bool HasHistory=HasBooks || (Items.Num()>=28 && Items[0]==TEXT("JA4"));
 bool Latest=HasHistory || (Items.Num()==27 && Items[0]==TEXT("JA3"));
 if(!Latest && !Legacy && (Items.Num()!=21 || Items[0]!=TEXT("JA2")))return false;
 FLife Next;
 int* Fields[]={&Next.Day,&Next.Hour,&Next.Cash,&Next.Energy,&Next.Food,&Next.Mood,&Next.Skill,&Next.Stall};
 int Limits[]={1000000,23,1000000000,100,100,100,5,1};
 for(int I=0;I<8;I++){
  int V=FCString::Atoi(*Items[I+1]);
  if(FString::FromInt(V)!=Items[I+1]||V<0||V>Limits[I])return false;
  *Fields[I]=V;
 }
 if(!Next.Day||Next.Hour<7||(Next.Stall&&Next.Skill!=5))return false;
 if(!Legacy)for(int I=0;I<6;I++){
  int B=FCString::Atoi(*Items[9+2*I]),V=FCString::Atoi(*Items[10+2*I]);
  if(B<0||B>5||V<0||V>Next.Day||FString::FromInt(B)!=Items[9+2*I]||FString::FromInt(V)!=Items[10+2*I])return false;
  Next.Bond[I]=B;Next.Visit[I]=V;
 }
 if(Latest){
  int* More[]={&Next.Story,&Next.Stock,&Next.Tools,&Next.Price,&Next.Sales,&Next.Profit};
  int Max[]={18,30,3,2,100000000,1000000000};
  for(int I=0;I<6;I++){
   int V=FCString::Atoi(*Items[21+I]);
   if(FString::FromInt(V)!=Items[21+I]||V>Max[I]||V<(I==5?-1000000000:0))return false;
   *More[I]=V;
  }
 }
 if(HasHistory){
  int Count=FCString::Atoi(*Items[27]);
  if(Count<0||Count>5||FString::FromInt(Count)!=Items[27]||Items.Num()!=28+6*Count+(HasBooks?6:0))return false;
  int Last=Next.Day*24+Next.Hour;
  for(int I=0;I<Count;I++){
   int V[6];
   for(int J=0;J<6;J++){
    const auto& Field=Items[28+6*I+J];
    V[J]=FCString::Atoi(*Field);
    if(FString::FromInt(V[J])!=Field)return false;
   }
   FStreetReceipt R{V[0],V[1],V[2],V[3],V[4],V[5]};
   if(R.Day<1||R.Day>Next.Day||R.Hour<7||R.Hour>23||R.Kind<0||R.Kind>(HasBooks?6:5)||
      R.Quantity<1||R.Quantity>8||R.Day*24+R.Hour>Last||!Next.Stall)return false;
   if(R.Kind<4){
    if(R.Customer<0||R.Customer>=6||R.Amount<1||R.Amount>600)return false;
   }else if(R.Customer!=-1||R.Amount>=0||R.Amount< -420)return false;
   if(R.Kind==6 && !((R.Quantity==3&&R.Amount==-27)||(R.Quantity==8&&(R.Amount==-64||R.Amount==-60||R.Amount==-56||R.Amount==-52))))return false;
   Next.Receipts.Add(R);
   Last=R.Day*24+R.Hour;
  }
 }
 if(HasBooks){
  int* Values[]={&Next.BookStep,&Next.BookHelp,&Next.BookDay,&Next.Recommended,&Next.GroupDay,&Next.PartsPaid};
  int Ceilings[]={9,7,Next.Day,63,Next.Day,1100000000};
  for(int I=0;I<6;++I){
   const auto& Field=Items[Items.Num()-6+I];
   int V=FCString::Atoi(*Field);
   if(V<0||V>Ceilings[I]||FString::FromInt(V)!=Field)return false;
   *Values[I]=V;
  }
  const int JobsDone=(Next.BookStep+1)/3;
  if((Next.BookHelp>>JobsDone)!=0 || (Next.BookStep<9 && (Next.BookDay||Next.GroupDay)) ||
     (!Next.BookDay&&Next.Recommended) || (!Next.Stall&&(Next.PartsPaid||Next.GroupDay)))return false;
  for(const auto& R:Next.Receipts)if(R.Kind==6 && (R.Day>Next.GroupDay||R.Amount!=-Next.GroupPrice(R.Quantity)))return false;
 }else{
  // Previous releases bought every part at ten yuan. The first six came with the stall.
  Next.PartsPaid=Next.Stall?FMath::Max(0,Next.Sales+Next.Stock-6)*10:0;
 }
 if(HasFreight){
  if(Next.Story!=18||Ledger.Day<1||Ledger.Day>Next.Day||Ledger.Trips<1||Ledger.Trips>Ledger.Day*8||
     Ledger.Hour<9||Ledger.Hour>22||(Ledger.Day==Next.Day&&Ledger.Hour>Next.Hour)||
     Ledger.Stars>2||Ledger.Type>2||Ledger.Total>1000000000||
     Ledger.Paid!=FFreight::Income(Ledger.Day,Ledger.Hour-2,Ledger.Type,Ledger.Stars)||
     Ledger.Total<Ledger.Paid+42*(Ledger.Trips-1)||Ledger.Total>Ledger.Paid+110*(Ledger.Trips-1))return false;
  Next.Freight=Ledger;
 }
 *this=Next;
 return true;
}
bool FLife::Test()
{
 FLife Hungry;
 FString TipText;
 if(Hungry.RecoveryStop(TipText)!=-1)return false;
 Hungry.Food=0;Hungry.Cash=0;Hungry.Hour=11;
 if(Hungry.RecoveryStop(TipText)!=2)return false;
 Hungry.Energy=0;
 if(Hungry.RecoveryStop(TipText)!=0)return false;
 Hungry.Hour=23;
 if(Hungry.RecoveryStop(TipText)!=1)return false;
 for(int N=0;N<6;N++){
  FLife Worker;
  Worker.Day=3;Worker.Bond[N]=2;
  auto Job=Worker.Errand(N);
  Worker.Hour=Job.Close;
  if(Worker.RunErrand(N).IsEmpty()||Worker.Visit[N]!=0)return false;
  Worker.Hour=Job.Close-3;
  if(!Worker.RunErrand(N).IsEmpty()||Worker.Hour!=Job.Close-2||Worker.Cash!=60+Job.Income||
    Worker.Bond[N]!=3||Worker.Talk(N,false)||Worker.RunErrand(N).IsEmpty())return false;
 }
 FLife Empty;Empty.Hour=11;Empty.Food=0;
 if(!Empty.RunErrand(2).IsEmpty()||Empty.Food!=25)return false;
 FLife Shop;
 Shop.Stall=1;Shop.Skill=5;Shop.Tools=1;Shop.Cash=700;
 const int BasePay=Shop.Offer(4,0).Income;
 for(int Mode=0;Mode<4;Mode++){
  FLife Trial=Shop;
  int N=Trial.Rider();
  int Extra=Mode==1?Trial.Tip():Mode==2?-18:0;
  if(!Trial.Repair(Mode==3?1:Mode,(Trial.Fault()+(Mode==3))%3).IsEmpty()||
     Trial.Profit!=BasePay+Extra||Trial.Cash!=700+Trial.Profit||
     Trial.Hour!=(Mode%2?11:10)||Trial.Sales!=Shop.Clients()||
     Trial.Receipts.Num()!=1||!Trial.Review(N)||Trial.Receipts[0].Amount!=Trial.Profit||Trial.Receipts[0].Hour!=Trial.Hour||Trial.Bond[N]!=(Mode==2?2:Mode==1?1:0))return false;
 }
 Shop.Hour=18;Shop.Story=10;
 if(Shop.Repair(1,0).IsEmpty()||Shop.Stock!=6||Shop.Cash!=700||Shop.Story!=10)return false;
 Shop.Hour=17;Shop.Energy=25;
 if(Shop.Repair(1,0).IsEmpty()||Shop.Energy!=25||Shop.Stock!=6)return false;
 FLife L;
 if(L.Apply(4,1).IsEmpty()||L.Cash!=60)return false;
 for(int I=0;I<8;I++){
  if(!L.Apply(4,0).IsEmpty()||!L.Apply(2,1).IsEmpty()||!L.Apply(3,0).IsEmpty()||!L.Apply(1,0).IsEmpty())return false;
 }
 if(!L.Apply(4,1).IsEmpty()||!L.Stall||!L.Apply(4,0).IsEmpty())return false;
 const FString Path=FPaths::ProjectSavedDir()/TEXT("LifeTest.dat");
 FLife Sim;
 Sim.Cash=2000;
 int Jobs[]={30,21,50,40,10,1};
 for(int J:Jobs){
  int P=Sim.Contact();
  if(!Sim.Quest(P).IsEmpty()||Sim.Quest(P).IsEmpty()||!Sim.Apply(J/10,J%10).IsEmpty()||!Sim.Quest(P).IsEmpty())return false;
 }
 if(Sim.Story!=18||Sim.Quest(0).IsEmpty())return false;
 Sim.Skill=5;
 if(!Sim.Apply(4,1).IsEmpty()||!Sim.Manage(0).IsEmpty()||!Sim.Manage(1).IsEmpty()||!Sim.Manage(2).IsEmpty())return false;
 if(!Sim.Apply(4,0).IsEmpty()||Sim.Sales!=4||Sim.Stock!=8||Sim.Profit!=8||!Sim.Save(Path))return false;
 FLife Back;
 if(!Back.Load(Path)||Back.Stock!=8||Back.Tools!=1||Back.Story!=18||Back.Profit!=8||Back.SupplyCost()!=60||Back.UpgradeCost()!=180||Back.Turnover()!=248)return false;
 if(Back.Receipts.Num()!=3||Back.Receipts[0].Amount!=248||Back.Receipts[1].Amount!=-180||Back.Receipts[2].Amount!=-60)return false;
 FLife Archive=Back;
 Archive.Cash=9999;
 for(int I=0;I<7;I++){Archive.Stock=0;Archive.Day++;Archive.Manage(0);}
 if(!Archive.Save(Path)||!Archive.Load(Path)||Archive.Receipts.Num()!=5||Archive.Receipts.Last().Day!=Archive.Day-4)return false;
 FString Old=TEXT("JA3,2,9,70,70,70,70,5,1,0,0,0,0,0,0,0,0,0,0,0,0,0,6,0,1,0,0");
 if(!FFileHelper::SaveStringToFile(Old,*Path)||!Archive.Load(Path)||!Archive.Receipts.IsEmpty()||Archive.Cash!=70)return false;
 Old=Old.Replace(TEXT("JA3"),TEXT("JA4"))+TEXT(",1,2,9,1,6,2,50");
 if(!FFileHelper::SaveStringToFile(Old,*Path)||Archive.Load(Path)||Archive.Cash!=70)return false;
 Back.Stock=0;
 if(Back.Apply(4,0).IsEmpty())return false;
 FLife Friend;
 if(!Friend.Talk(5,true)||Friend.Talk(5,false)||Friend.Offer(5,0).Income!=42||!Friend.Save(Path))return false;
 FLife R;
 if(!R.Load(Path)||R.Bond[5]!=2||R.Talk(5,true)||!R.Apply(1,1).IsEmpty()||!R.Talk(5,false))return false;
 if(!FFileHelper::SaveStringToFile(TEXT("JA1,1,7,60,90,75,70,0,0"),*Path)||!R.Load(Path)||R.Bond[5]!=0)return false;
 if(!L.Save(Path)||!R.Load(Path)||R.Cash!=L.Cash||!R.Stall||R.Hour!=10)return false;
 R.Cash=R.Food=R.Energy=R.Mood=0;
 R.Hour=23;
 return !R.Apply(3,0).IsEmpty() && R.Apply(1,1).IsEmpty() && R.Apply(0,0).IsEmpty() && R.Apply(0,0).IsEmpty() && R.Apply(2,0).IsEmpty() && R.Apply(0,1).IsEmpty() && R.Apply(3,0).IsEmpty();
}



