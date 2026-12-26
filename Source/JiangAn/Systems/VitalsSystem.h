#pragma once

#include "../Core/EventBus.h"
#include "../Core/SaveSystem.h"

namespace JiangAn
{
enum class EStatKind { Stamina, Focus, Mood, Hunger };
enum class EGrowth { Gym, Morning, Read, FinishBook, Display, Scene, Custom, Friendship, Secret };
enum class ERecovery { None = -1, River, Lodging, Food, Rest };

struct FStat
{
    int32 Value, Cap;
    bool IsWarning() const;
};

class FVitalsSystem
{
public:
    FVitalsSystem(FSaveGame& Save, FEventBus& Bus);
    FStat Get(EStatKind Kind) const;
    void Adjust(EStatKind Kind, int32 Delta);
    int32 AddCap(EStatKind Kind, EGrowth Source);
    int32 UnlockTier(EStatKind Kind) const;
    int32 SafeHours() const;
    ERecovery RecoveryStop() const;
    void EatNoodles();
    void Sleep();
    void OnHour(int32 Hour);
    void OnDay(int32 Day);

private:
    FSaveGame& State;
    FEventBus& Events;
};
}
