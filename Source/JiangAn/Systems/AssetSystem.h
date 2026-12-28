#pragma once

#include "../Core/SaveSystem.h"
#include "../Data/Rows.h"
#include "ItemSystem.h"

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

struct FCarState
{
    const FCarRow* Row=nullptr;
    int32 Id=0, Distance=0, Lane=0, Fees=0, RepairDay=0, Cargo=0, Heading=1;
    int32 Capacity() const;
    bool Ready(int32 Day) const { return Row && !Fees && RepairDay!=Day; }
};

struct FPetState
{
    const FPetRow* Row=nullptr;
    int32 Id=0, Trust=0, Food=0, Mood=0, Missed=0, Pats=0;
    bool Fed=false, Played=false, Following=false;
    int32 FeedPrice() const;
    int32 DailyMood() const;
    bool Outside(int32 Hour,bool Rain,bool Indoor,bool Driving) const;
};
enum class EPetCare { Pat, Feed, Play, Follow };

struct FHomeBill
{
    int32 Rent=0, Payments=0, Outstanding=0;
    int32 CarFee=0, Found=0, CompanionMood=0, Affinity=0;
    bool LostPet=false;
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
    static constexpr int32 RoadLength=10580, LaneLimit=146, ParkingRadius=150;
    static const FCarRow* Model(int32 Id);
    static const FPetRow* Breed(int32 Id);
    FCarState Car() const;
    FPetState Pet() const;
    FItemResult BuyCar(int32 Id);
    FItemResult SellCar();
    FItemResult PayFees();
    bool Park(int32 Distance,int32 Lane,int32 Heading);
    bool Crash();
    FItemResult LoadCargo(int32 Count);
    FItemResult Deliver();
    FItemResult BuyPet(int32 Id);
    FItemResult Rehome();
    FItemResult Care(EPetCare Action);
    bool Met(int32 Id) const;
    double Pace(bool Driving,bool Ramp,bool Rain=false,bool Indoor=false) const;
    int32 DeliveryTime(int32 HalfHours) const;
    const FHomeBill& LastBill() const { return Bill; }
private:
    friend class FLifeSession;
    void OnDay();
    void TravelDay();
    static bool ValidTravel(const FSaveGame& S);
    FHomeBill Bill;
    FSaveGame& State;
    FLifeSession& Life;
};
}
