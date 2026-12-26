#pragma once
#include "Life.h"

struct FPumpBoard
{
 int Rot[9]={},Solution[9]={},Reach[9]={};
 bool Bent[9]={};
 int Cursor=0,Moves=0,Ideal=0,Flow=0,Day=0,Hour=0;
 int Last=-1,Spin=0;
 float Remain=0;
 bool Active=false,Demo=false,Connected=false,Hint=false;
 void Arrange(const FLife& L);
 FString Start(const FLife& L,bool Trial);
 int Ports(int I,int Angle) const;
 void Trace();
 void Turn(int Dir);
 void Advance(float Dt);
 int Wage() const{return !Hint&&Moves<=Ideal+2?54:38;}
 bool Finish(FLife& L);
 static bool Test();
};
