#pragma once
#include "Life.h"

struct FMarketRoute
{
 static constexpr int Limit=120;
 static constexpr float Start=620;
 static constexpr float Stops[]={175,485,780,1040};
 int Dest[3]={},Count=0,Errors=0;
 bool Done[3]={},Active=false,OutOfTime=false;
 int Paid=-1;
 float Distance=0;
 int Minutes() const {return OutOfTime?Limit:FMath::Min(Limit,FMath::CeilToInt(Distance/16.f)+Count*8+Errors*5);}
 int Bonus() const {return Count<3?0:(Errors==0&&Minutes()<=105?18:10);}
 FString Begin(const FLife& Life);
 bool Deliver(int Place,int Card);
 bool Settle(FLife& Life);
 static bool Test();
};
