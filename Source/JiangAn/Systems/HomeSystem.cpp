#include "HomeSystem.h"
#include "LifeSession.h"
#include "../Core/DataTable.h"
#include <algorithm>

namespace JiangAn
{
namespace
{
std::string HouseKey(int32 R) { return "r3.home."+std::to_string(R)+"."; }
std::string Fixture(int32 R,int32 Id) { return HouseKey(R)+"f"+std::to_string(Id); }
std::string Position(int32 R,int32 Slot) { return HouseKey(R)+"s"+std::to_string(Slot); }
std::string Award(int32 Code) { return "r3.first."+std::to_string(Code); }
int32 Read(const FSaveGame& S,const std::string& Key)
{
    const auto It=S.Assets.find(Key);
    return It==S.Assets.end()?0:It->second;
}
FItemResult Deny(const FString& Why) { return {false,Why}; }
FItemResult Done(const FString& Note) { return {true,Note}; }
int32 Number(const FString& Text,const FString& Before) { return FItemSystem::Modifier(Text,Before); }
constexpr const char* InviteKey="r3.invite.chen";
constexpr const char* FriendKey="r3.friend.chen";
}

const FRenovationRow& FHomeSystem::Tier(int32 L)
{
    const TCHAR* Names[]={TEXT("毛坯"),TEXT("简装"),TEXT("精装"),TEXT("定制")};
    return *FDataTable::Get().FindRenovation(Names[L>=0 && L<=3?L:0]);
}

const FFurnitureRow* FHomeSystem::Piece(int32 Id)
{
    if (Id<1 || Id>21) return nullptr;
    const int32 Index=Id==21?16:Id;
    const auto Key=FString(Index<10?TEXT("F0"):TEXT("F"))+FString::Printf(TEXT("%d"),Index);
    return FDataTable::Get().FindFurniture(FName(*Key));
}

const FExhibit* FHomeSystem::Exhibit(int32 Code)
{
    // Never renumber. 1..20 are the four published sets, in document 30 order.
    if (Code<1 || Code>LastCode) return nullptr;
    static const auto Set=[] {
        std::vector<FExhibit> Result;
        for (int I=1;I<=LastCode;++I)
        {
            const auto* Kind=I<=6?TEXT("照片"):I<=10?TEXT("电影票根"):I<=16?TEXT("花"):I<=20?TEXT("书"):
                I<=25?TEXT("鱼"):I<=27?TEXT("娃娃"):TEXT("纪念品");
            const auto* Row=FDataTable::Get().FindDisplay(Kind);
            const auto Key=I>=11 && I<=16?"C15."+std::to_string(I-10):I>=17 && I<=20?
                "C14."+std::to_string(I-16):"memory."+std::to_string(I);
            int32 Carrier=0;
            for (int32 J:{6,16,17,18,19})
                if (Piece(J)->Name==Row->Needs) Carrier=J;
            Result.push_back({Key,Row,Carrier});
        }
        return Result;
    }();
    return &Set[Code-1];
}

const FVisitorRow* FHomeSystem::Review(int32 Id)
{
    const TCHAR* Names[]={TEXT("挺干净的"),TEXT("你这书架不错"),TEXT("这画是你画的？"),
        TEXT("这条鱼真大"),TEXT("你过得挺好")};
    return Id>=1 && Id<=5?FDataTable::Get().FindVisitor(Names[Id-1]):nullptr;
}

int32 FHomeSystem::Level(int32 R) const { return Read(State,HouseKey(R)+"level"); }
int32 FHomeSystem::Style(int32 R) const { return Read(State,HouseKey(R)+"style"); }
int32 FHomeSystem::Status(int32 R,int32 Id) const { return Read(State,Fixture(R,Id)); }
int32 FHomeSystem::At(int32 R,int32 Slot) const { return Read(State,Position(R,Slot)); }
bool FHomeSystem::Awarded(int32 Code) const { return Read(State,Award(Code))!=0; }
int32 FHomeSystem::Friendship() const { return Read(State,FriendKey); }
int32 FHomeSystem::Invited() const { return Read(State,InviteKey); }
int32 FHomeSystem::VisitToday() const
{
    return Read(State,"r3.visit.day")==State.Meta.Day?Read(State,"r3.visit.kind"):0;
}

int32 FHomeSystem::MaxSlots(int32 R)
{
    if (R<27 || R>29) return 0;
    return FDataTable::Get().FindInterior(FName(*FString::Printf(TEXT("room%d"),R)))->DisplaySlots;
}

int32 FHomeSystem::Slots(int32 R) const
{
    return std::min(MaxSlots(R),FDataTable::Get().Rules().ShelfSlots*(int32(Placed(R,16))+int32(Placed(R,21))));
}

int32 FHomeSystem::Shown(int32 R) const
{
    int32 Count=0;
    for (int32 I=1;I<=MaxSlots(R);++I) if (At(R,I)) ++Count;
    return Count;
}

int32 FHomeSystem::LockerSize(const FSaveGame& S,int32 R)
{
    if (!MaxSlots(R) || !Read(S,HouseKey(R)+"level")) return 0;
    return Number(Tier(1).Unlock,TEXT("储物柜"))+
        (Read(S,Fixture(R,5))==2?Number(Piece(5)->Effect,TEXT("储物+")):0);
}

FItemResult FHomeSystem::Upgrade(int32 R,int32 Target)
{
    const auto Current=Level(R);
    if (!Life.Assets.CanEnter(R) || !MaxSlots(R) || Target<=Current || Target>3)
        return Deny(TEXT("请选择更高的装修档位"));
    const auto& Next=Tier(Target);
    const int32 Cost=Next.CumCost-Tier(Current).CumCost;
    if (!Life.Economy.Spend(Cost)) return Deny(TEXT("现金不足，装修保持原样"));
    State.Assets[HouseKey(R)+"level"]=Target;
    Life.Story.Notify();
    if (Target==3) Life.Vitals.AddCap(EStatKind::Mood,EGrowth::Custom);
    return Done(Next.Level+FString::Printf(TEXT("完工  ·  支付 %d 元"),Cost));
}

bool FHomeSystem::ChooseStyle(int32 R,int32 Choice)
{
    if (!Life.Assets.CanEnter(R) || Level(R)!=3 || Choice<0 || Choice>3) return false;
    if (Choice) State.Assets[HouseKey(R)+"style"]=Choice;
    else State.Assets.erase(HouseKey(R)+"style");
    return true;
}

FItemResult FHomeSystem::Buy(int32 R,int32 Id)
{
    const auto* Row=Piece(Id);
    if (!MaxSlots(R) || !Row || !Life.Assets.CanEnter(R) || Status(R,Id))
        return Deny(TEXT("此处不能重复购买"));
    if ((Id==16 || Id==21) && Level(R)<2) return Deny(TEXT("精装后可购买收藏架"));
    if (Id==21 && (MaxSlots(R)<12 || !Status(R,16))) return Deny(TEXT("仅阁楼可增购第二座"));
    if (!Life.Economy.Spend(Row->Price)) return Deny(TEXT("现金不足"));
    State.Assets[Fixture(R,Id)]=1;
    return Done(Row->Name+TEXT("已送达  ·  摆放后生效"));
}

FItemResult FHomeSystem::Arrange(int32 R,int32 Id,bool Place)
{
    if (!Piece(Id) || !MaxSlots(R) || !Life.Assets.CanEnter(R) || Status(R,Id)!=(Place?1:2))
        return Deny(TEXT("请先购买或检查摆放状态"));
    if (Id==21 && Place && !Placed(R,16)) return Deny(TEXT("请先摆放第一座收藏架"));
    if (!Place)
    {
        if (Id==16 && Placed(R,21)) return Deny(TEXT("请先收起第二座收藏架"));
        if (Id==5 && Life.Items.LockerUsed(R)>Number(Tier(1).Unlock,TEXT("储物柜")))
            return Deny(TEXT("储物柜空间不足，请先取出部分物品"));
        for (int32 I=1;I<=Slots(R);++I)
        {
            const auto* E=Exhibit(At(R,I));
            if (E && (E->Carrier==Id || Id==16 || (Id==21 && I>6)))
                return Deny(TEXT("请先从陈列页取回相关藏品"));
        }
    }
    State.Assets[Fixture(R,Id)]=Place?2:1;
    if (Place) Life.Events.Publish(EGameEvent::FurniturePlaced,{Piece(Id)->Id,R,State.Meta.Day,State.Meta.Hour});
    return Done(Piece(Id)->Name+(Place?TEXT("已摆好"):TEXT("已收起，可再次摆放")));
}

FItemResult FHomeSystem::Display(int32 R,int32 Code,int32 Slot)
{
    const auto* E=Exhibit(Code);
    if (!E || !Life.Assets.CanEnter(R) || Level(R)<2 || !Slots(R)) return Deny(TEXT("精装后买入并摆好收藏架"));
    if (Slot<1 || Slot>Slots(R) || At(R,Slot)) return Deny(TEXT("请选择空位或先取回一件"));
    if (!Placed(R,E->Carrier)) return Deny(TEXT("还需摆放")+E->Row->Needs);
    if (!Life.Items.Count(E->Key)) return Deny(TEXT("背包中没有这件藏品"));
    Life.Items.Remove(E->Key);
    State.Assets[Position(R,Slot)]=Code;
    int32 Gain=0;
    if (!Awarded(Code))
    {
        Gain=Life.Vitals.AddCap(EStatKind::Mood,EGrowth::Display);
        if (Gain) State.Assets[Award(Code)]=1;
    }
    return Done(FItemSystem::Find(E->Key)->Name+(Gain?TEXT("  ·  首摆，心情上限 +1"):TEXT("  ·  已上架")));
}

FItemResult FHomeSystem::Collect(int32 R,int32 Slot)
{
    const auto* E=Exhibit(At(R,Slot));
    if (!E || Slot<1 || Slot>Slots(R) || !Life.Assets.CanEnter(R)) return Deny(TEXT("这里没有藏品"));
    const bool Bag=Life.Items.Take(E->Key).Ok;
    if (!Bag)
    {
        if (Life.Items.Stored(E->Key,R)%FItemSystem::StackLimit==0 &&
            Life.Items.LockerUsed(R)>=LockerSize(State,R)) return Deny(TEXT("背包与本宅柜子已满，保留原陈列"));
        ++State.Inventory["r3.cab."+std::to_string(R)+"."+E->Key];
    }
    State.Assets.erase(Position(R,Slot));
    return Done(Bag?TEXT("藏品已收回背包"):TEXT("背包已满，已收回本宅储物柜"));
}
int32 FHomeSystem::Bonus(int32 R,int32 Id) const
{
    if (!Placed(R,Id)) return 0;
    return Number(Piece(Id)->Effect,Id==1?TEXT("体力恢复+"):Id==13?TEXT("睡眠+"):TEXT("心情+"));
}

int32 FHomeSystem::FoodLife(int32 R) const
{
    return Placed(R,7)?Number(Piece(7)->Effect,TEXT("保质期×")):1;
}

int32 FHomeSystem::DisplayMood(int32 R) const
{
    int32 Sum=0;
    for (int I=1;I<=MaxSlots(R);++I)
        if (const auto* E=Exhibit(At(R,I))) Sum+=E->Row->Mood;
    return Sum;
}

int32 FHomeSystem::DailyMood(int32 R) const
{
    int32 Mood=Tier(Level(R)).Mood+DisplayMood(R);
    for (int Id:{6,8,14,15,17,18,19}) Mood+=Bonus(R,Id);
    return Mood;
}

void FHomeSystem::Enter(int32 R)
{
    if (!Life.Assets.CanEnter(R) || !Placed(R,9) || Read(State,"r3.entry")==State.Meta.Day) return;
    Life.Vitals.Adjust(EStatKind::Mood,Bonus(R,9));
    State.Assets["r3.entry"]=State.Meta.Day;
}

void FHomeSystem::Sleep(int32 R)
{
    Life.Vitals.Sleep();
    if (R>0 && Life.Assets.Current()==R) Life.Vitals.Adjust(EStatKind::Stamina,Bonus(R,1)+Bonus(R,13));
}

int32 FHomeSystem::Rating(int32 R) const
{
    if (Level(R)!=3) return 0;
    for (int Id=5;Id>=1;--Id)
    {
        const auto& Cond=Review(Id)->Cond;
        if (Number(Cond,TEXT("收藏≥"))>0 && Shown(R)>=Number(Cond,TEXT("收藏≥"))) return Id;
        if (Cond==TEXT("鱼缸+鱼") && Placed(R,18))
            for (int I=1;I<=Slots(R);++I)
                if (const auto* E=Exhibit(At(R,I)); E && E->Carrier==18) return Id;
        if (Cond==TEXT("定制+画") && Placed(R,15)) return Id;
        if (Cond==TEXT("精装+书架") && Placed(R,6)) return Id;
        if (Cond==TEXT("简装以上")) return Id;
    }
    return 0;
}

int32 FHomeSystem::AddFriendship(int32 Delta)
{
    const auto Before=Friendship();
    const int32 Now=std::min(5,Before+Delta);
    State.Assets[FriendKey]=Now;
    if (!Before && Life.Story.AlbumCount()==FDataTable::Get().Contacts().Story.AlbumSize) Life.Story.Notify();
    if (Before<5 && Now==5) Life.Vitals.AddCap(EStatKind::Mood,EGrowth::Friendship);
    Life.Events.Publish(EGameEvent::RelationshipChanged,{FName(TEXT("N02_ChenBo")),Now,State.Meta.Day,State.Meta.Hour});
    return Now-Before;
}

FItemResult FHomeSystem::Invite()
{
    const int R=Life.Assets.Current();
    if (Invited()) return Deny(TEXT("已约好明天见"));
    if (Friendship()<4 || Level(R)!=3 || !Life.Assets.CanEnter(R)) return Deny(TEXT("需交情 4 并入住定制住宅"));
    if (State.Meta.Hour>=23 || State.Meta.Day>=FCalendar::LastDay) return Deny(TEXT("今天已无法邀请"));
    State.Assets[InviteKey]=R;
    return Done(TEXT("陈伯明天到访，来访前请保留当前住处"));
}

FItemResult FHomeSystem::Dine(FName Guest)
{
    // N04 hosted meal, separate from the street's 0..100 affinity.
    if (State.Meta.Hour<10 || State.Meta.Hour>=22 || Read(State,"r3.dinner")==State.Meta.Day)
        return Deny(TEXT("宴请每天一次，10 点至 22 点"));
    const auto* Person=Life.Relations.Get(Guest);
    if (!Person) return Deny(TEXT("没有这位街坊"));
    const auto Before=Life.Relations.Friendship(Guest);
    if (Before>=5) return Deny(TEXT("交情已满"));
    const auto& Rules=FDataTable::Get().Rules();
    if (!Life.Economy.Spend(Rules.HostMeal)) return Deny(FString::Printf(TEXT("宴请需要 %d 元"),Rules.HostMeal));
    State.Assets["r3.dinner"]=State.Meta.Day;
    Life.AdvanceHalfHours(1);
    Life.Relations.Befriend(Guest,Rules.HostFriendship);
    Life.Relations.Change(Guest,1,2);
    return Done(FString::Printf(TEXT("与%s用餐  ·  交情 +%d"),*Person->Person->Name,Life.Relations.Friendship(Guest)-Before));
}

void FHomeSystem::OnDay()
{
    const int R=Life.Assets.Current();
    if (R>0) Life.Vitals.Adjust(EStatKind::Mood,DailyMood(R));
    const int House=Invited();
    if (!House) return;
    State.Assets.erase(InviteKey);
    if (House!=R || !Life.Assets.CanEnter(R)) return;
    const auto Id=Rating(R);
    if (const auto* Row=Review(Id))
    {
        State.Assets["r3.visit.day"]=State.Meta.Day;
        State.Assets["r3.visit.kind"]=Id;
        State.Assets["r3.visit.room"]=R;
        if (Id==4) State.Assets["r3.visit.fishing"]=1;
        if (Id==5) State.Assets["r3.visit.ending"]=1;
        AddFriendship(Number(Row->Effect,TEXT("交情+")));
    }
}

FItemResult FHomeSystem::Photograph(int32 Theme)
{
    if (Theme<1 || Theme>6 || (Theme>=4 && Read(State,"quay.chapter.completed")<(Theme==4?5:6)))
        return Deny(TEXT("此机位尚未解锁"));
    if (State.Meta.Hour>=23) return Deny(TEXT("今日拍摄已结束"));
    const auto Taken=Life.Items.Take(Exhibit(Theme)->Key);
    if (!Taken.Ok) return Taken;
    if (State.Assets.emplace("r3.album."+std::to_string(Theme),1).second &&
        Life.Story.AlbumCount()==FDataTable::Get().Contacts().Story.AlbumSize) Life.Story.Notify();
    return Done(Taken.Message+TEXT("照片"));
}

int32 FHomeSystem::Showing(int32 Hour,int32 Hall) const
{
    if (Hall<1 || Hall>2 || Hour<10 || Hour>19 || (Hour-10)%3) return 0;
    return 7+((Hour-10)/3*2+Hall-1+(State.Meta.Day-1))%4;
}

FItemResult FHomeSystem::Watch(int32 Hour,int32 Hall)
{
    const int32 Code=Showing(Hour,Hall);
    if (!Code) return Deny(TEXT("没有该场次"));
    const int32 Wait=(Hour-State.Meta.Hour)*2-State.Progress.HalfHour;
    if (Wait<0) return Deny(TEXT("该场已开映，请选下一场"));
    const auto* Ticket=FDataTable::Get().FindItem(TEXT("I23"));
    const auto* Stub=FItemSystem::Find(Exhibit(Code)->Key);
    const auto Space=Life.Items.CanTake(*Stub);
    if (!Space.Ok) return Space;
    if (!Life.Economy.Spend(Ticket->Price)) return Deny(TEXT("现金不足"));
    Life.AdvanceHalfHours(Wait+4);
    Life.Vitals.Adjust(EStatKind::Mood,Number(Ticket->Effect,TEXT("心情+")));
    Life.Items.Take(Stub->Key);
    State.Assets["r3.album."+std::to_string(Code)]=1;
    return Done(TEXT("散场  ·  留下《")+Stub->Name+TEXT("》票根"));
}

bool FHomeSystem::Valid(const FSaveGame& S)
{
    FLifeSession Copy(S);
    const auto& H=Copy.Home;
    if (H.Friendship()>5 || (H.Invited() && (H.Invited()!=Copy.Assets.Current() ||
        H.Level(H.Invited())!=3 || H.Friendship()<4))) return false;
    for (const auto* K:{"r3.entry","r3.dinner","r3.visit.day"}) if (Read(S,K)>S.Meta.Day) return false;
    const int32 Visit=Read(S,"r3.visit.kind"),Host=Read(S,"r3.visit.room");
    if (Visit || Host || Read(S,"r3.visit.day"))
        if (!Review(Visit) || !Read(S,"r3.visit.day") || !MaxSlots(Host) || H.Level(Host)!=3) return false;
    int Awards=0;
    for (const auto& Pair:S.Assets)
    {
        if (Pair.first.rfind("r3.first.",0)==0)
        {
            bool Known=false;
            for (int I=1;I<=LastCode;++I) if (Pair.first==Award(I)) Known=true;
            if (!Known || Pair.second!=1) return false;
            ++Awards;
        }
        if (Pair.first.rfind("r3.home.",0)!=0) continue;
        bool Known=false;
        for (int R=27;R<=29;++R)
        {
            if (Pair.first.rfind(HouseKey(R),0)!=0) continue;
            if (!Copy.Assets.Contract(R).Bought || H.Level(R)>3 || H.Style(R)>3 ||
                (H.Style(R) && H.Level(R)!=3)) return false;
            Known=Pair.first==HouseKey(R)+"level" || Pair.first==HouseKey(R)+"style";
            for (int Id=1;Id<=21;++Id)
                if (Pair.first==Fixture(R,Id))
                {
                    if (Pair.second>2 || ((Id==16 || Id==21) && H.Level(R)<2)) return false;
                    if (Id==21 && (MaxSlots(R)<12 || !H.Status(R,16) || (Pair.second==2 && !H.Placed(R,16)))) return false;
                    Known=true;
                }
            for (int I=1;I<=H.Slots(R);++I)
                if (Pair.first==Position(R,I))
                {
                    const auto* E=Exhibit(Pair.second);
                    if (!E || !H.Placed(R,E->Carrier)) return false;
                    Known=true;
                }
        }
        if (!Known || Pair.second<1) return false;
    }
    return Awards==S.Progress.MoodAwards[0];
}
}
