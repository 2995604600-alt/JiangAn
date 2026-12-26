#pragma once

#include "CoreMinimal.h"
#include "Calendar.h"
#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace JiangAn
{
enum class EResume { Fresh, Current, Pending, Backup, Damaged };

struct FSaveMeta
{
    int32 Day = 1, Hour = FCalendar::FirstHour, PlaySeconds = 0;
    int32 Playthrough = 1;
};

struct FSaveVitals
{
    int32 Energy = 0, Food = 0, Mood = 0;
    // 旧档没有精力值。未初始化的精力留给状态系统，核心层不推断初始值。
    TOptional<int32> Focus;
    int32 EnergyCap = 100, FoodCap = 100, MoodCap = 100, FocusCap = 100;
};

struct FSaveReceipt
{
    int32 Day, Hour, Kind, Customer, Quantity, Amount;
};

struct FSaveFreight
{
    int32 Trips = 0, Total = 0, Day = 0, Hour = 0, Type = 0, Stars = 0, Paid = 0;
};

struct FSaveEconomy
{
    int32 Cash = 0, Skill = 0, Stall = 0, Stock = 6, Tools = 0, Price = 1;
    int32 Sales = 0, Profit = 0, PartsPaid = 0;
    std::vector<FSaveReceipt> Receipts;
    FSaveFreight Freight;
};

struct FSaveRelations
{
    // 仅保留 JA2 起的旧档槽位，不能用作新人物的索引。
    std::array<int32, 6> Bond{}, Visit{};
};

struct FSaveStory
{
    int32 Story = 0, BookStep = 0, BookHelp = 0, BookDay = 0, Recommended = 0, GroupDay = 0;
};

// JA9。训练按自然周清零，心情来源按整个周目计数。
struct FSaveProgress
{
    int32 EnergyGain = 0, FocusGain = 0, HalfHour = 0;
    std::array<int32, 4> Training{}; // 健身、晨练、读书、读完
    std::array<int32, 5> MoodAwards{}; // 摆放、场景、装修、交情、支线
    int32 TiredDays = 0, SickDays = 0, WorkHours = 0, Overworked = 0;
    std::array<int32, 2> Reputation{}, LastContact{}; // 北岸、对岸
    int32 SettledDay = 0, StallFunds = 0, ContractWeek = 0, Invested = 0, RentUntil = 0;
};

struct FSaveGame
{
    static constexpr int32 Version = 9;
    FSaveGame();
    FSaveMeta Meta;
    FSaveVitals Vitals;
    FSaveEconomy Economy;
    std::map<std::string, int32> Assets, Inventory;
    FSaveRelations Relations;
    FSaveStory Story;
    FSaveProgress Progress;
};

class FSaveSystem
{
public:
    using FPath = std::filesystem::path;
    static bool Deserialize(std::string_view Data, FSaveGame& Out);
    static bool Load(const FPath& Path, FSaveGame& Out);
    static bool Save(const FPath& Path, const FSaveGame& State);
    static EResume Resume(const FPath& Path, FSaveGame& Out);
};
}
