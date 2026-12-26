#pragma once
#include "Life.h"

enum class ETeaStep : uint8 { Idle,Select,Carry,Roast,Pack };
struct FTeaShift
{
 ETeaStep Stage=ETeaStep::Idle;
 int Mode=0,Day=1,Hour=7,Round=0,Exact=0,Errors=0,Fee=0;
 float Heat=0;
 bool Clean=true;
 bool Active() const{return Stage!=ETeaStep::Idle;}
 static FString Cross(FLife& L);
 static FString CanWork(const FLife& L,int Type);
 FString Begin(const FLife& L,int Type);
 int Variety() const{return (Day+Hour+Round)%3;}
 int Low() const{return 38+15*Variety();}
 float Rate() const{return 21.f+3.f*Variety();}
 int Net() const{return Mode==2?91+20*Exact-Fee:Mode==1?68+5*Exact:0;}
 bool Select(int Which);
 bool Fire();
 void Tick(float Dt);
 bool Lift();
 bool Pack(FLife& L);
 static bool Test();
};
