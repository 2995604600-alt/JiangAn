#include "Crossing.h"

FString FCrossing::Start(const FLife& Life,int Type)
{
 if(Active()||Type<0||Type>2)return TEXT("请先结束当前航次。");
 FLife Preview=Life;
 int Cost=Type==2?30+(Life.Day%3==0?8:0):0;
 if(Type){
  auto Why=Preview.VisitMarket(3,1);
  if(!Why.IsEmpty())return Why;
  if(Life.Cash<Cost)return TEXT("钱不够付承包费，可以选跟班。");
 }
 *this=FCrossing{};
 Day=Life.Day;Hour=Life.Hour;Mode=Type;Fee=Cost;
 Base=Life.MarketOffer(3,1).Income+(Type==2?14:0);
 Stage=EPierWork::Inspect;
 return {};
}
bool FCrossing::Inspect(int Choice)
{
 if(Stage!=EPierWork::Inspect||Choice<0||Choice>2)return false;
 if(Choice!=Problem()){Clean=false;Errors++;return false;}
 Stage=EPierWork::Transfer;
 return true;
}
bool FCrossing::OpenGate(int GateId)
{
 if(Stage!=EPierWork::Transfer||GateId<0||GateId>2)return false;
 if(GateId!=Gate(Round)){Clean=false;Errors++;return false;}
 Stage=EPierWork::Boarding;
 return true;
}
bool FCrossing::Aboard(FLife& Life)
{
 if(Stage!=EPierWork::Boarding||Round>=3||Life.Day!=Day||Life.Hour!=Hour)return false;
 FLife Next=Life;
 if(Round==2&&Mode&&(Life.Cash<Fee||!Next.VisitMarket(3,1).IsEmpty()))return false;
 Exact+=int(Clean);Clean=true;Round++;
 if(Round<3){Stage=EPierWork::Inspect;return true;}
 if(Mode){
  Next.Cash+=Net()-Life.MarketOffer(3,1).Income;
  Life=MoveTemp(Next);
 }
 Stage=EPierWork::Idle;
 return true;
}
bool FCrossing::Test()
{
 int Cases=0;
 for(int Type=0;Type<3;Type++)for(int D=1;D<=6;D++)for(int H=7;H<=20;H++)for(int Mask=0;Mask<8;Mask++){
  FLife L;L.Day=D;L.Hour=H;L.Story=Type?18:0;L.Bond[0]=D%3;
  FCrossing TripTest;
  if(!TripTest.Start(L,Type).IsEmpty()||TripTest.Start(L,Type).IsEmpty())return false;
  int Gates=0,Guests=0,Success=0;
  for(int I=0;I<3;I++){
   int GateId=(TripTest.Ticket()-1)/20,Id=TripTest.Rider(I);
   if(TripTest.OpenGate(GateId)||TripTest.Aboard(L)||(Gates&(1<<GateId))||(Guests&(1<<Id)))return false;
   Gates|=1<<GateId;Guests|=1<<Id;
   int Solve=TripTest.PrintedDay()!=D?1:TripTest.PrintedTrip()!=TripTest.Trip()?2:0;
   if(Mask&(1<<I)){
    if(TripTest.Inspect((Solve+1)%3))return false;
   }else Success++;
   if(!TripTest.Inspect(Solve)||TripTest.Inspect(Solve))return false;
   if((Mask&(1<<I))&&TripTest.OpenGate((GateId+2)%3))return false;
   if(!TripTest.OpenGate(GateId)||TripTest.OpenGate(GateId))return false;
   if(Type&&I==2){
    FLife Changed=L;Changed.Story=17;
    if(TripTest.Aboard(Changed)||Changed.Hour!=H||TripTest.Round!=2)return false;
    Changed=L;Changed.Energy=13;
    if(TripTest.Aboard(Changed)||Changed.Cash!=60||TripTest.Round!=2)return false;
    if(Type==2){
     Changed=L;Changed.Cash=TripTest.Fee-1;
     if(TripTest.Aboard(Changed)||Changed.Hour!=H||TripTest.Round!=2)return false;
    }
   }
   if(!TripTest.Aboard(L)||TripTest.Aboard(L))return false;
   if(I<2&&(L.Hour!=H||L.Cash!=60||L.Food!=75||L.Energy!=90))return false;
  }
  int Income=Type==0?0:(D%3==2?8:0)+(Type==1?64+4*Success:48+14*Success-(D%3==0?8:0));
  if(TripTest.Active()||TripTest.Exact!=Success||L.Cash!=60+Income||L.Hour!=H+(Type?2:0)||L.Energy!=(Type?76:90)||L.Food!=(Type?63:75)||Gates!=7)return false;
  Cases++;
 }
 FLife Bad;FCrossing Check;
 if(Check.Start(Bad,2).IsEmpty()||Check.Start(Bad,1).IsEmpty())return false;
 Bad.Story=18;Bad.Hour=21;
 if(Check.Start(Bad,1).IsEmpty())return false;
 Bad.Day=3;Bad.Cash=37;Bad.Hour=12;
 if(Check.Start(Bad,2).IsEmpty()||!Check.Start(Bad,1).IsEmpty())return false;
 UE_LOG(LogTemp,Display,TEXT("CANAL terminal transactions=%d"),Cases);
 return Cases==2016;
}
