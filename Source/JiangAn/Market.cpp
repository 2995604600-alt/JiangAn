#include "Market.h"

FShift FLife::MarketOffer(int P,int C) const
{
 switch(P){
 case 0:return C?FShift{TEXT("帮厨包馄饨"),2,38,-13,-10,3,14}:FShift{TEXT("豆浆和生煎"),1,Bond[2]>=2?-3:-5,6,28,4,14};
 case 1:return C?FShift{TEXT("卸筐理货"),2,58,-23,-17,-4,19}:FShift{TEXT("一袋蜜橘"),1,-9,3,32,10,21};
 case 2:return C?FShift{TEXT("整理旧书"),2,34,-9,-8,6,21}:FShift{TEXT("窗边读闲书"),1,0,10,0,18,22};
 default:return C?FShift{TEXT("渡船检票"),2,Bond[0]>=2?72:64,-14,-12,6,22}:FShift{TEXT("听江边的汽笛"),1,0,16,0,12,23};
 }
}
FString FLife::VisitMarket(int P,int C)
{
 if(P<0||P>=4||C<0||C>1)return TEXT("走到店门口再行动");
 if(P==3&&C==1&&Story!=18)return TEXT("完成旧渡口六章委托，复航后招人");
 const auto Job=MarketOffer(P,C);
 if(Hour+Job.CostHours>Job.Close)return TEXT("赶不上收摊了，明天再来");
 if(Cash+Job.Income<0)return TEXT("钱不够，先接份短工吧");
 if(Energy+Job.Stamina<0||Food+Job.Satiety<0)return TEXT("先补充体力或饱腹再来");
 if(Job.Stamina<0&&Mood<10)return TEXT("先去书店或渡口散散心");
 if(P<3&&C==1&&BookStep==3*P+1){BookHelp|=1<<P;++BookStep;}
 Hour+=Job.CostHours;Cash+=Job.Income;
 Energy=FMath::Min(100,Energy+Job.Stamina);
 Food=FMath::Min(100,Food+Job.Satiety);
 Mood=FMath::Min(100,Mood+Job.MoodChange);
 return {};
}
FString FMarketRoute::Begin(const FLife& Life)
{
 if(Active)return TEXT("已有一批派单");
 FLife Check=Life;
 auto Error=Check.Apply(3,1);
 if(!Error.IsEmpty())return Error;
 *this=FMarketRoute{};
 // Draw three different addresses. Opening menus never rerolls a job.
 FRandomStream Rng(Life.Day*37+Life.Hour*7);
 int Addresses[]={0,1,2,3};
 for(int I=0;I<3;++I){
  Swap(Addresses[I],Addresses[Rng.RandRange(I,3)]);
  Dest[I]=Addresses[I];
 }
 Active=true;
 return {};
}
bool FMarketRoute::Deliver(int Place,int Card)
{
 if(!Active||Card<0||Card>=3||Done[Card]||Minutes()>=Limit)return false;
 if(Dest[Card]!=Place){++Errors;return false;}
 if(Minutes()+8>Limit){OutOfTime=true;return false;}
 Done[Card]=true;++Count;return true;
}
bool FMarketRoute::Settle(FLife& Life)
{
 if(!Active||(Count<3&&Minutes()<Limit))return false;
 const int Full=Life.Offer(3,1).Income;
 if(!Life.Apply(3,1).IsEmpty())return false;
 Paid=Count==3?Full+Bonus():Count*9;
 Life.Cash+=Paid-Full;
 if(Count==3&&Bonus()==18)Life.Bond[3]=FMath::Min(5,Life.Bond[3]+1);
 Active=false;
 return true;
}
bool FMarketRoute::Test()
{
 for(int Day=1;Day<=30;Day++)for(int Hour=7;Hour<=18;Hour++){
  FLife L; L.Day=Day;L.Hour=Hour;
  FMarketRoute R;
  if(!R.Begin(L).IsEmpty()||R.Minutes()!=0||L.Cash!=60)return false;
  int Cards[]={0,1,2};
  for(int I=0;I<2;++I)for(int J=I+1;J<3;++J)if(R.Dest[Cards[I]]>R.Dest[Cards[J]])Swap(Cards[I],Cards[J]);
  if(Start-Stops[R.Dest[Cards[0]]]>Stops[R.Dest[Cards[2]]]-Start)Swap(Cards[0],Cards[2]);
  float At=Start;
  for(int Card:Cards){
   const int Place=R.Dest[Card];
   if(Place<0||Place>=4)return false;
   float Walk=FMath::Abs(At-Stops[Place]);
   if(Walk==0||R.Settle(L))return false;
   At=Stops[Place];R.Distance+=Walk;
   if(!R.Deliver(Place,Card)||R.Deliver(Place,Card))return false;
  }
  if(R.Minutes()>105||!R.Settle(L)||R.Settle(L)||L.Hour!=Hour+2||L.Cash!=110||L.Bond[3]!=1||L.Food!=63||L.Energy!=78)return false;
 }
 // A delivery finishing right at closing time counts. A wrong address loses the fast bonus.
 for(int Penalty=0;Penalty<=1;++Penalty){
  FLife B; B.Bond[3]=5;
  FMarketRoute Job;
  if(!Job.Begin(B).IsEmpty())return false;
  if(Penalty&&Job.Deliver(Job.Dest[2],1))return false;
  Job.Distance=(Penalty?65:96)*16;
  for(int I=0;I<3;++I)if(!Job.Deliver(Job.Dest[I],I))return false;
  if(!Job.Settle(B)||Job.Paid!=50||B.Cash!=110||B.Bond[3]!=5||Job.Settle(B))return false;
 }
 FLife L; FMarketRoute R;
 L.Hour=19;if(R.Begin(L).IsEmpty())return false;
 L.Hour=7;L.Food=11;if(R.Begin(L).IsEmpty())return false;
 L.Food=75;
 if(!R.Begin(L).IsEmpty()||R.Deliver(R.Dest[1],0)||R.Minutes()!=5||!R.Deliver(R.Dest[0],0))return false;
 R.Distance=100*16;
 if(R.Deliver(R.Dest[1],1)||!R.Settle(L)||L.Cash!=69||L.Hour!=9)return false;
 if(L.VisitMarket(3,1).IsEmpty()||L.Cash!=69||L.Hour!=9)return false;
 L.Story=18;L.Bond[0]=2;
 if(!L.VisitMarket(3,1).IsEmpty()||L.Cash!=141||L.Hour!=11)return false;
 L.Hour=22;
 return !L.VisitMarket(0,0).IsEmpty()&&L.VisitMarket(3,0).IsEmpty()&&L.Hour==23&&L.Cash==141;
}
