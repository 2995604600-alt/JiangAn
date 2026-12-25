#include "VanLoad.h"

void FVanLoad::Reset(int Day,int Hour)
{
 // Each row has two different trios with equal sums. A fixed seed prevents rerolling by quitting.
 static constexpr int Sets[][6]={
  {3,9,13,5,8,12},{4,11,14,6,8,15},{5,12,16,8,10,15},
  {2,8,14,5,7,12},{4,8,18,6,10,14},{7,12,15,6,11,17}
 };
 FRandomStream R(Day*31+Hour);
 int Row=R.RandRange(0,5),Offset=R.RandRange(0,4);
 for(int I=0;I<6;I++)Kg[I]=Sets[Row][I]+Offset;
 for(int I=5;I>0;I--)Swap(Kg[I],Kg[R.RandRange(0,I)]);
 Count=0;Dispatched=false;
}
int FVanLoad::OnSide(int Side) const
{
 int N=0;
 for(int I=0;I<Count;I++)if(Rack[I]==Side)N++;
 return N;
}
int FVanLoad::Weight(int Side) const
{
 int W=0;
 for(int I=0;I<Count;I++)if(Rack[I]==Side)W+=Kg[I];
 return W;
}
int FVanLoad::Target() const
{
 int Total=0;
 for(int W:Kg)Total+=W;
 return Total/2;
}
bool FVanLoad::Put(int Side)
{
 if(Dispatched||Count>=6||Side<0||Side>1||OnSide(Side)>=3)return false;
 Rack[Count++]=Side;
 return true;
}
bool FVanLoad::Undo()
{
 if(Dispatched||Count<=0)return false;
 --Count;return true;
}
int FVanLoad::Bonus() const
{
 if(Count!=6)return 0;
 int Gap=FMath::Abs(Weight(0)-Weight(1));
 return Gap==0?30:Gap<=4?18:Gap<=8?8:0;
}
FString FVanLoad::Dispatch(FLife& State)
{
 if(Dispatched)return TEXT("本班已结算");
 if(Count!=6)return TEXT("请先装完六件货");
 FString Error=State.Apply(5,1);
 if(Error.IsEmpty()){State.Cash+=Bonus();Dispatched=true;}
 return Error;
}
int FVanLoad::Solution() const
{
 for(int Mask=1;Mask<63;Mask++){
  int W=0,N=0;
  for(int I=0;I<6;I++)if(Mask&(1<<I)){W+=Kg[I];N++;}
  if(N==3&&W==Target())return Mask;
 }
 return 0;
}
bool FVanLoad::Test()
{
 for(int Day=1;Day<=90;++Day)for(int Hour=17;Hour<=20;Hour++){
  FVanLoad V;V.Reset(Day,Hour);
  int Mask=V.Solution();
  FLife L;L.Day=Day;L.Hour=Hour;
  if(!Mask||V.Undo()||V.Dispatch(L).IsEmpty()||L.Hour!=Hour||L.Cash!=60)return false;
  for(int I=0;I<6;I++)if(!V.Put((Mask>>I)&1))return false;
  if(V.Bonus()!=30||V.Put(0)||!V.Undo()||!V.Put((Mask>>5)&1))return false;
  if(!V.Dispatch(L).IsEmpty()||V.Undo()||V.Dispatch(L).IsEmpty()||L.Cash!=165||L.Hour!=Hour+3||L.Energy!=66||L.Food!=55)return false;
 }
 FVanLoad V;V.Reset(1,19);
 for(int I=0;I<6;I++)V.Kg[I]=I+1;
 V.Kg[5]=9;
 for(int I=0;I<3;I++)V.Put(0);
 if(V.Put(0)||V.Count!=3)return false;
 for(int I=0;I<3;I++)V.Put(1);
 FLife L;L.Hour=21;
 if(!V.Dispatch(L).Len()||L.Cash!=60||V.Bonus()!=0)return false;
 L.Hour=20;L.Bond[5]=2;
 if(!V.Dispatch(L).IsEmpty()||L.Cash!=141||L.Hour!=23)return false;
 V.Kg[5]=3;if(V.Bonus()!=8)return false;
 V.Kg[5]=1;return V.Bonus()==18;
}
