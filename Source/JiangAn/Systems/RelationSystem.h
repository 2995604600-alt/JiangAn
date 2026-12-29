#pragma once
#include "ItemSystem.h"

namespace JiangAn
{
struct FBond
{
    const FContact* Person=nullptr;
    int32 Respect=0, Close=0, Debt=0, Heart=0, Stage=0;
    int32 Last=0, ChatDay=0, Gained=0;
    int32 Score() const;
};

class FRelationSystem
{
public:
    FRelationSystem(FSaveGame& Save,FLifeSession& Session);
    const FBond* Get(FName Id) const { return Bonds.Find(Id); }
    int32 Count() const { return Bonds.Num(); }
    static bool Valid(const FSaveGame& S);
    bool Romantic(FName Id) const;
    int32 Friendship(FName Id) const;
    void Befriend(FName Id,int32 Gain);
    int32 Change(FName Id,int32 Axis,int32 Delta);
    FItemResult Chat(FName Id);
    FItemResult Help(FName Id);
    FItemResult NextEvent(FName Id,bool Accept);
    void OnDay();
    FItemResult Date(FName Id);
    FItemResult Propose(FName Id);
private:
    bool HeartEvent(FName Id,int32 Index);
    FSaveGame& State;
    FLifeSession& Life;
    TMap<FName, FBond> Bonds;
    void Persist(const FBond& B);
};
}
