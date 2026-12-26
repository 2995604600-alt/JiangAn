#pragma once
#include "Life.h"

enum class ESocketStep : uint8 {Idle,Walk,Select,Attach,Ready,Pull,Rewind,Inspect};
struct FFitting
{
 ESocketStep Step=ESocketStep::Idle;
 int Day=1,Hour=7,Client=0,Done=0,Mark=0,Errors=0;
 int Socket=-1,Last=-1;
 float Force=0,Elapsed=0;
 bool Demo=false,Urgent=false,Helper=false,Clean=true,WaitRelease=false;
 bool Paired=false;
 static bool Match(const FLife& L){
  const auto& F=L.Freight;
  return F.Trips>0&&F.Type==0&&F.Day==L.Day&&F.Hour==L.Hour;
 }
 int Extra() const{return Paired?10:0;}
 bool Active() const{return Step!=ESocketStep::Idle;}
 int Next() const;
 int Goal() const{return 39+((Day%100*7+Hour*11+Client*5+Done*29)%42);}
 int Tolerance() const{return Urgent?5:9;}
 float Speed() const{return Urgent?62.f:46.f;}
 bool Inside() const{return FMath::Abs(Force-Goal())<=Tolerance();}
 int Deposit() const{return Urgent?22:0;}
 int Wage() const{return (Urgent?82:68)+(Urgent?8:5)*Mark-(Errors?Deposit():0)+Extra();}
 bool Lit(int I) const;
 FString Start(const FLife& L,bool Trial,bool Express);
 void Arrive();
 bool Choose(int I);
 void Help();
 void Advance(float Dt,bool Pulling);
 bool Collect(FLife& L);
 static bool Test();
};
