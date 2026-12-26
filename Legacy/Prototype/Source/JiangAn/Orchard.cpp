#include "Orchard.h"

int FOrchard::Grams() const
{
 int Sum=0;
 for(int K=0;K<Count;K++)Sum+=(Grade[K]+2)*Unit();
 return Sum;
}
FString FOrchard::Begin(const FLife& L,bool Own)
{
 if(Active())return TEXT("先忙完这一班。");
 FLife Preview=L;
 auto Why=Preview.VisitMarket(1,1);
 if(!Why.IsEmpty())return Why;
 int Price=Own?36+Loss(L):0;
 if(L.Cash<Price)return TEXT("周转金不足，可以选帮工。");
 *this=FOrchard{};
 Retail=Own;Day=L.Day;Hour=L.Hour;Fee=Price;
 Stage=EProduce::Pick;
 return {};
}
bool FOrchard::Pick(int Size)
{
 if(Stage!=EProduce::Pick||Size<0||Size>2||Count>=Needed())return false;
 Grade[Count++]=Size;
 if(Count==Needed())Stage=EProduce::Carry;
 return true;
}
bool FOrchard::Undo()
{
 if((Stage!=EProduce::Pick&&Stage!=EProduce::Carry)||!Count)return false;
 Count--;Stage=EProduce::Pick;
 return true;
}
bool FOrchard::Place()
{
 if(Stage!=EProduce::Carry||Count!=Needed())return false;
 First=Grams()==Target();Stage=EProduce::Weigh;
 return true;
}
bool FOrchard::Resize(int Direction)
{
 if(Stage!=EProduce::Weigh||(Direction!=1&&Direction!=-1)||Grams()==Target())return false;
 // Replace the smallest/largest piece, keeping both count and species intact.
 int K=0;
 for(int I=1;I<Count;I++)if((Grade[I]-Grade[K])*Direction<0)K=I;
 if(Grade[K]+Direction<0||Grade[K]+Direction>2)return false;
 Grade[K]+=Direction;
 return true;
}
bool FOrchard::Seal()
{
 if(Stage!=EProduce::Weigh||Grams()!=Target())return false;
 Stage=EProduce::Deliver;
 return true;
}
bool FOrchard::Deliver(FLife& L)
{
 if(Stage!=EProduce::Deliver||Round>=3||Grams()!=Target()||Day!=L.Day||Hour!=L.Hour)return false;
 FLife Next=L;
 if(Round==2&&(Next.Cash<Fee||!Next.VisitMarket(1,1).IsEmpty()))return false;
 if(First){Accurate++;Happy|=1<<Shopper();}
 Buyer[Fruit()]=Shopper();Sold[Fruit()]=Count;
 for(int K=0;K<Count;K++)Sizes[Fruit()][K]=Grade[K];
 Round++;Count=0;First=false;
 if(Round<3){Stage=EProduce::Pick;return true;}
 Next.Cash+=Net()-L.MarketOffer(1,1).Income;
 for(int Id=0;Id<6;Id++)if(Happy&(1<<Id))Next.Bond[Id]=FMath::Min(5,Next.Bond[Id]+1);
 L=MoveTemp(Next);Stage=EProduce::Idle;
 return true;
}
bool FOrchard::Test()
{
 int Runs=0;
 for(int D=1;D<=6;D++)for(int H=7;H<=17;H++)for(int Mode=0;Mode<2;Mode++)for(int Errors=0;Errors<8;Errors++){
  FLife L;L.Day=D;L.Hour=H;L.BookStep=4;L.BookHelp=1;L.Bond[2]=5;
  FOrchard Shift;
  if(!Shift.Begin(L,Mode!=0).IsEmpty()||Shift.Begin(L,false).IsEmpty()||Shift.Seal()||Shift.Place()||Shift.Pick(3))return false;
  int Met=0,Goods=0,Exact=0,Friends=0;
  for(int K=0;K<3;K++){
   int Who=Shift.Shopper(),Kind=Shift.Fruit();
   if((Met&(1<<Who))||(Goods&(1<<Kind)))return false;
   Met|=1<<Who;Goods|=1<<Kind;
   int N=Shift.Needed(),Extra=Shift.Target()/Shift.Unit()-2*N;
   if(!Shift.Pick(0)||!Shift.Undo()||Shift.Undo())return false;
   bool Miss=(Errors&(1<<K))!=0;
   for(int I=0;I<N;I++)if(!Shift.Pick(Miss?2*(K%2):FMath::Clamp(Extra-I*2,0,2)))return false;
   if(Shift.Pick(0)||!Shift.Place()||Shift.Undo()||Shift.First==Miss||Shift.Deliver(L))return false;
   if(Miss){
    if(Shift.Seal())return false;
    for(int T=0;T<12&&Shift.Grams()!=Shift.Target();T++)if(!Shift.Resize(Shift.Grams()<Shift.Target()?1:-1))return false;
   }else{Exact++;Friends|=1<<Who;}
   if(Shift.Resize(1)||!Shift.Seal()||Shift.Place())return false;
   if(K==2){
    FLife Rejected=L;Rejected.Food=16;
    if(Shift.Deliver(Rejected)||Rejected.BookStep!=4||Rejected.Cash!=60||Shift.Round!=2)return false;
    Rejected=L;Rejected.Hour++;
    if(Shift.Deliver(Rejected)||Rejected.BookStep!=4||Shift.Round!=2)return false;
    if(Mode){Rejected=L;Rejected.Cash=Shift.Fee-1;if(Shift.Deliver(Rejected)||Shift.Round!=2)return false;}
   }
   if(!Shift.Deliver(L)||Shift.Deliver(L))return false;
   if(K<2&&(L.Hour!=H||L.Cash!=60||L.Energy!=90||L.BookStep!=4||L.Bond[Who]!=(Who==2?5:0)))return false;
  }
  for(int I=0;I<3;I++)if(Shift.Sold[I]<3||Shift.Sold[I]>5||!(Met&(1<<Shift.Buyer[I])))return false;
  int Cost=36+(H<11?0:H<15?6:12)+(D%3==0?4:0);
  int Pay=Mode?84-Cost+12*Exact:58+4*Exact;
  if(Shift.Active()||Shift.Accurate!=Exact||L.Cash!=60+Pay||L.Energy!=67||L.Food!=58||L.BookStep!=5||L.BookHelp!=3||L.Hour!=H+2)return false;
  for(int I=0;I<6;I++)if(L.Bond[I]!=(I==2?5:((Friends>>I)&1)))return false;
  Runs++;
 }
 FLife Late;Late.Hour=18;FOrchard Closed;
 if(Closed.Begin(Late,false).IsEmpty())return false;
 Late.Hour=17;Late.Day=3;Late.Cash=51;
 if(Closed.Begin(Late,true).IsEmpty()||!Closed.Begin(Late,false).IsEmpty())return false;
 UE_LOG(LogTemp,Display,TEXT("CANAL orchard transactions=%d"),Runs);
 return Runs==1056;
}
