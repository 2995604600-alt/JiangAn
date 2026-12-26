#pragma once
#include "Life.h"

enum class ELiftPhase : uint8 { Idle, Seek, Lower, Raise };
struct FFreight
{
 ELiftPhase Phase=ELiftPhase::Idle;
 FVector2D Rail={-365,153},Velocity={0,0},Swing={0,0},Drift={0,0};
 float Z=179;
 int Type=0,Day=0,Hour=0,Count=0,Stars=0,Errors=0;
 bool Demo=false,Loaded=false,Auto=false,Precise=true;
 bool Active() const{return Phase!=ELiftPhase::Idle;}
 static int Cost(int T){return T==2?52:T==1?25:0;}
 static int Bonus(int T){return 6+6*T;}
 static int Sale(int D,int H,int T){return 57+Cost(T)+((D+H/2)%3==T?13:0)+(D%3==0?(T==2?-15:7):0);}
 static int Income(int D,int H,int T,int StarsCount){return Sale(D,H,T)-Cost(T)+StarsCount*Bonus(T);}
 int Net() const{return Income(Day,Hour,Type,Stars);}
 static FVector2D Pad(bool East,int Index){return {East?296.:-296.,Index?-96.:134.};}
 int Lane(int Index) const{return Index^((Day+Hour+Type)&1);}
 FVector2D Target() const{return Pad(Loaded,Loaded?Lane(Count):Count);}
 FVector2D Hook() const{return Rail+Swing;}
 bool Aligned() const;
 bool Engage();
 FString Begin(const FLife& L,int Kind,bool Preview);
 void Guide();
 bool Step(float Dt,FVector2D Input,bool Brake,FLife& L);
 static bool Test();
};
struct FQuayFavor
{
 int Owner=-1,Kind=0;
 bool Demo=false,Ready=false,Closed=false;
 int Goal() const{return Owner==4?2:1;}
 int Tip() const{return Demo?0:Owner==4?22:12;}
 FString Start(const FLife& L,int Who,bool Trial);
 bool Deliver(const FFreight& J);
 bool Pay(FLife& L,int Who);
 FString Hint() const;
 static bool Test();
};
