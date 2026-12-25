#pragma once
#include "CoreMinimal.h"
#include "Life.h"

// Three parcels fit on each side. The live shift is transactional until Dispatch.
struct FVanLoad
{
 int Kg[6]={};
 int Rack[6]={};
 int Count=0;
 bool Dispatched=false;
 void Reset(int Day,int Hour);
 int OnSide(int Side) const;
 int Weight(int Side) const;
 bool Put(int Side);
 bool Undo();
 int Target() const;
 int Bonus() const;
 FString Dispatch(FLife& State);
 int Solution() const;
 static bool Test();
};
