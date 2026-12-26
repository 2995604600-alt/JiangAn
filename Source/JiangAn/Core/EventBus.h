#pragma once

#include "CoreMinimal.h"
#include <functional>
#include <map>
#include <memory>

namespace JiangAn
{
enum class EGameEvent
{
    DayChanged, HourChanged,
    ItemPurchased, ItemUsed,
    HousePurchased, FurniturePlaced,
    JobFinished, StallUpgraded,
    RelationshipChanged, StoryFlagSet, CapChanged, TrainingElapsed
};

struct FEventPayload
{
    FName Id;
    int32 Value = 0;
    int32 Day = 0;
    int32 Hour = 0;
};

// 游戏线程同步派发。回调中取消订阅立即生效，新订阅从下一次 Publish 开始。
class FEventBus
{
public:
    using FHandler = std::function<void(const FEventPayload&)>;
    using FToken = uint64;
    FToken Subscribe(EGameEvent Event, FHandler Handler);
    bool Unsubscribe(FToken Token);
    void Publish(EGameEvent Event, const FEventPayload& Payload) const;

private:
    struct FListener
    {
        EGameEvent Event;
        std::shared_ptr<FHandler> Handler;
    };
    std::map<FToken, FListener> Listeners;
    FToken Next = 1;
};
}
