#pragma once

#include "CoreMinimal.h"

namespace Quay
{
enum EQuay { Dock, Chen, Noodles, Park, Inn, Gym, Books };
struct FQuayPoint { const TCHAR* Title; FVector Pos; };
inline const FQuayPoint Stops[] = {
    {TEXT("码头货栈"), {270,-1170,0}},
    {TEXT("陈伯"), {-215,-480,0}},
    {TEXT("兰姨面馆"), {270,0,0}},
    {TEXT("滨江公园"), {-215,520,0}},
    {TEXT("江湾旅社"), {270,1210,0}},
    {TEXT("半坡健身房"), {270,-605,0}},
    {TEXT("索道书局"), {270,605,0}}
};

// The two cutaway interiors share the same level but have separate, bounded floor space.
inline bool IsBuilding(int32 Stop) { return Stop==Gym || Stop==Books; }
inline FVector Origin(int32 Room)
{
    if (Room==Gym) return FVector(12000,0,0);
    if (Room==Books) return FVector(12000,5000,0);
    return FVector::ZeroVector;
}
inline FVector RoomFloor(int32 Room,FVector Local)
{
    // Leave the racks, benches and bookcases outside the walkable rectangle.
    if (Room==Books) return FVector(FMath::Clamp(Local.X,-104.,28.),FMath::Clamp(Local.Y,-86.,88.),0);
    return FVector(FMath::Clamp(Local.X,-194.,90.),FMath::Clamp(Local.Y,-195.,195.),0);
}
}
