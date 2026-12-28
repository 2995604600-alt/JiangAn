#pragma once

#include "CoreMinimal.h"

namespace JiangAn
{
// 独立配置，不属于 12 张内容表。开摊总价仍只取 stall.json 的 L1。
struct FGameRules
{
    int32 InitialCash, InitialEnergy, InitialFocus, InitialMood, InitialFood;
    int32 DaysPerSeason, SkillCap, SecondSkillCap;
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

struct FGameplayRow
{
    FName Id;
    FString Name, Unlock, Loop, Save;
    int32 Recipes, Plots, Fish, Herbs, Tools;
};

struct FInteriorRow
{
    FName Id;
    FString Name, Building, Size;
    int32 DisplaySlots, Garden;
    FString Type, Func;
};
}
