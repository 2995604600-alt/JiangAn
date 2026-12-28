#include "RiverMode.h"
#include "QuayStops.h"
using namespace Quay;

void AQuayWalker::Travel(EQuayAction Action,int32 Index)
{
    using A=EQuayAction;
    using P=EQuayPanel;
    auto& Assets=Life->Assets;
    const auto Car=Assets.Car();
    const auto Pet=Assets.Pet();
    const bool Market=!bRoad && Nearby()==Bazaar;
    const int Day=Life->Snapshot().Meta.Day;
    if (Action==A::Travel)
    {
        TravelTab=FMath::Clamp(Index,0,2);
        if (TravelTab==2 && (!Pet.Row || bDriving)) TravelTab=1;
        TravelPick=TravelTab==0?FMath::Max(1,Car.Id):FMath::Max(1,Pet.Id);
        bConfirmDeal=false;
        Show(P::Travel);
        NoticeTime=0;
        return;
    }
    if (Panel==P::Travel)
    {
        if (Action==A::Inspect)
        {
            if ((TravelTab==0 && Assets.Model(Index)) || (TravelTab==1 && Assets.Breed(Index))) TravelPick=Index;
            bConfirmDeal=false;
            return;
        }
        if (Action==A::PetCare && !bDriving && TravelTab==2 && Index>=0 && Index<=3)
        {
            Inform(Assets.Care(static_cast<JiangAn::EPetCare>(Index)).Message);
            return;
        }
        if (Action==A::PayCar) { Inform(Assets.PayFees().Message); return; }
        if (Action==A::Deal && TravelTab<2 && Market && Life->Snapshot().Meta.Hour<23)
        {
            bConfirmDeal=true;
            return;
        }
        if (Action==A::ConfirmDeal && bConfirmDeal && TravelTab<2 && Market && Life->Snapshot().Meta.Hour<23)
        {
            bConfirmDeal=false;
            const bool Cars=TravelTab==0;
            if ((Cars && Car.Row && Car.Id!=TravelPick) || (!Cars && Pet.Row && Pet.Id!=TravelPick)) return;
            const auto Result=Cars?(Car.Row?Assets.SellCar():Assets.BuyCar(TravelPick)):
                Pet.Row?Assets.Rehome():Assets.BuyPet(TravelPick);
            if (Result.Ok && !Cars) TravelTab=Pet.Row?1:2;
            Inform(Result.Message);
            return;
        }
        if (Action==A::Access && !bRoad && !IsBuilding(Room))
        {
            bRoad=true;
            RoadAt=Index?Assets.RoadLength:0;
            RoadSign=Index?-1:1;
            RoadLane=Car.Row && Car.Lane>0?-115:115;
            RoadGoal=-1;
            RoadSpeed=0;
            bCargo=false;
            Show(P::Street);
            PlaceOnRoad();
            Inform(AtVehicle()?TEXT("按 E 上车，或点击下方按钮"):TEXT("沿桥步行，点击找车可以走到停车处"));
            return;
        }
    }
    if (!bRoad || Panel!=P::Street) return;
    if (Action==A::Board)
    {
        if (bDriving)
        {
            bDriving=false;
            RoadLane=Car.Lane+(Car.Lane>0?-115:115);
            Inform(TEXT("已停车，当前位置会随存档保留"));
        }
        else
        {
            if (!AtVehicle()) { Inform(TEXT("请靠近车辆 150 厘米内")); return; }
            if (!Car.Ready(Day)) { Inform(Car.Fees?TEXT("请先在车行页补清欠费"):TEXT("正在修理，明天可开")); return; }
            WaitAt=FMath::RoundToInt(RoadAt);
            WaitLane=FMath::RoundToInt(RoadLane);
            bDriving=true;
            RoadAt=Car.Distance;
            RoadLane=Car.Lane;
            RoadSign=Car.Heading;
            Inform(TEXT("W 前进  S 倒车  A / D 换道  ·  也可点击桥头自动驾驶"));
        }
        bCargo=false;
        RoadGoal=-1;
        RoadSpeed=0;
        PlaceOnRoad();
    }
    if (Action==A::HeadTo)
    {
        RoadGoal=Index==1?0:Index==2?Assets.RoadLength:Index==3 && Car.Row?Car.Distance:-1;
        RoadSpeed=0;
        if (Index==3 && !bDriving && Car.Row) RoadLane=Car.Lane+(Car.Lane>0?-115:115);
        if (RoadGoal>=0 && RoadAt!=RoadGoal) RoadSign=RoadGoal>RoadAt?1:-1;
        bCargo=false;
        NoticeTime=0;
    }
    if (Action==A::UTurn && bDriving)
    {
        RoadSpeed=0;
        RoadGoal=-1;
        RoadSign=-RoadSign;
        PlaceOnRoad();
    }
    if (Action==A::BackToStreet && !bDriving)
    {
        if (RoadAt<=150 || RoadAt>=Assets.RoadLength-150) TransferToStreet();
        else Inform(TEXT("先步行到任一桥头，再回街区"));
    }
    if (Action==A::Freight && bDriving) { bCargo=!bCargo; RoadGoal=-1; RoadSpeed=0; }
    if (Action==A::Cargo && bDriving)
    {
        const auto Result=Assets.LoadCargo(Index);
        if (Result.Ok) bCargo=false;
        Inform(Result.Message);
    }
    if (Action==A::DropOff && bDriving)
    {
        RoadGoal=-1;
        RoadSpeed=0;
        Inform(Assets.Deliver().Message);
    }
}
