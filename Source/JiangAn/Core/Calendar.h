#pragma once

#include "CoreMinimal.h"

namespace JiangAn
{
class FEventBus;

enum class ESeason { Spring, Summer, Autumn, Winter };

class FCalendar
{
public:
    static constexpr int32 FirstHour = 7;
    static constexpr int32 LastHour = 23;
    static constexpr int32 LastDay = 1000000;
    static constexpr int32 Week(int32 DayNumber) { return 1 + (DayNumber - 1) / 7; }

    int32 Day() const { return CurrentDay; }
    int32 Hour() const { return CurrentHour; }
    ESeason Season() const;
    TOptional<ESeason> Season(int32 DaysPerSeason) const;
    static bool IsValid(int32 Day, int32 Hour);
    bool Restore(int32 Day, int32 Hour);
    bool Tick(FEventBus& Events);
    bool NextDay(FEventBus& Events);

private:
    int32 CurrentDay = 1;
    int32 CurrentHour = FirstHour;
};
}
