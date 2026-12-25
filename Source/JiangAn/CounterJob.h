#pragma once
#include "Life.h"

enum class ECounterStep : uint8 { Idle, Interview, Estimate, Collect, Tune, Return };
struct FCounterJob
{
 ECounterStep Step=ECounterStep::Idle;
 int Client=-1,Issue=-1,Answer=-1,Rate=-1,Round=0,Misses=0;
 float Needle=0,Elapsed=0;
 bool Pressed=false;
 bool Active() const {return Step!=ECounterStep::Idle;}
 FString Begin(const FLife& Life);
 FString Quote(const FLife& Life,int Choice);
 FString Finish(FLife& Life);
 bool Tick(float Dt,bool Close,bool Tap,bool Held,int Choice);
 int Link() const {return (Client+Round+(Round==3?1:0))%3;}
 float Center() const {return Round==0?.26f:.72f;}
 static bool Test();
private:
 FString Pay(FLife& Life) const;
};
