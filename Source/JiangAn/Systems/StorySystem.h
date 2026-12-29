#pragma once
#include "ItemSystem.h"

namespace JiangAn
{
// JA9 Story.Story retains the 18 original ferry steps. New flags are scoped to the slot.
enum class EEnding { None, Home, Letter, Shop, Fame, Visitor, Couple, Leave };

class FStorySystem
{
public:
    FStorySystem(FSaveGame& Save,FLifeSession& Session):State(Save),Life(Session) {}
    static bool Valid(const FSaveGame& S);
    void DockWork();
    void Meal(FName Product);
    void Rest();
    void RiverWalk();
    void EastWork();
    int32 Chapter() const;
    bool OwnsHome() const;
    bool NextRun(FSaveGame& Out) const;
    FItemResult Cross(int32 Mode);
    FItemResult Market(int32 Action);
    FItemResult Explore();
    int32 EastStep() const;
    void EastCatch();
    void Work(FName Type);
    FItemResult Lookout();
    void Discover(FName Item);
    int32 AlbumCount() const;
    int32 HiddenStop(int32 Line) const;
    FItemResult Hidden(int32 Line,int32 Stop);
    void Notify();
    bool Prompt() const;
    void Acknowledge();
    void OnDay();
    int32 Flag(const char* Key) const;
    int32 Target() const;
    FString Objective() const;
    FItemResult Advance(int32 Place,int32 Choice=0);
    EEnding Ending() const;
    bool Available(EEnding Which) const;
    bool Enter(EEnding Which,bool Confirmed);
    bool Reminder() const;
    void Defer();
private:
    void AwardScene();
    FSaveGame& State;
    FLifeSession& Life;
};
}
