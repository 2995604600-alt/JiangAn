#pragma once

#include "CoreMinimal.h"

namespace Quay
{
enum EQuay { Dock, Chen, Noodles, Park, Inn, Gym, Books, Bazaar };
struct FQuayPoint { const TCHAR* Title; FVector Pos; };
inline const FQuayPoint Stops[] = {
    {TEXT("码头货栈"), {270,-1170,0}},
    {TEXT("陈伯"), {-215,-480,0}},
    {TEXT("兰姨面馆"), {270,0,0}},
    {TEXT("滨江公园"), {-215,520,0}},
    {TEXT("江湾旅社"), {270,1210,0}},
    {TEXT("半坡健身房"), {270,-605,0}},
    {TEXT("索道书局"), {270,605,0}},
    {TEXT("江畔集市"), {-201,-1240,0}}
};

// Room 29's upper terrace shares its deed and short-rest allowance.
constexpr int32 Terrace=129;
inline bool IsHome(int32 Room) { return (Room>=27 && Room<=29) || Room==Terrace; }
inline int32 UnitOf(int32 Room) { return Room==Terrace?29:Room; }
inline bool IsBuilding(int32 Stop) { return Stop==Gym || Stop==Books || IsHome(Stop); }
inline FVector Origin(int32 Room)
{
    if (Room==Gym) return FVector(12000,0,0);
    if (Room==Books) return FVector(12000,5000,0);
    if (IsHome(Room)) return FVector(12000,(Room==Terrace?5:Room-25)*5000.,0);
    return FVector::ZeroVector;
}
inline FVector RoomFloor(int32 Room,FVector Local)
{
    if (IsHome(Room))
    {
        const double D=Room==27?200.:Room==28?225.:250.;
        const double W=Room==27?200.:225.;
        return FVector(FMath::Clamp(Local.X,52.-D,D-65.),FMath::Clamp(Local.Y,72.-W,W-72.),0);
    }
    // Leave the racks, benches and bookcases outside the walkable rectangle.
    if (Room==Books) return FVector(FMath::Clamp(Local.X,-104.,28.),FMath::Clamp(Local.Y,-86.,88.),0);
    return FVector(FMath::Clamp(Local.X,-194.,90.),FMath::Clamp(Local.Y,-195.,195.),0);
}
}
