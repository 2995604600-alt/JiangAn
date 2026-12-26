#pragma once
#include "Life.h"

enum class EPierWork : uint8 { Idle,Inspect,Transfer,Boarding };
struct FCrossing
{
 EPierWork Stage=EPierWork::Idle;
 int Mode=0,Day=0,Hour=0,Round=0,Exact=0,Errors=0,Fee=0,Base=0;
 bool Clean=true;
 bool Active() const{return Stage!=EPierWork::Idle;}
 int Rider(int K) const{return (Day+Hour+5*K)%6;}
 int Gate(int K) const{return (2*Day+Hour+2*K)%3;}
 int Ticket() const{return 20*Gate(Round)+1+(Day*5+Hour+Round*7)%20;}
 int Problem() const{return (Day+Hour+Round)%3;}
 int Trip() const{return 1+(Day+Hour)%9;}
 int PrintedDay() const{return Day+int(Problem()==1);}
 int PrintedTrip() const{return Problem()==2?Trip()%9+1:Trip();}
 int Net() const{return Mode?Base-Fee+Exact*(Mode==1?4:14):0;}
 FString Start(const FLife& Life,int Type);
 bool Inspect(int Choice);
 bool OpenGate(int GateId);
 bool Aboard(FLife& Life);
 static bool Test();
};
