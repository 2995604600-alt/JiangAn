#include "AssetSystem.h"
#include "LifeSession.h"
#include "../Core/DataTable.h"
#include <algorithm>

namespace JiangAn
{
namespace
{
constexpr const char* Residence="r3.residence";
constexpr const char* RestDay="r3.rest";
std::string Property(int32 Room)
{
    return "r3.house."+std::to_string(Room)+".";
}
int32 ReadAsset(const FSaveGame& S,const std::string& Key)
{
    const auto It=S.Assets.find(Key);
    return It==S.Assets.end()?0:It->second;
}
int32 Period() { return FDataTable::Get().Rules().RentDays; }
}

const FHouseRow* FAssetSystem::House(int32 Room)
{
    static const FName Names[]={TEXT("H1"),TEXT("H2"),TEXT("H3")};
    if (Room<First || Room>Last) return nullptr;
    const auto* Row=FDataTable::Get().FindHouse(Names[Room-First]);
    if (!Row || Row->Room.Get(TEXT(""))!=FString::Printf(TEXT("room%d"),Room)) return nullptr;
    return Row;
}

FContract FAssetSystem::Contract(int32 Room) const
{
    FContract Info;
    Info.Row=House(Room);
    if (!Info.Row) return Info;
    const auto Prefix=Property(Room);
    Info.Bought=ReadAsset(State,Prefix+"day");
    if (!Info.Bought) return Info;
    Info.Full=ReadAsset(State,Prefix+"full")!=0;
    Info.Let=ReadAsset(State,Prefix+"let")!=0;
    Info.Occupied=Current()==Room;
    Info.Paid=ReadAsset(State,Prefix+"paid");
    if (!Info.Full && Info.Paid<Info.Row->Months)
    {
        Info.Next=Info.Bought+(Info.Paid+1)*Period();
        const auto Matured=std::min(Info.Row->Months,(State.Meta.Day-Info.Bought)/Period());
        Info.Due=std::max(0,Matured-Info.Paid);
    }
    return Info;
}

bool FAssetSystem::LeaseActive() const { return State.Meta.Day<=State.Progress.RentUntil; }

int32 FAssetSystem::Current() const
{
    const int32 Room=ReadAsset(State,Residence);
    if (Room) return Room;
    return LeaseActive()?0:-1;
}

bool FAssetSystem::CanEnter(int32 Room) const
{
    if (!Room) return LeaseActive();
    const auto C=Contract(Room);
    return C.Bought && !C.Let;
}

bool FAssetSystem::Rent()
{
    if (Current()>0 || !Life.Economy.Rent()) return false;
    if (!Life.Items.Count("V01")) Life.Items.Take("V01");
    return true;
}

bool FAssetSystem::Buy(int32 Room,bool Full)
{
    const auto C=Contract(Room);
    if (!C.Row || C.Bought || State.Progress.Reputation[1]<RequiredRep) return false;
    const int32 Cost=Full?C.Row->Full:C.Row->Downpay;
    if (!Life.Economy.Spend(Cost)) return false;
    const auto Key=Property(Room);
    State.Assets[Key+"day"]=State.Meta.Day;
    if (Full) State.Assets[Key+"full"]=1;
    if (!Life.Items.Count("V03")) Life.Items.Take("V03");
    Life.Story.Notify();
    Life.Events.Publish(EGameEvent::HousePurchased,{C.Row->Id,Cost,State.Meta.Day,State.Meta.Hour});
    return true;
}

bool FAssetSystem::MoveIn(int32 Room)
{
    if (!CanEnter(Room) || Current()==Room) return false;
    if (Life.Home.Invited()) return false;
    if (Room) State.Assets[Residence]=Room;
    else State.Assets.erase(Residence);
    return true;
}

bool FAssetSystem::MoveOut()
{
    if (Current()<=0 || Life.Home.Invited()) return false;
    State.Assets.erase(Residence);
    return true;
}

bool FAssetSystem::CanRest(int32 Room) const
{
    return CanEnter(Room) && Current()==Room && ReadAsset(State,RestDay)!=State.Meta.Day &&
        (FCalendar::LastHour-State.Meta.Hour)*2-State.Progress.HalfHour>=2;
}

bool FAssetSystem::Rest(int32 Room)
{
    if (!CanRest(Room) || !Life.AdvanceHalfHours(2)) return false;
    State.Assets[RestDay]=State.Meta.Day;
    Life.Vitals.Adjust(EStatKind::Stamina,20);
    Life.Vitals.Adjust(EStatKind::Hunger,10);
    Life.Vitals.Adjust(EStatKind::Mood,Life.Home.Bonus(Room,11));
    return true;
}

bool FAssetSystem::Pay(int32 Room)
{
    const auto C=Contract(Room);
    if (!C.Due || !Life.Economy.Spend(C.Row->Monthly)) return false;
    State.Assets[Property(Room)+"paid"]=C.Paid+1;
    return true;
}

bool FAssetSystem::SetLet(int32 Room,bool Let)
{
    const auto C=Contract(Room);
    if (!C.Bought || C.Occupied || Let==C.Let) return false;
    const auto Key=Property(Room)+"let";
    if (Let) State.Assets[Key]=1;
    else State.Assets.erase(Key);
    return true;
}

void FAssetSystem::OnDay()
{
    Bill={};
    if (!LeaseActive()) Life.Items.ExpireLease();
    // Rent is monthly. Carry each unit's remainder through vacancies and saves.
    for (int32 Room=First;Room<=Last;++Room)
    {
        const auto C=Contract(Room);
        if (!C.Let) continue;
        const auto Key=Property(Room)+"remainder";
        const int32 Amount=ReadAsset(State,Key)+C.Row->Rent;
        Bill.Rent+=Amount/Period();
        if (Amount%Period()) State.Assets[Key]=Amount%Period();
        else State.Assets.erase(Key);
    }
    Bill.Rent=std::min(Bill.Rent,1000000000-State.Economy.Cash);
    State.Economy.Cash+=Bill.Rent;
    // Apply rent first; keep the original schedule even if a payment is late.
    for (int32 Room=First;Room<=Last;++Room)
    {
        const auto C=Contract(Room);
        for (int32 I=0;I<C.Due;++I)
        {
            if (!Pay(Room)) { Bill.Outstanding+=C.Due-I; break; }
            Bill.Payments+=C.Row->Monthly;
        }
    }
    TravelDay();
}

bool FAssetSystem::Valid(const FSaveGame& Save)
{
    if (!ValidTravel(Save)) return false;
    const int32 Home=ReadAsset(Save,Residence);
    if ((Home && !House(Home)) || ReadAsset(Save,RestDay)>Save.Meta.Day) return false;
    bool HasProperty=false;
    for (int32 Room=First;Room<=Last;++Room)
    {
        const auto* Row=House(Room);
        if (!Row) return false;
        const auto Key=Property(Room);
        const auto Day=ReadAsset(Save,Key+"day");
        const auto Full=ReadAsset(Save,Key+"full");
        const auto Let=ReadAsset(Save,Key+"let");
        const auto Paid=ReadAsset(Save,Key+"paid");
        const auto Remainder=ReadAsset(Save,Key+"remainder");
        if (!Day && (Full || Let || Paid || Remainder || Home==Room)) return false;
        if (Day<0 || Day>Save.Meta.Day || Full>1 || Let>1 || Remainder>=Period() ||
            (Let && Home==Room) || (Full && Paid) || Paid>Row->Months ||
            Paid>(Save.Meta.Day-Day)/Period()) return false;
        HasProperty|=Day!=0;
    }
    return !HasProperty || Save.Inventory.count("r3.bag.V03")!=0;
}
}
