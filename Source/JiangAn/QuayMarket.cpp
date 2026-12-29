#include "RiverMode.h"
#include "QuayStops.h"

using namespace Quay;

bool AQuayWalker::Browsing() const
{
    return Panel==EQuayPanel::Bag || Panel==EQuayPanel::Shop || Panel==EQuayPanel::Catalog || Panel==EQuayPanel::Locker;
}

JiangAn::ECounter AQuayWalker::Counter() const
{
    using C=JiangAn::ECounter;
    switch (Nearby())
    {
    case Noodles: return C::Noodles;
    case Books: return C::Books;
    case Park: return C::River;
    case Bazaar:
    {
        constexpr C Counters[]={C::Outfit,C::Tools,C::Market,C::Supplies,C::Pharmacy,C::Cafe,C::Dining};
        if (Category>=0 && Category<UE_ARRAY_COUNT(Counters)) return Counters[Category];
        break;
    }
    }
    return C::None;
}

void AQuayWalker::RefreshGoods()
{
    using namespace JiangAn;
    Listings.Reset();
    bConfirmDrop=false;
    const bool Bag=Panel==EQuayPanel::Bag, Shop=Panel==EQuayPanel::Shop;
    const bool Locker=Panel==EQuayPanel::Locker;
    const auto Desk=Counter();
    const int Unit=IsHome(Room)?UnitOf(Room):0;
    for (const auto* List : {&FItemSystem::Products(),&FItemSystem::Keepsakes(),&FItemSystem::Crafted()})
    {
      if (!Bag && !Locker && List!=&FItemSystem::Products()) continue;
      for (const auto& Item:*List)
      {
        if (Shop && (Desk==ECounter::None || Item.Counter!=Desk)) continue;
        if ((!Shop || Nearby()!=Bazaar) && Category && int32(Item.Kind)!=Category) continue;
        if (Locker && !Item.InBag()) continue;
        const auto Qty=Locker && bWithdraw?Life->Items.Stored(Item.Key,Unit):Life->Items.Count(Item.Key);
        if ((Locker || Bag) && !Qty) continue;
        if ((Bag || Locker) && Item.InBag())
        {
            for (int32 N=Qty;N>0;N-=FItemSystem::StackLimit)
                Listings.Add({&Item,FMath::Min(N,FItemSystem::StackLimit)});
        }
        else Listings.Add({&Item,Qty});
      }
    }
    Cursor=FMath::Clamp(Cursor,0,FMath::Max(0,Listings.Num()-1));
}

void AQuayWalker::Trade(EQuayAction Action,int32 Index)
{
    using A=EQuayAction;
    using P=EQuayPanel;
    using C=JiangAn::ECounter;
    auto& Items=Life->Items;
    if (Action==A::Bag || Action==A::Catalog || Action==A::Shop)
    {
        if (Action==A::Shop && (Counter()==C::None && Nearby()!=Bazaar)) return;
        if (Action==A::Shop && Life->Snapshot().Meta.Hour>=23) { Inform(TEXT("今天已打烊")); return; }
        Category=Cursor=0;
        NoticeTime=0;
        Show(Action==A::Shop?P::Shop:Action==A::Bag?P::Bag:P::Catalog);
        RefreshGoods();
        return;
    }
    if (!Browsing()) return;
    if (Action==A::Category)
    {
        Category=Index;
        Cursor=0;
        RefreshGoods();
        return;
    }
    if (Action==A::Page || Action==A::Pick)
    {
        const auto Pick=Action==A::Pick?Index:(Cursor/12+Index)*12;
        if (Listings.IsValidIndex(Pick)) Cursor=Pick;
        bConfirmDrop=false;
        return;
    }
    if (Action==A::Expand)
    {
        if (Panel==P::Shop && Counter()==C::Market) Inform(Items.Expand().Message);
        RefreshGoods();
        return;
    }
    if (!Listings.IsValidIndex(Cursor)) return;
    const auto& Product=*Listings[Cursor].Product;
    const auto& Key=Product.Key;
    if (Action==A::Transact && Panel==P::Locker && Nearby()==Inn)
        Inform(Items.Transfer(Key,!bWithdraw,IsHome(Room)?UnitOf(Room):0).Message);
    else if (Action==A::Drop && Panel==P::Bag && Product.InBag())
    {
        if (!bConfirmDrop) { bConfirmDrop=true; return; }
        Inform(Items.Discard(Key).Message);
    }
    else if (Action==A::Transact && Panel==P::Shop)
        Inform(Items.Buy(Key,Counter()).Message);
    else if (Action==A::Transact && Panel==P::Bag && !bConfirmDrop)
    {
        const auto Result=Items.Use(Key,!IsBuilding(Room),Nearby()==Chen && Life->Snapshot().Meta.Hour<23);
        if (Result.Ok && IsHome(Room) && (Key=="C07" || Key=="C08"))
            Life->Vitals.Adjust(JiangAn::EStatKind::Mood,Life->Home.Bonus(UnitOf(Room),2));
        Bond=FMath::Min(100,Bond+Result.Affinity);
        if (Result.Ok && Result.Affinity) Life->Relations.Change(TEXT("chen"),1,Result.Affinity);
        if (Result.Ok && Product.Row->Id==FName(TEXT("C14"))) Record(Result.Message);
        else Inform(Result.Message);
    }
    RefreshGoods();
}
