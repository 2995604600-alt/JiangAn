#pragma once

#include "EconomySystem.h"
#include "VitalsSystem.h"
#include "ItemSystem.h"
#include "AssetSystem.h"
#include "HomeSystem.h"
#include "ActivitySystem.h"
#include "RelationSystem.h"
#include "StorySystem.h"

namespace JiangAn
{
// 一局共用一份已校验的存档。日历事件先更新日期和状态，再更新经济。
// 事件总线与订阅者同生命周期，重载时从读出的完整存档构造新会话。
class FLifeSession
{
public:
    explicit FLifeSession(FSaveGame Save = {});
    FLifeSession(const FLifeSession&) = delete;
    FLifeSession& operator=(const FLifeSession&) = delete;
    bool NextDay();
    bool Tick();
    bool AdvanceHalfHours(int32 Count);
    const FSaveGame& Snapshot() const { return State; }

private:
    FSaveGame State;
    FCalendar Clock;

public:
    FEventBus Events;
    FVitalsSystem Vitals;
    FEconomySystem Economy;
    FItemSystem Items;
    FAssetSystem Assets;
    FHomeSystem Home;
    FActivitySystem Activities;
    FRelationSystem Relations;
    FStorySystem Story;
};
}
