#pragma once

#include "../Core/SaveSystem.h"
#include "../Data/Rows.h"

namespace JiangAn
{
class FLifeSession;

enum class ECounter { None, Noodles, Books, River, Outfit, Tools, Market, Supplies, Pharmacy, Cafe, Dining };
enum class EItemKind { Instant=1, Carry, Gear, Permit, Material };

struct FProduct
{
    std::string Key; // stable inventory key, e.g. C14.3
    const FItemRow* Row;
    FString Name, Detail;
    EItemKind Kind;
    ECounter Counter;
    int32 HalfHours;
    bool InBag() const { return Kind==EItemKind::Carry || Kind==EItemKind::Material; }
};

struct FItemResult
{
    bool Ok;
    FString Message;
    int32 Affinity = 0;
};

class FItemSystem
{
public:
    FItemSystem(FSaveGame& Save, FLifeSession& Session) : State(Save), Life(Session) {}
    static const std::vector<FProduct>& Products();
    static const FProduct* Find(const std::string& Key);
    static const std::vector<FProduct>& Keepsakes();
    static const std::vector<FProduct>& Crafted();
    static int32 Modifier(const FString& Effect,const FString& Prefix);
    static bool Valid(const FSaveGame& Save);
    static constexpr int32 StackLimit=9, BaseSize=8, MaxSize=12, UpgradePrice=80;

    int32 Count(const std::string& Key) const;
    int32 Used() const;
    int32 Capacity() const;
    bool Equipped(const std::string& Key) const;
    int32 Price(const FProduct& Product) const;
    int32 ExpansionPrice() const;
    bool Expanded() const;
    FItemResult Expand();
    FItemResult CanBuy(const std::string& Key, ECounter Where) const;
    FItemResult Buy(const std::string& Key, ECounter Where);
    FItemResult Take(const std::string& Key);
    FItemResult Use(const std::string& Key, bool Outdoors, bool AtChen=false);
    FItemResult Discard(const std::string& Key);
    bool HasPermit(const std::string& Key) const;
    bool Redeem(const std::string& Key);
    int32 ToolIncome(const FString& Task, int32 Base) const;
    double WalkSpeed() const;
    int32 CarryCost(int32 Base) const;
    int32 CarryBonus() const;
    static constexpr int32 LockerCapacity=30;
    int32 Stored(const std::string& Key,int32 Room=0) const;
    int32 LockerUsed(int32 Room=0) const;
    FItemResult Transfer(const std::string& Key,bool Deposit,int32 Room=0);
    void ExpireLease();

private:
    friend class FHomeSystem;
    FSaveGame& State;
    FLifeSession& Life;
    FItemResult CanTake(const FProduct& Item) const;
    FItemResult Toggle(const FProduct& Item);
    void Remove(const std::string& Key);
    void ApplyStats(const FProduct& Item);
};
}
