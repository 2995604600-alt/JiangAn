#include "ItemSystem.h"
#include "LifeSession.h"
#include "../Core/DataTable.h"
#include <algorithm>
#include <charconv>

namespace JiangAn
{
namespace
{
using K=EItemKind;
using C=ECounter;
FItemResult No(const FString& Reason) { return {false,Reason}; }
FItemResult Yes(const FString& Note) { return {true,Note}; }

std::string Bytes(const FString& S) { return TCHAR_TO_UTF8(*S); }

int32 Value(const std::map<std::string,int32>& Entries,const std::string& Key)
{
    const auto It=Entries.find(Key);
    return It==Entries.end()?0:It->second;
}

C CounterFor(const FItemRow& Row,const std::string& Id)
{
    if (Row.Kind==TEXT("material")) return C::Supplies;
    if (Id=="I25") return C::Market;
    if (Id=="V07") return C::River;
    if (Id=="V10" || Id=="V08") return C::Market;
    if (Row.Shop==TEXT("B01")) return C::Noodles;
    if (Row.Shop==TEXT("B11")) return C::Books;
    if (Row.Shop==TEXT("B04")) return C::Outfit;
    if (Row.Shop==TEXT("B12")) return C::Tools;
    if (Row.Shop==TEXT("S19") && Id!="I19") return C::Pharmacy;
    if (Row.Shop==TEXT("S26")) return C::Cafe;
    if (Row.Shop==TEXT("S22")) return C::Dining;
    return C::None; // No checkout for unavailable venues or story awards.
}

std::vector<FProduct> BuildProducts()
{
    std::vector<FProduct> Result;
    const auto& Table=FDataTable::Get();
    for (const auto& Id:Table.ItemIds())
    {
        const auto* R=Table.FindItem(Id);
        const auto Key=Bytes(Id.ToString());
        const auto Kind=R->Kind==TEXT("instant")?K::Instant:R->Kind==TEXT("carried")?K::Carry:
            R->Kind==TEXT("equipped")?K::Gear:R->Kind==TEXT("voucher")?K::Permit:K::Material;
        const auto Counter=CounterFor(*R,Key);
        const int32 Time=Kind!=K::Instant?0:(Key=="I16" || Key=="I25")?2:1;
        auto Add=[&](const FString& Name,const FString& Detail,int32 Variant=0)
        {
            Result.push_back({Variant?Key+"."+std::to_string(Variant):Key,R,Name,Detail,Kind,Counter,Time});
        };
        if (Key=="C14")
        {
            Add(TEXT("江岸旧事"),TEXT("读完解锁隐藏剧情"),1);
            Add(TEXT("果树栽培"),TEXT("读完种植产量 +1"),2);
            Add(TEXT("江鱼图鉴"),TEXT("读完钓鱼成功率 +10%"),3);
            Add(TEXT("修车入门"),TEXT("读完修理收入 +5"),4);
        }
        else if (Key=="C15")
        {
            int32 Number=0;
            for (const auto* Flower:{TEXT("山茶"),TEXT("桂花"),TEXT("栀子"),TEXT("茉莉"),TEXT("菊花"),TEXT("月季")})
                Add(Flower,TEXT("可自留或送人，")+R->Effect,++Number);
        }
        else
        {
            FString Detail=R->Effect;
            if (Kind==K::Material) Detail=R->Use;
            if (Kind==K::Gear) Detail=R->Slot+TEXT("  ·  ")+Detail;
            if (Kind==K::Carry) Detail=R->UseWhen+TEXT("  ·  ")+Detail;
            if (Key=="V06") Detail=TEXT("书局累计消费满 50 元获赠");
            Add(R->Name,Detail);
        }
    }
    return Result;
}

const std::string BagKey="r3.bag.", WornKey="r3.worn.", LockerKey="r3.locker.";
std::string Locker(int32 Room)
{
    return Room?"r3.cab."+std::to_string(Room)+".":LockerKey;
}
int32 Limit(const FSaveGame& S)
{
    if (S.Assets.count("r3.expanded")) return FItemSystem::MaxSize;
    return FItemSystem::BaseSize+(S.Assets.count(WornKey+"E12")?
        FItemSystem::Modifier(FItemSystem::Find("E12")->Row->Effect,TEXT("背包+")):0);
}

int64 Occupied(const FSaveGame& S,const std::string& Prefix=BagKey)
{
    int64 Slots=0;
    for (const auto& Pair:S.Inventory)
        if (Pair.first.rfind(Prefix,0)==0)
        {
            const auto* Item=FItemSystem::Find(Pair.first.substr(Prefix.size()));
            if (Item && Item->InBag()) Slots+=1+(Pair.second-1)/FItemSystem::StackLimit;
        }
    return Slots;
}
}

// The published table stores signed integer modifiers as text. Only read the
// named attribute, never the first number in a compound description.
int32 FItemSystem::Modifier(const FString& Effect,const FString& Prefix)
{
    const auto Text=Bytes(Effect), Token=Bytes(Prefix);
    auto Pos=Text.find(Token);
    if (Pos==std::string::npos) return 0;
    Pos+=Token.size();
    int32 Amount=0;
    const auto Parsed=std::from_chars(Text.data()+Pos,Text.data()+Text.size(),Amount);
    return Parsed.ec==std::errc{}?Amount:0;
}

const std::vector<FProduct>& FItemSystem::Products()
{
    static const auto List=BuildProducts();
    return List;
}

// Retained items use bag and locker space, but are not new shop products.
const std::vector<FProduct>& FItemSystem::Keepsakes()
{
    static const auto Row=[] {
        FItemRow R{};
        R.KindName=TEXT("藏品");
        return R;
    }();
    static const auto List=[] {
        const TCHAR* Names[]={TEXT("船厂"),TEXT("江景"),TEXT("茶坊"),TEXT("山顶"),TEXT("索道"),TEXT("桥"),
            TEXT("清晨的汽笛"),TEXT("坡上的邮局"),TEXT("末班缆车"),TEXT("江边修理铺"),
            TEXT("鲫鱼"),TEXT("鲤鱼"),TEXT("草鱼"),TEXT("鲶鱼"),TEXT("江团"),
            TEXT("娃娃 01"),TEXT("娃娃 02"),TEXT("纪念品 01")};
        std::vector<FProduct> Result;
        for (int32 I=0;I<18;++I)
        {
            const auto& E=*FHomeSystem::Exhibit(I<10?I+1:I+11);
            Result.push_back({E.Key,&Row,Names[I],E.Row->Name+TEXT("  ·  ")+E.Row->Needs,K::Material,C::None,0});
        }
        return Result;
    }();
    return List;
}

const std::vector<FProduct>& FItemSystem::Crafted()
{
    static const auto Food=[] { FItemRow R{}; R.KindName=TEXT("成品"); return R; }();
    static const auto Crop=[] { FItemRow R{}; R.KindName=TEXT("收获"); return R; }();
    static const auto List=[] {
        std::vector<FProduct> Result;
        for (auto Type:{EActivity::Cook,EActivity::Farm,EActivity::Gather})
        {
            for (const auto& A:FActivitySystem::Line(Type).Actions)
            {
                if (FDataTable::Get().FindItem(FName(*A.Output))) continue;
                const bool Raw=Type==EActivity::Farm;
                Result.push_back({TCHAR_TO_UTF8(*A.Output),Raw?&Crop:&Food,A.Name,
                    Raw?FString(TEXT("自家收获的食材")):FActivitySystem::Effects(A),Raw?K::Material:K::Carry,C::None,0});
            }
        }
        return Result;
    }();
    return List;
}

const FProduct* FItemSystem::Find(const std::string& Key)
{
    static const auto Index=[] {
        std::map<std::string,const FProduct*> Lookup;
        for (const auto& Item:Products()) Lookup.emplace(Item.Key,&Item);
        for (const auto& Item:Keepsakes()) Lookup.emplace(Item.Key,&Item);
        for (const auto& Item:Crafted()) Lookup.emplace(Item.Key,&Item);
        return Lookup;
    }();
    const auto It=Index.find(Key);
    return It==Index.end()?nullptr:It->second;
}

bool FItemSystem::Valid(const FSaveGame& Save)
{
    for (const auto& Pair:Save.Inventory)
    {
        if (Pair.first.rfind("r3.cab.",0)==0)
        {
            bool Found=false;
            for (int32 R=27;R<=29;++R)
            {
                auto Prefix=Locker(R);
                if (Pair.first.rfind(Prefix,0)!=0) continue;
                const auto* Product=Find(Pair.first.substr(Prefix.size()));
                Found=Product && Product->InBag() && Pair.second>0;
            }
            if (!Found) return false;
            continue;
        }
        if (Pair.first.rfind(LockerKey,0)==0)
        {
            const auto* StoredItem=Find(Pair.first.substr(LockerKey.size()));
            if (!StoredItem || !StoredItem->InBag() || Pair.second<=0 || !Save.Progress.RentUntil) return false;
            continue;
        }
        if (Pair.first.rfind(BagKey,0)!=0) continue;
        const auto* Item=Find(Pair.first.substr(BagKey.size()));
        if (!Item || Item->Kind==K::Instant || Pair.second<=0) return false;
        if (!Item->InBag() && !Item->Row->Consumable.Get(false) && Pair.second!=1) return false;
    }
    std::map<std::string,bool> Slots;
    for (const auto& Pair:Save.Assets)
    {
        if (Pair.first.rfind(WornKey,0)!=0) continue;
        const auto Key=Pair.first.substr(WornKey.size());
        const auto* Item=Find(Key);
        if (!Item || Item->Kind!=K::Gear || Pair.second!=1 || !Save.Inventory.count(BagKey+Key) ||
            !Slots.emplace(Bytes(Item->Row->Slot),true).second) return false;
    }
    for (int32 R=27;R<=29;++R)
        if (Occupied(Save,Locker(R))>FHomeSystem::LockerSize(Save,R)) return false;
    return Occupied(Save,LockerKey)<=LockerCapacity && Occupied(Save)<=Limit(Save) && Value(Save.Assets,"r3.expanded")<=1 &&
        Value(Save.Assets,"r3.books")<=Find("V06")->Row->Price;
}

void FItemSystem::ExpireLease() { State.Inventory.erase(BagKey+"V01"); }

int32 FItemSystem::Stored(const std::string& Key,int32 Room) const { return Value(State.Inventory,Locker(Room)+Key); }
int32 FItemSystem::LockerUsed(int32 Room) const { return static_cast<int32>(Occupied(State,Locker(Room))); }

FItemResult FItemSystem::Transfer(const std::string& Key,bool Deposit,int32 Room)
{
    const auto Size=Room?FHomeSystem::LockerSize(State,Room):LockerCapacity;
    if (Room && (!Size || !Life.Assets.CanEnter(Room))) return No(TEXT("此住宅的储物柜暂不可用"));
    const auto Prefix=Locker(Room);
    const auto* Item=Find(Key);
    if (!Item || !Item->InBag()) return No(TEXT("只能存取携带品和材料"));
    if (Deposit)
    {
        if (!Room && !Life.Assets.LeaseActive()) return No(TEXT("长租已到期，仅可取回"));
        if (!Count(Key)) return No(TEXT("背包中没有此物品"));
        if (Stored(Key,Room)%StackLimit==0 && LockerUsed(Room)>=Size) return No(TEXT("储物柜已满"));
        ++State.Inventory[Prefix+Key];
        Remove(Key);
    }
    else
    {
        auto It=State.Inventory.find(Prefix+Key);
        if (It==State.Inventory.end()) return No(TEXT("柜中没有此物品"));
        const auto Result=Take(Key);
        if (!Result.Ok) return Result;
        if (--It->second==0) State.Inventory.erase(It);
    }
    return Yes(Item->Name+(Deposit?TEXT("  ·  已存入一件"):TEXT("  ·  已取回一件")));
}

int32 FItemSystem::Count(const std::string& Key) const { return Value(State.Inventory,BagKey+Key); }
int32 FItemSystem::Used() const { return static_cast<int32>(Occupied(State)); }
int32 FItemSystem::Capacity() const { return Limit(State); }
bool FItemSystem::Equipped(const std::string& Key) const { return State.Assets.count(WornKey+Key)!=0; }
bool FItemSystem::Expanded() const { return State.Assets.count("r3.expanded")!=0; }
int32 FItemSystem::ExpansionPrice() const { return HasPermit("V10")?UpgradePrice*9/10:UpgradePrice; }
int32 FItemSystem::Price(const FProduct& Item) const
{
    return Item.Counter==C::Market && Item.Key!="V10" && HasPermit("V10") ?
        Item.Row->Price*9/10:Item.Row->Price;
}

FItemResult FItemSystem::Expand()
{
    if (Expanded()) return No(TEXT("已扩到最大容量"));
    if (State.Meta.Hour>=FCalendar::LastHour) return No(TEXT("今天已打烊"));
    if (!Life.Economy.Spend(ExpansionPrice())) return No(TEXT("现金不足"));
    State.Assets["r3.expanded"]=1;
    return Yes(TEXT("背包已扩到 12 格，腰包不再增加容量"));
}

FItemResult FItemSystem::CanTake(const FProduct& Item) const
{
    if (Item.Kind==K::Instant) return No(TEXT("即用商品只能当场消费"));
    const auto Qty=Count(Item.Key);
    if (Item.InBag())
    {
        if (Qty%StackLimit==0 && Used()>=Capacity()) return No(TEXT("背包已满"));
    }
    else if (Qty && !Item.Row->Consumable.Get(false)) return No(TEXT("已经持有"));
    if (Qty>=2147483647) return No(TEXT("已达数量上限"));
    return Yes(TEXT(""));
}

FItemResult FItemSystem::Take(const std::string& Key)
{
    const auto* Item=Find(Key);
    if (!Item) return No(TEXT("未知物品"));
    auto Check=CanTake(*Item);
    if (!Check.Ok) return Check;
    ++State.Inventory[BagKey+Key];
    return Yes(Item->Name+TEXT("  ·  已收下"));
}

FItemResult FItemSystem::CanBuy(const std::string& Key,ECounter Where) const
{
    const auto* Item=Find(Key);
    if (!Item || Where==C::None || Where!=Item->Counter) return No(TEXT("此处不出售"));
    const auto Remaining=(FCalendar::LastHour-State.Meta.Hour)*2-State.Progress.HalfHour;
    if (Remaining<=0 || Remaining<Item->HalfHours) return No(TEXT("营业时间不足"));
    if (Item->Kind!=K::Instant)
    {
        const auto Check=CanTake(*Item);
        if (!Check.Ok) return Check;
    }
    if (State.Economy.Cash<Price(*Item)) return No(TEXT("现金不足"));
    return Yes(TEXT(""));
}

void FItemSystem::ApplyStats(const FProduct& Item)
{
    const auto& Effect=Item.Row->Effect;
    Life.Vitals.Adjust(EStatKind::Stamina,Modifier(Effect,TEXT("体力+")));
    Life.Vitals.Adjust(EStatKind::Hunger,Modifier(Effect,TEXT("饱腹+")));
    Life.Vitals.Adjust(EStatKind::Focus,Modifier(Effect,TEXT("精力+")));
    Life.Vitals.Adjust(EStatKind::Mood,Modifier(Effect,TEXT("心情+")));
}

FItemResult FItemSystem::Buy(const std::string& Key, ECounter Where)
{
    auto Check=CanBuy(Key,Where);
    if (!Check.Ok) return Check;
    const auto& Item=*Find(Key);
    const auto Cost=Price(Item);
    if (!Life.Economy.Spend(Cost)) return No(TEXT("付款失败"));
    FString Note=Item.Name+FString::Printf(TEXT("  −%d 元"),Cost);
    if (Item.Kind==K::Instant)
    {
        Life.AdvanceHalfHours(Item.HalfHours);
        ApplyStats(Item);
        Note+=TEXT("  ·  ")+Item.Detail;
    }
    else
    {
        const auto Qty=++State.Inventory[BagKey+Key];
        Note+=Item.Kind==K::Gear?TEXT("  ·  打开背包装备"):FString::Printf(TEXT("  ·  已持有 %d"),Qty);
    }
    if (Where==C::Books && !HasPermit("V06"))
    {
        auto& Total=State.Assets["r3.books"];
        const int32 Threshold=Find("V06")->Row->Price;
        Total=std::min(Threshold,Total+Cost);
        if (Total==Threshold)
        {
            Take("V06");
            Note+=TEXT("  ·  获赠借阅证");
        }
    }
    Life.Events.Publish(EGameEvent::ItemPurchased,{Item.Row->Id,Cost,State.Meta.Day,State.Meta.Hour});
    if (Item.Kind==K::Instant)
        Life.Events.Publish(EGameEvent::ItemUsed,{Item.Row->Id,1,State.Meta.Day,State.Meta.Hour});
    return Yes(Note);
}

void FItemSystem::Remove(const std::string& Key)
{
    auto It=State.Inventory.find(BagKey+Key);
    if (It!=State.Inventory.end() && --It->second==0) State.Inventory.erase(It);
}

FItemResult FItemSystem::Discard(const std::string& Key)
{
    const auto* Item=Find(Key);
    if (!Item || !Item->InBag() || !Count(Key)) return No(TEXT("不可丢弃"));
    Remove(Key);
    return Yes(TEXT("丢弃一件  ·  ")+Item->Name);
}

FItemResult FItemSystem::Toggle(const FProduct& Item)
{
    const auto& Slot=Item.Row->Slot;
    const bool Wearing=Equipped(Item.Key);
    if (Slot==TEXT("随身") && Equipped("E12") && !Expanded() && Used()>BaseSize)
        return No(TEXT("请先腾出格子，再卸下腰包"));
    for (const auto& Other:Products())
        if (Other.Kind==K::Gear && Other.Row->Slot==Slot) State.Assets.erase(WornKey+Other.Key);
    if (!Wearing) State.Assets[WornKey+Item.Key]=1;
    return Yes(FString(Wearing?TEXT("已卸下  ·  "):TEXT("已装备  ·  "))+Item.Name);
}

FItemResult FItemSystem::Use(const std::string& Key,bool Outdoors,bool AtChen)
{
    const auto* Item=Find(Key);
    if (!Item || Count(Key)==0) return No(TEXT("没有这件物品"));
    if (Key.rfind("dish.",0)==0 || Key.rfind("brew.",0)==0) return Life.Activities.Consume(Key);
    if (Item->Kind==K::Material) return No(TEXT("这是材料"));
    if (Item->Kind==K::Gear) return Toggle(*Item);
    if (Item->Kind==K::Permit) return No(TEXT("在对应地点自动核验凭证"));
    const auto& R=*Item->Row;
    const auto& V=State.Vitals;
    int32 Affinity=0;
    FString Note=Item->Name+TEXT("  ·  ")+R.Effect;
    if (Key=="C01")
    {
        if (!State.Progress.SickDays && V.Energy>=20) return No(R.UseWhen);
        State.Progress.TiredDays=State.Progress.SickDays=0;
    }
    else if (Key=="C06")
    {
        if (!Outdoors || V.Food>=30) return No(R.UseWhen);
    }
    else if (Key=="C07")
    {
        if (V.Food>=40) return No(R.UseWhen);
    }
    else if (Key=="C09")
    {
        if (V.Focus.Get(0)>=30) return No(R.UseWhen);
    }
    else if (R.Id==FName(TEXT("C14")))
    {
        if (V.Focus.Get(0)<15) return No(TEXT("读完一本书需要 15 点精力"));
        if (!Life.AdvanceHalfHours(2)) return No(TEXT("今天不够一小时读书了"));
        const int32 Gain=Life.Vitals.AddCap(EStatKind::Focus,EGrowth::FinishBook);
        Life.Vitals.Adjust(EStatKind::Mood,3);
        State.Assets["r3.read."+Key]=1;
        Note=Item->Name+FString::Printf(TEXT("  ·  读完，心情 +3，精力上限 +%d"),Gain);
    }
    else if (R.UseWhen==TEXT("任何人"))
    {
        if (!AtChen) return No(TEXT("请到陈伯身边送礼"));
        Affinity=Modifier(R.Effect,TEXT("好感+"));
        Note=TEXT("已送给陈伯  ·  ")+Note;
    }
    else if (Key!="C08")
        return No(TEXT("需要对应情境  ·  ")+R.UseWhen);
    if (R.Id!=FName(TEXT("C14"))) ApplyStats(*Item);
    Remove(Key);
    Life.Events.Publish(EGameEvent::ItemUsed,{R.Id,1,State.Meta.Day,State.Meta.Hour});
    return {true,Note,Affinity};
}

bool FItemSystem::HasPermit(const std::string& Key) const
{
    const auto* Item=Find(Key);
    return Item && Item->Kind==K::Permit && Count(Key)>0 &&
        (Key!="V01" || State.Progress.RentUntil>=State.Meta.Day);
}

bool FItemSystem::Redeem(const std::string& Key)
{
    if (!HasPermit(Key)) return false;
    const auto& Item=*Find(Key);
    if (Item.Row->Consumable.Get(false)) Remove(Key);
    Life.Events.Publish(EGameEvent::ItemUsed,{Item.Row->Id,1,State.Meta.Day,State.Meta.Hour});
    return true;
}

int32 FItemSystem::ToolIncome(const FString& Task,int32 Base) const
{
    // 29 §6.2. A tool is reusable, duplicate copies do not stack.
    int32 Bonus=0;
    for (const auto& P:Products())
        if (P.Kind==K::Carry && Count(P.Key) && P.Row->UseWhen==Task)
            Bonus+=Modifier(P.Row->Effect,TEXT("收入+"));
    if (State.Assets.count("r3.read.C14.4") && (Task==TEXT("修车委托") || Task==TEXT("修家电委托") ||
        Task==TEXT("修屋顶委托") || Task==TEXT("修电路委托") || Task==TEXT("修补委托"))) Bonus+=5;
    return Base+Bonus;
}

double FItemSystem::WalkSpeed() const
{
    for (const auto* Key:{"E06","E08"})
        if (Equipped(Key)) return 1.0+Modifier(Find(Key)->Row->Effect,TEXT("走路速度+"))/100.0;
    return 1.0;
}

int32 FItemSystem::CarryCost(int32 Base) const
{
    if (Equipped("E09") || Equipped("E10")) return 0;
    if (Equipped("E11")) Base-=Base*Modifier(Find("E11")->Row->Effect,TEXT("体力消耗-"))/100;
    if (Equipped("E13")) Base-=Base*Modifier(Find("E13")->Row->Effect,TEXT("体力消耗-"))/100;
    return Base;
}

int32 FItemSystem::CarryBonus() const
{
    return Equipped("E01")?Modifier(Find("E01")->Row->Effect,TEXT("搬货效率+")):0;
}
}
