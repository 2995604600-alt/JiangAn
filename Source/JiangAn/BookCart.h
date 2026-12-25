#pragma once
#include "Life.h"

struct FBookCart
{
 int Round=0,Matches=0,Mask=0;
 int Visitors[3]={},Options[3][3]={};
 bool Active=false;
 FString Begin(const FLife& Life);
 bool Serve(FLife& Life,int Choice);
 int Patron() const {return Visitors[Round]%6;}
 const TCHAR* Request() const;
 const TCHAR* Title(int Card) const;
 int Wage() const {return 24+12*Matches;}
 static bool Test();
};
