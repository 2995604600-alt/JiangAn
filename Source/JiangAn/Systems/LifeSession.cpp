#include "LifeSession.h"
#include "../Core/DataTable.h"

namespace JiangAn
{
FLifeSession::FLifeSession(FSaveGame Save) : State(std::move(Save)), Vitals(State, Events), Economy(State, Events), Items(State, *this), Assets(State, *this), Home(State, *this), Activities(State, *this), Relations(State, *this), Story(State, *this)
{
    Clock.Restore(State.Meta.Day, State.Meta.Hour);
    Events.Subscribe(EGameEvent::ItemPurchased,[this](const FEventPayload& Event) { Story.Meal(Event.Id); Story.Discover(Event.Id); });
    Events.Subscribe(EGameEvent::DayChanged, [this](const FEventPayload& Event) {
        Vitals.OnDay(Event.Day);
        Economy.OnDay(Event.Day);
        Assets.OnDay();
        Home.OnDay();
        Activities.OnDay();
        // Yesterday's weather has already watered the gardens. Keep tomorrow stable across reloads.
        const auto& Rules=FDataTable::Get().Rules();
        const uint32 Draw=(uint32(Event.Day)*2654435761u+uint32(State.Meta.Playthrough)*43082u);
        if (int32((Draw>>8)%100)<Rules.RainPercent[int32(Clock.Season())]) State.Assets["quay.rain"]=1;
        else State.Assets.erase("quay.rain");
        Relations.OnDay();
        Story.OnDay();
    });
    Events.Subscribe(EGameEvent::HourChanged, [this](const FEventPayload& Event) {
        if (Event.Hour==19 && State.Meta.Hour<19 && Assets.Pet().Id==10 && Assets.Pet().Mood)
            Vitals.Adjust(EStatKind::Mood,2);
        Vitals.OnHour(Event.Hour);
    });
    Events.Subscribe(EGameEvent::TrainingElapsed, [this](const FEventPayload& Event) {
        AdvanceHalfHours(Event.Value);
    });
}

bool FLifeSession::AdvanceHalfHours(int32 Count)
{
    const int32 Remaining = (FCalendar::LastHour - Clock.Hour()) * 2 - State.Progress.HalfHour;
    if (Count <= 0 || Count > Remaining) return false;
    const int32 HalfHours = State.Progress.HalfHour + Count;
    State.Progress.HalfHour = HalfHours % 2;
    for (int32 I = 0; I < HalfHours / 2; ++I) Tick();
    return true;
}

bool FLifeSession::NextDay()
{
    if (Clock.Day() == FCalendar::LastDay) return false;
    // 休息日也要结算维护费和分红。现金不足时保留当天，允许补交工单。
    if (State.Progress.SettledDay != Clock.Day() && (State.Economy.Stall || State.Progress.Invested) &&
        !Economy.Settle({})) return false;
    return Clock.NextDay(Events);
}

bool FLifeSession::Tick()
{
    if (Clock.Hour() == FCalendar::LastHour) return NextDay();
    if (Clock.Hour() + 1 == FCalendar::LastHour && State.Progress.HalfHour) return false;
    return Clock.Tick(Events);
}
}
