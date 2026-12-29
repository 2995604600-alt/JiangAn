#pragma once

#include "CoreMinimal.h"

namespace JiangAn
{
// 独立配置，不属于 12 张内容表。开摊总价仍只取 stall.json 的 L1。
struct FGameRules
{
    int32 InitialCash, InitialEnergy, InitialFocus, InitialMood, InitialFood;
    int32 DaysPerSeason, RainPercent[4], SkillCap, SecondSkillCap;
    double SkillRate, ReputationRate;
    int32 LowEnergyThreshold;
    double LowEnergyMultiplier;
    int32 DailyCommission, StallFee, StarterTools, StarterParts;
    int32 LowFocusThreshold, LowMoodThreshold;
    double WarningRatio;
    int32 HungerThreshold;
    double HungryRecovery, LowMoodCommission;
    int32 PhysicalThreshold, SickAfterDays, SickDays;
    double SickMultiplier;
    int32 WorkHoursBase, WorkHoursTrained, WorkHoursMax, OverworkEnergy, OverworkMood;
    double OverworkMultiplier;
    int32 ReputationCap, DecayDays, CommissionReputation;
    int32 OpenSkill, CanopySkill, CabinetSkill, DoubleStallSkill;
    double SupplyRate;
    int32 BasicMeal, RegularMeal, PremiumMeal;
    int32 InnPrice, MonthlyRent, Utilities, RentDays;
    int32 ContractSkill, ContractPay, ContractFine;
    int32 InvestmentSkill, InvestmentCost, Dividend;
    int32 BaseCargo, ExtraBoxPay, CarRepair, DeliveryHalfHours, PetTrustMid,
          PetTrustHigh, PetMoodLow, PetMoodMid, PetMoodHigh, OrangeExtra,
          PetMeal, PetPats, PetPatTrust, PetPlayMood, PetNeglectDays,
          PetLostDays, PetTrustLoss, PetHungerLimit, PetHungerLoss, HostMeal,
          HostFriendship, ShelfSlots;
};

// JSON 字段原样保留。效果和条件为策划文本，核心层不解析玩法。
struct FItemRow
{
    FName Id;
    FString Name;
    int32 Price;
    FString Effect, Shop, Kind, KindName, UseWhen, Slot, Use;
    TOptional<bool> Consumable;
};

struct FFurnitureRow
{
    FName Id;
    FString Name;
    int32 Price;
    FString Effect, Group;
};

struct FHouseRow
{
    FName Id;
    FString Name, Building;
    int32 Tier, X0, X1, Downpay, Full, Monthly, Months, Rent;
    TOptional<FString> Room;
    FString Note;
};

struct FStallRow
{
    int32 Level;
    FString Name;
    int32 Cost;
    double Multiplier;
    int32 Upkeep;
};

struct FCarRow
{
    FName Id;
    FString Asset, Tier, Name;
    int32 Price;
    double SpeedBonus;
    int32 CargoBonus, MaintPerDay;
};

struct FPetRow
{
    FName Id;
    FString Asset, Species, Name;
    int32 Price, FoodPerDay, MoodBonus;
    FString Special;
};

struct FRenovationRow
{
    FString Level;
    int32 CumCost, Mood;
    FString Unlock;
};

struct FDisplayRow
{
    FString Name, From, Needs;
    int32 Mood;
};

struct FVisitorRow
{
    FString Text, Cond, Effect;
};

struct FCapSource
{
    FString What, Where, Cost;
    int32 Gain, PerWeek, Cap;
};

struct FCapUnlock
{
    int32 At;
    FString What, Effect;
};

struct FCapRow
{
    FName Key;
    int32 Base, Max, WeeklyGain;
    TArray<FCapSource> Sources;
    TArray<FCapUnlock> Unlocks;
    FString MaxAt, Hidden;
    TOptional<bool> Grows;
};

struct FContactEvent
{
    FString Scene, Summary, Result;
    int32 Minimum, Respect, Close, Debt, Skill, Tools, Cash, Energy, Food, Focus, Mood, Rep, Friend, Cure;
    FString RequiredFlag;
};

struct FContactLine
{
    FString When, Text;
};

struct FContact
{
    FName Id;
    FString Name, Site, Likes;
    int32 Stop, Axis, Respect, Close, Debt;
    TArray<FContactEvent> Events;
    TArray<FContactLine> Lines;
    FString WorkType;
};

struct FHeartEvent
{
    FString Trigger, Scene;
    int32 Gain;
};
struct FRomance
{
    int32 Playthrough;
    TArray<FHeartEvent> Events;
};

struct FStoryRules
{
    int32 MarketRep, SellerClose, HiddenDay, HiddenGain, ToolCap;
    int32 GatherGoal, ParkMood, AxisWeight, AlbumSize, EarlyEnd;
    int32 EveningStart, EveningEnd, NightStart, CoastStart, FriendGain;
    int32 LookTime, LookMood, LookRain;
    int32 Affiliate, AffiliateFriend, KeepPercent, Postage, ShopSkill;
    int32 ShopFriend, HomeFriend, HillFriend, Crossings, Community;
    int32 ChapterCash, ChapterRep, SecondCash, SkillKeep, TrainingKeep;
    int32 RepLoss, RemindDay, RemindInterval, CableFare, CableClose;
    int32 CableTime, BusFare, MarketSkill, MarketOpen, MarketClose;
    int32 Batch, Units, Price, WarmHour, HotHour;
    int32 WarmLoss, HotLoss, RainLoss, NetOpen, BathOpen;
    int32 CafeOpen, Loan, FriendCap, AxisCap, WorkRespect;
    int32 ChatFocus, ChatMood, GoodMood, ChatGain, HelpEnergy;
    int32 HelpTime, HelpDebt, HelpMood, HeartStart, Lover;
    int32 Engage, DateTime, DateEnergy, DateFocus, DateMood;
    int32 DateGain, WeeklyDates, QuestBase, QuestStep, QuestMood;
    int32 SortCost, SortFood, SortWage, SortHours, SortClose;
    int32 FixCost, FixFood, FixWage, FixHours, FixClose;
    int32 FixMood, MinMood;
};

struct FHiddenScene
{
    int32 Stop, Axis;
    FString Text;
};

struct FRelationRules
{
    FStoryRules Story;
    TArray<FName> Goods;
    TArray<FHiddenScene> Hidden;
    int32 DailyLimit, DecayDays, Decay, Trust, Finale, HeartGap;
    TArray<FContact> People;
    TMap<FName, FRomance> Romance;
};

struct FActivityOption
{
    FString Name, Output, Tool, Purchase;
    int32 Energy, Food, Focus, Mood, Fee, Days, Quantity, Cure, Base;
    TArray<FString> Inputs;
    TArray<int32> CatchIds;
};

struct FFisheryRules
{
    int32 Chance, BookBonus, RareChance, Respect, Ticket, Deposit, Rental, Pack, Uses;
    TArray<int32> Buyback;
};

struct FGameplayRow
{
    FName Id;
    FString Name, Unlock, Loop, Save;
    int32 Recipes, Plots, Fish, Herbs, Tools;
    int32 HalfHours, Stamina, Skill, WiltDays, BrewHalfHours;
    FString Permit;
    TArray<FActivityOption> Actions;
    FFisheryRules Fishery;
};

struct FInteriorRow
{
    FName Id;
    FString Name, Building, Size;
    int32 DisplaySlots, Garden;
    FString Type, Func;
};
}
