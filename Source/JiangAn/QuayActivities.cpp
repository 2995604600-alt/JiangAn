#include "RiverMode.h"
#include "QuayStops.h"

using namespace Quay;

int32 AQuayWalker::ActivityStop() const
{
    constexpr int32 StopsByLine[]={Inn,Inn,Park,Bazaar,Dock};
    return StopsByLine[ActivityTab];
}

bool AQuayWalker::AtActivity() const
{
    if (bRoad) return false;
    if (ActivityTab==1) return Room==28 || Room==Terrace;
    if (ActivityTab==0 && IsHome(Room)) return Room!=Terrace;
    return !IsBuilding(Room) && Nearby()==ActivityStop();
}

void AQuayWalker::Activity(EQuayAction Action,int32 Index)
{
    using A=EQuayAction;
    using P=EQuayPanel;
    if (bRoad) return;
    if (Action==A::Activities)
    {
        if (Index==INDEX_NONE)
        {
            if (Panel==P::Activities) { Act(A::Close); return; }
            Index=Room==Terrace?1:Nearby()==Park?2:Nearby()==Bazaar?3:Nearby()==Dock?4:0;
        }
        if (Index<0 || Index>4) return;
        ActivityTab=Index;
        RecipeIndex=0;
        PlotIndex=1;
        Show(P::Activities);
        NoticeTime=0;
    }
    if (Panel!=P::Activities) return;
    const auto Type=static_cast<JiangAn::EActivity>(ActivityTab);
    const auto& Line=Life->Activities.Line(Type);
    const int32 Unit=IsHome(Room)?UnitOf(Room):0;
    ActivityNote.Empty();
    if (Action==A::Recipe && Line.Actions.IsValidIndex(Index)) RecipeIndex=Index;
    if (Action==A::GardenPlot && Index>0 && Index<=Life->Activities.Plots(Unit)) PlotIndex=Index;
    if (Action==A::Produce)
    {
        if (!AtActivity())
        {
            if (IsHome(Room) && ActivityTab<=1) { Show(P::Action); return; }
            if (ActivityTab==1) Act(A::Go,Inn);
            else Approach(ActivityStop(),P::Activities);
            return;
        }
        if (ActivityTab==2) Life->Activities.SeedFishing(FMath::RandRange(1,1000000000));
        const auto Result=Life->Activities.Perform(Type,RecipeIndex,Unit,PlotIndex);
        ActivityNote=Result.Message;
        if (Result.Ok) Record(ActivityNote);
    }
    const auto Plot=Life->Activities.Plot(Unit,PlotIndex);
    if (ActivityTab==1 && Plot.Seed) RecipeIndex=Plot.Seed-1;
}
