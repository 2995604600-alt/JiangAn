#include "RiverMode.h"
#include "QuayStops.h"
#include "Core/DataTable.h"

using namespace Quay;

void AQuayWalker::Delivery(bool Joint,bool North)
{
    using namespace JiangAn;
    if (Nearby()!=Dock || Panel!=EQuayPanel::Action) return;
    const auto& S=Life->Snapshot();
    auto Order=EastOrder(Joint);
    if (North) Order.Bank=EBank::North;
    const auto Before=S.Economy.Cash;
    if ((23-S.Meta.Hour)*2-S.Progress.HalfHour<2*Order.Hours || !Life->Economy.Settle(Order))
    {
        Inform(TEXT("已结工、状态不足或剩余时间不够，未接单。"));
        return;
    }
    if (!North) Life->Story.EastWork();
    Life->Story.Work(TEXT("dock"));
    const int32 Jobs=Joint?2:1;
    Life->Vitals.Adjust(EStatKind::Stamina,-Jobs*Life->Items.CarryCost(16));
    Life->Vitals.Adjust(EStatKind::Focus,-8*Jobs);
    Life->Vitals.Adjust(EStatKind::Mood,-2*Jobs);
    Life->Vitals.Adjust(EStatKind::Hunger,-12*Jobs);
    Life->AdvanceHalfHours(2*Order.Hours);
    Show(EQuayPanel::Street);
    Inform(FString::Printf(TEXT("%s交货  ·  到手 %d 元    声望 %d"),North?TEXT("北岸"):TEXT("对岸"),S.Economy.Cash-Before,S.Progress.Reputation[North?0:1]));
}

void AQuayWalker::ManageHome(EQuayAction Action,int32 Index)
{
    using A=EQuayAction;
    using P=EQuayPanel;
    auto& Assets=Life->Assets;
    const bool Inside=IsHome(Room);
    if (Nearby()!=Inn) return;
    if (Action==A::Housing)
    {
        HomeChoice=Inside?UnitOf(Room):0;
        HomePending=A::None;
        Show(P::Housing);
        return;
    }
    if (Action==A::Locker && Inside && (Panel==P::Decor || Panel==P::Locker))
    {
        if (!Life->Home.Level(UnitOf(Room))) return;
        bWithdraw=Index!=0;
        Category=Cursor=0;
        Show(P::Locker);
        RefreshGoods();
        return;
    }
    if (Action==A::Locker && !Inside && HomeChoice==0 && (Panel==P::Housing || Panel==P::Locker))
    {
        if (!Assets.LeaseActive() && !Life->Items.LockerUsed()) return;
        bWithdraw=Index!=0 || !Assets.LeaseActive();
        Category=Cursor=0;
        Show(P::Locker);
        RefreshGoods();
        return;
    }
    if (Action==A::Transfer && Panel==P::Locker)
    {
        Trade(A::Transact,0);
        return;
    }
    if (Panel!=P::Housing) return;
    if (Action==A::Unit && !Inside && (!Index || Assets.House(Index)))
    {
        HomeChoice=Index;
        HomePending=A::None;
        return;
    }
    if (Action==A::Visit && !Inside && HomeChoice && Assets.CanEnter(HomeChoice))
    {
        ChangeRoom(HomeChoice);
        return;
    }
    if (Action==A::Stairs && Inside && HomeChoice==29)
    {
        ChangeRoom(Room==Terrace?29:Terrace);
        return;
    }
    if (Action==A::Rest && (Inside || !HomeChoice))
    {
        if (Assets.Rest(HomeChoice))
        {
            Show(P::Street);
            Inform(TEXT("短休一小时  ·  体力和饱腹已恢复，今天不能再短休"));
        }
        else Inform(TEXT("须在当前住处，每天一次，预留一小时。"));
        return;
    }
    if (Action!=A::HomeConfirm)
    {
        HomePending=Action;
        return;
    }
    const auto Deal=HomePending;
    HomePending=A::None;
    const auto C=Assets.Contract(HomeChoice);
    const int32 Before=Life->Snapshot().Economy.Cash;
    bool Ok=false;
    FString Result;
    switch (Deal)
    {
    case A::Lease:
        Ok=!HomeChoice && Assets.Rent();
        Result=TEXT("已办理长租，钥匙已放入凭证栏"); break;
    case A::Downpayment: case A::Outright:
        Ok=Assets.Buy(HomeChoice,Deal==A::Outright);
        Result=TEXT("已购房，进入住宅后可办理入住"); break;
    case A::MoveIn:
        Ok=C.Occupied?!Inside && Assets.MoveOut():Assets.MoveIn(HomeChoice);
        Result=C.Occupied?TEXT("已搬离，住宅可出租"):TEXT("已迁入，今天的短休额度不重置"); break;
    case A::Let:
        Ok=!Inside && Assets.SetLet(HomeChoice,!C.Let);
        Result=C.Let?TEXT("已收回，可进入住宅"):TEXT("已出租，次日开始收租"); break;
    case A::PayDue:
        Ok=Assets.Pay(HomeChoice);
        Result=TEXT("已补交一期月供"); break;
    default: return;
    }
    if (!Ok)
    {
        Inform(Deal==A::MoveIn && Life->Home.Invited()?TEXT("陈伯明天来访，请来访后再搬家"):TEXT("条件不足，未更改合同或扣款。"));
        return;
    }
    const int32 Spent=Before-Life->Snapshot().Economy.Cash;
    if (Spent) Result+=FString::Printf(TEXT("  ·  支付 %d 元"),Spent);
    Inform(Result);
}
