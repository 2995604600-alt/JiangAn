#pragma once
#include "ItemSystem.h"

namespace JiangAn
{
struct FExhibit
{
    std::string Key;
    const FDisplayRow* Row;
    int32 Carrier;
};

// Keys and slot numbers are stable across saves. Furniture 21 is the loft's
// additional copy of F16. Each residence owns its own fittings and locker.
class FHomeSystem
{
public:
    FHomeSystem(FSaveGame& Save, FLifeSession& Session) : State(Save), Life(Session) {}
    static const FRenovationRow& Tier(int32 Level);
    static const FFurnitureRow* Piece(int32 Id);
    static const FExhibit* Exhibit(int32 Code);
    static const FVisitorRow* Review(int32 Id);
    static bool Valid(const FSaveGame& Save);
    static int32 LockerSize(const FSaveGame& Save,int32 Room);
    static int32 MaxSlots(int32 Room);
    static constexpr int32 LastCode=28;
    int32 Level(int32 Room) const;
    int32 Style(int32 Room) const;
    int32 Status(int32 Room,int32 Id) const;
    bool Placed(int32 Room,int32 Id) const { return Status(Room,Id)==2; }
    int32 Slots(int32 Room) const;
    int32 At(int32 Room,int32 Slot) const;
    int32 Shown(int32 Room) const;
    bool Awarded(int32 Code) const;
    int32 DailyMood(int32 Room) const;
    int32 DisplayMood(int32 Room) const;
    int32 Bonus(int32 Room,int32 Id) const;
    bool Kitchen(int32 Room) const { return Level(Room)>=2 && Placed(Room,4); }
    int32 FoodLife(int32 Room) const;
    FItemResult Upgrade(int32 Room,int32 Target);
    bool ChooseStyle(int32 Room,int32 Choice);
    FItemResult Buy(int32 Room,int32 Id);
    FItemResult Arrange(int32 Room,int32 Id,bool Place);
    FItemResult Display(int32 Room,int32 Code,int32 Slot);
    FItemResult Collect(int32 Room,int32 Slot);
    void Enter(int32 Room);
    void Sleep(int32 Room);
    int32 Friendship() const;
    int32 Invited() const;
    int32 VisitToday() const;
    int32 Rating(int32 Room) const;
    FItemResult Invite();
    FItemResult Dine(FName Guest=FName(TEXT("chen")));
    FItemResult Photograph(int32 Theme);
    int32 Showing(int32 Hour,int32 Hall) const;
    FItemResult Watch(int32 Hour,int32 Hall);
private:
    friend class FLifeSession;
    friend class FRelationSystem;
    void OnDay();
    int32 AddFriendship(int32 Delta);
    FSaveGame& State;
    FLifeSession& Life;
};
}
