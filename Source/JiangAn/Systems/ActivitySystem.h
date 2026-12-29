#pragma once

#include "ItemSystem.h"

namespace JiangAn
{
enum class EActivity { Cook, Farm, Fish, Gather, Fix };

enum class EPierDeal { Ticket, Rod, Bait, Sell };

struct FPierStatus
{
    bool Ticket, Rented, OldRod;
    int32 Bait, Chance;
};

struct FPlot
{
    int32 Seed=0, Growth=0, Dry=0;
    bool Watered=false;
};

class FActivitySystem
{
public:
    FActivitySystem(FSaveGame& Save,FLifeSession& Session) : State(Save), Life(Session) {}
    static const FGameplayRow& Line(EActivity Type);
    static bool Valid(const FSaveGame& Save);
    static int32 Plots(int32 Room);
    static FString Effects(const FActivityOption& A);
    FPlot Plot(int32 Room,int32 Slot) const;
    int32 Income(const FActivityOption& A) const;
    int32 FishCount() const;
    FPierStatus PierStatus() const;
    FItemResult Trade(EPierDeal Deal,int32 FishId=0);
    FItemResult Reel(bool Shrimp,int32 Pointer);
    void SeedFishing(int32 Seed);
    FItemResult Perform(EActivity Type,int32 Pick,int32 Room=0,int32 Slot=1);
    FItemResult Consume(const std::string& Key);
    void OnDay();
private:
    FItemResult CastLine(int32 Pick,bool East,int32 Pointer);
    FSaveGame& State;
    FLifeSession& Life;
};
}
