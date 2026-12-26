#include "Calendar.h"
#include "EventBus.h"

namespace JiangAn
{
TOptional<ESeason> FCalendar::Season(int32 DaysPerSeason) const
{
    if (DaysPerSeason <= 0) return {};
    return static_cast<ESeason>(((CurrentDay - 1) / DaysPerSeason) % 4);
}

bool FCalendar::IsValid(int32 Day, int32 Hour)
{
    return Day >= 1 && Day <= LastDay && Hour >= FirstHour && Hour <= LastHour;
}

bool FCalendar::Restore(int32 Day, int32 Hour)
{
    if (!IsValid(Day, Hour)) return false;
    CurrentDay = Day;
    CurrentHour = Hour;
    return true;
}

bool FCalendar::Tick(FEventBus& Events)
{
    if (CurrentHour == LastHour) return NextDay(Events);
    ++CurrentHour;
    Events.Publish(EGameEvent::HourChanged, {{}, CurrentHour, CurrentDay, CurrentHour});
    return true;
}

bool FCalendar::NextDay(FEventBus& Events)
{
    if (CurrentDay == LastDay) return false;
    ++CurrentDay;
    CurrentHour = FirstHour;
    Events.Publish(EGameEvent::DayChanged, {{}, CurrentDay, CurrentDay, CurrentHour});
    Events.Publish(EGameEvent::HourChanged, {{}, CurrentHour, CurrentDay, CurrentHour});
    return true;
}
}
