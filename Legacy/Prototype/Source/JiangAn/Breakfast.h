#pragma once
#include "Life.h"

enum class ESoupStep : uint8 { Idle, Wrap, Stove, Season, Serve };

struct FBreakfast
{
 ESoupStep Step=ESoupStep::Idle;
 int Round=0, Perfect=0, Mistakes=0, Day=0, Hour=0;
 bool Own=false, Clean=true, Started=false;
 float Heat=0, Simmer=0;
 int Guest() const {return (Day+2*Hour+Round*5)%6;}
 int Filling() const {return (Day+Hour+Round)%3;}
 int Garnish() const {return (2*Day+Hour+Round*2)%3;}
 float Low() const {return .48f+.055f*Filling();}
 float High() const {return Low()+.22f;}
 bool Active() const {return Step!=ESoupStep::Idle;}
 int Gross() const {return Own?15*Round+14*Perfect:38+4*Perfect;}
 int Cost() const {return Own?24:0;}
 int Net() const {return Gross()-Cost();}
 FString Begin(const FLife& L,bool Self);
 bool Pick(int Id);
 void Cook(float Dt,bool Fire);
 bool Serve(FLife& L);
 static bool Test();
};

