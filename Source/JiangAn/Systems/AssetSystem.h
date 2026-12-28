#pragma once

#include "../Core/SaveSystem.h"
#include "../Data/Rows.h"

namespace JiangAn
{
class FLifeSession;

// B14 is the rental desk (0). Owned units are indexed by stable room numbers.
struct FContract
{
    const FHouseRow* Row=nullptr;
    int32 Bought=0, Paid=0, Due=0, Next=0;
    bool Full=false, Let=false, Occupied=false;
};

struct FHomeBill
{
    int32 Rent=0, Payments=0, Outstanding=0;
};

class FAssetSystem
{
public:
    static constexpr int32 RequiredRep=3, First=27, Last=29;
    FAssetSystem(FSaveGame& Save, FLifeSession& Session) : State(Save), Life(Session) {}
    static const FHouseRow* House(int32 Room);
    static bool Valid(const FSaveGame& Save);
    FContract Contract(int32 Room) const;
    bool LeaseActive() const;
    int32 Current() const;
    bool CanEnter(int32 Room) const;
    bool CanRest(int32 Room) const;
    bool Rent();
    bool Buy(int32 Room,bool Full);
    bool MoveIn(int32 Room);
    bool MoveOut();
    bool SetLet(int32 Room,bool Let);
    bool Rest(int32 Room);
    bool Pay(int32 Room);
    const FHomeBill& LastBill() const { return Bill; }
private:
    friend class FLifeSession;
    void OnDay();
    FHomeBill Bill;
    FSaveGame& State;
    FLifeSession& Life;
};
}
