#pragma once
#include "Life.h"

enum class EProduce : uint8 { Idle, Pick, Carry, Weigh, Deliver };

struct FOrchard
{
 EProduce Stage=EProduce::Idle;
 int Day=0,Hour=0,Round=0,Count=0,Grade[5]={};
 int Accurate=0,Happy=0,Fee=0;
 int Buyer[3]={},Sold[3]={},Sizes[3][5]={};
 bool Retail=false,First=false;
 bool Active() const{return Stage!=EProduce::Idle;}
 int Fruit() const{return (Day+Hour+Round)%3;}
 int Shopper() const{return (Day+Hour+5*Round)%6;}
 int Needed() const{return 3+(Day+2*Hour+Round)%3;}
 int Unit() const{return 40+Fruit()*10;}
 int Target() const{return Unit()*(3*Needed()+(Day+Hour+2*Round)%5-2);}
 int Grams() const;
 static int Loss(const FLife& L){return (L.Hour<11?0:L.Hour<15?6:12)+(L.Day%3==0?4:0);}
 int Revenue() const{return Retail?28*Round+12*Accurate:58+4*Accurate;}
 int Net() const{return Revenue()-Fee;}
 FString Begin(const FLife& L,bool Own);
 bool Pick(int Size);
 bool Undo();
 bool Place();
 bool Resize(int Direction);
 bool Seal();
 bool Deliver(FLife& L);
 static bool Test();
};
