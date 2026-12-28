#include "DataTable.h"
#include "Misc/FileHelper.h"
#include <rapidjson/document.h>
#include <cstring>
#include <initializer_list>

namespace JiangAn
{
namespace
{
using FJson = rapidjson::Value;

const FJson& Field(const FJson& Object, const char* Key)
{
    static const FJson Missing;
    if (!Object.IsObject()) return Missing;
    auto It = Object.FindMember(Key);
    return It == Object.MemberEnd() ? Missing : It->value;
}

bool ReadJson(const FString& Path, rapidjson::Document& Doc, FString& Error)
{
    FString Content;
    if (!FFileHelper::LoadFileToString(Content, *Path))
    {
        Error = TEXT("Cannot read ") + Path;
        return false;
    }
    Doc.Parse<rapidjson::kParseValidateEncodingFlag>(TCHAR_TO_UTF8(*Content));
    if (Doc.HasParseError() || !Doc.IsObject())
    {
        Error = TEXT("Invalid JSON object: ") + Path;
        return false;
    }
    return true;
}

// schema 负责必填与范围。解码器另外验证 C++ 目标类型，避免缺失的可选字段触发 JSON 断言。
struct FReader
{
    const FJson& Object;
    bool Valid = true;
    bool RequireNumbers = false;

    FString Str(const char* Key)
    {
        const auto& V = Field(Object, Key);
        if (V.IsString() && std::strlen(V.GetString()) == V.GetStringLength())
            return UTF8_TO_TCHAR(V.GetString());
        if (Object.HasMember(Key)) Valid = false;
        return {};
    }

    FName Id(const char* Key = "id")
    {
        const FString Value = Str(Key);
        if (Value.IsEmpty() || Value.Len() >= NAME_SIZE)
        {
            Valid = false;
            return {};
        }
        return FName(*Value);
    }

    int32 Int(const char* Key)
    {
        const auto& V = Field(Object, Key);
        if (V.IsInt()) return V.GetInt();
        if (RequireNumbers || Object.HasMember(Key)) Valid = false;
        return 0;
    }

    double Number(const char* Key)
    {
        const auto& V = Field(Object, Key);
        if (V.IsNumber()) return V.GetDouble();
        if (RequireNumbers || Object.HasMember(Key)) Valid = false;
        return 0;
    }

    TOptional<bool> Bool(const char* Key)
    {
        const auto& V = Field(Object, Key);
        if (V.IsBool()) return V.GetBool();
        if (Object.HasMember(Key)) Valid = false;
        return {};
    }
};

bool DecodeRules(const FJson& Object, const FStallRow* First, FGameRules& Rules)
{
    FReader R{Object};
    R.RequireNumbers = true;
    Rules = {R.Int("initialCash"), R.Int("initialEnergy"), R.Int("initialFocus"),
             R.Int("initialMood"), R.Int("initialFood"), R.Int("daysPerSeason"),
             R.Int("skillCap"), R.Int("secondSkillCap"), R.Number("skillRate"),
             R.Number("reputationRate"), R.Int("lowEnergyThreshold"), R.Number("lowEnergyMultiplier"),
             R.Int("dailyCommission"), R.Int("stallFee"), R.Int("starterTools"), R.Int("starterParts"),
             R.Int("lowFocusThreshold"), R.Int("lowMoodThreshold"), R.Number("warningRatio"),
             R.Int("hungerThreshold"), R.Number("hungryRecovery"), R.Number("lowMoodCommission"),
             R.Int("physicalThreshold"), R.Int("sickAfterDays"), R.Int("sickDays"), R.Number("sickMultiplier"),
             R.Int("workHoursBase"), R.Int("workHoursTrained"), R.Int("workHoursMax"),
             R.Int("overworkEnergy"), R.Int("overworkMood"), R.Number("overworkMultiplier"),
             R.Int("reputationCap"), R.Int("decayDays"), R.Int("commissionReputation"),
             R.Int("openSkill"), R.Int("canopySkill"), R.Int("cabinetSkill"), R.Int("doubleStallSkill"),
             R.Number("supplyRate"),
             R.Int("basicMeal"), R.Int("regularMeal"), R.Int("premiumMeal"),
             R.Int("innPrice"), R.Int("monthlyRent"), R.Int("utilities"), R.Int("rentDays"),
             R.Int("contractSkill"), R.Int("contractPay"), R.Int("contractFine"),
             R.Int("investmentSkill"), R.Int("investmentCost"), R.Int("dividend"),
             R.Int("baseCargo"), R.Int("extraBoxPay"), R.Int("carRepair"),
             R.Int("deliveryHalfHours"), R.Int("petTrustMid"), R.Int("petTrustHigh"),
             R.Int("petMoodLow"), R.Int("petMoodMid"), R.Int("petMoodHigh"),
             R.Int("orangeExtra"), R.Int("petMeal"), R.Int("petPats"),
             R.Int("petPatTrust"), R.Int("petPlayMood"), R.Int("petNeglectDays"),
             R.Int("petLostDays"), R.Int("petTrustLoss"), R.Int("petHungerLimit"),
             R.Int("petHungerLoss"), R.Int("hostMeal"), R.Int("hostFriendship"),
             R.Int("shelfSlots")};
    for (double Rate : {Rules.WarningRatio, Rules.HungryRecovery, Rules.LowMoodCommission, Rules.SupplyRate,
                        Rules.SickMultiplier, Rules.OverworkMultiplier})
        if (!(Rate > 0 && Rate <= 1)) return false;
    for (int32 Value : {Rules.SickAfterDays, Rules.SickDays, Rules.WorkHoursBase, Rules.WorkHoursTrained,
                        Rules.WorkHoursMax, Rules.OverworkEnergy,
                        Rules.OverworkMood, Rules.ReputationCap, Rules.DecayDays, Rules.CommissionReputation,
                        Rules.OpenSkill, Rules.CanopySkill, Rules.CabinetSkill, Rules.DoubleStallSkill,
                        Rules.BasicMeal, Rules.RegularMeal, Rules.PremiumMeal, Rules.InnPrice, Rules.MonthlyRent,
                        Rules.Utilities, Rules.RentDays, Rules.ContractSkill, Rules.ContractPay, Rules.ContractFine,
                        Rules.InvestmentSkill, Rules.InvestmentCost, Rules.Dividend,
                        Rules.BaseCargo, Rules.ExtraBoxPay, Rules.CarRepair,
                        Rules.DeliveryHalfHours, Rules.PetTrustMid, Rules.PetTrustHigh,
                        Rules.PetMoodLow, Rules.PetMoodMid, Rules.PetMoodHigh,
                        Rules.OrangeExtra, Rules.PetMeal, Rules.PetPats,
                        Rules.PetPatTrust, Rules.PetPlayMood, Rules.PetNeglectDays,
                        Rules.PetLostDays, Rules.PetTrustLoss, Rules.PetHungerLimit,
                        Rules.PetHungerLoss, Rules.HostMeal, Rules.HostFriendship,
                        Rules.ShelfSlots})
        if (Value <= 0 || Value > 1000000) return false;
    for (int32 Value : {Rules.InitialEnergy, Rules.InitialFocus, Rules.InitialMood, Rules.InitialFood,
                        Rules.LowEnergyThreshold, Rules.LowFocusThreshold, Rules.LowMoodThreshold,
                        Rules.HungerThreshold, Rules.PhysicalThreshold})
        if (Value < 0 || Value > 100) return false;
    return R.Valid && Rules.PetTrustMid < Rules.PetTrustHigh && Rules.PetTrustHigh <= 100 &&
           Rules.PetNeglectDays < Rules.PetLostDays && Rules.PetMeal <= 100 && Rules.ShelfSlots == 6 &&
           Rules.BaseCargo + 6 <= 8 && Rules.DeliveryHalfHours <= 32 &&
           Rules.WorkHoursBase <= Rules.WorkHoursTrained && Rules.WorkHoursTrained <= Rules.WorkHoursMax &&
           Rules.InitialCash >= 0 && Rules.InitialCash <= 1000000000 &&
           Rules.DaysPerSeason > 0 && Rules.SkillCap >= 5 && Rules.SecondSkillCap >= Rules.SkillCap &&
           Rules.SkillRate > 0 && Rules.ReputationRate > 0 &&
           Rules.LowEnergyMultiplier > 0 && Rules.LowEnergyMultiplier <= 1 && Rules.DailyCommission >= 0 &&
           First && Rules.StallFee >= 0 && Rules.StarterTools >= 0 && Rules.StarterParts >= 0 &&
           static_cast<int64>(Rules.StallFee) + Rules.StarterTools + Rules.StarterParts == First->Cost;
}

FName Decode(FReader& R, FItemRow& V)
{
    V = {R.Id(), R.Str("name"), R.Int("price"), R.Str("effect"), R.Str("shop"),
         R.Str("kind"), R.Str("kindName"), R.Str("useWhen"), R.Str("slot"), R.Str("use"), R.Bool("consumable")};
    return V.Id;
}

FName Decode(FReader& R, FFurnitureRow& V)
{
    V = {R.Id(), R.Str("name"), R.Int("price"), R.Str("effect"), R.Str("group")};
    return V.Id;
}

FName Decode(FReader& R, FHouseRow& V)
{
    V = {R.Id(), R.Str("name"), R.Str("building"), R.Int("tier"), R.Int("x0"), R.Int("x1"),
         R.Int("downpay"), R.Int("full"), R.Int("monthly"), R.Int("months"), R.Int("rent"), {}, R.Str("note")};
    if (!Field(R.Object, "room").IsNull()) V.Room = R.Str("room");
    return V.Id;
}

int32 Decode(FReader& R, FStallRow& V)
{
    V = {R.Int("level"), R.Str("name"), R.Int("cost"), R.Number("mult"), R.Int("upkeep")};
    return V.Level;
}

FName Decode(FReader& R, FCarRow& V)
{
    V = {R.Id(), R.Str("asset"), R.Str("tier"), R.Str("name"), R.Int("price"),
         R.Number("speedBonus"), R.Int("cargoBonus"), R.Int("maintPerDay")};
    return V.Id;
}

FName Decode(FReader& R, FPetRow& V)
{
    V = {R.Id(), R.Str("asset"), R.Str("species"), R.Str("name"), R.Int("price"),
         R.Int("foodPerDay"), R.Int("moodBonus"), R.Str("special")};
    return V.Id;
}

FString Decode(FReader& R, FRenovationRow& V)
{
    V = {R.Str("level"), R.Int("cumCost"), R.Int("mood"), R.Str("unlock")};
    return V.Level;
}

FString Decode(FReader& R, FDisplayRow& V)
{
    V = {R.Str("name"), R.Str("from"), R.Str("needs"), R.Int("mood")};
    return V.Name;
}

FString Decode(FReader& R, FVisitorRow& V)
{
    V = {R.Str("text"), R.Str("cond"), R.Str("effect")};
    return V.Text;
}

FName Decode(FReader& R, FCapRow& V)
{
    V = {R.Id("key"), R.Int("base"), R.Int("max"), R.Int("weeklyGain"), {}, {},
         R.Str("maxAt"), R.Str("hidden"), R.Bool("grows")};
    for (const char* Key : {"sources", "unlocks"})
    {
        if (!R.Object.HasMember(Key)) continue;
        const auto& List = R.Object[Key];
        if (!List.IsArray()) { R.Valid = false; break; }
        for (const auto& Entry : List.GetArray())
        {
            if (!Entry.IsObject()) { R.Valid = false; break; }
            FReader Part{Entry};
            if (std::strcmp(Key, "sources") == 0)
            {
                V.Sources.Add(FCapSource{Part.Str("what"), Part.Str("where"), Part.Str("cost"),
                                         Part.Int("gain"), Part.Int("perWeek"), Part.Int("cap")});
            }
            else V.Unlocks.Add(FCapUnlock{Part.Int("at"), Part.Str("what"), Part.Str("effect")});
            if (!Part.Valid) R.Valid = false;
        }
    }
    return V.Key;
}

FName Decode(FReader& R, FGameplayRow& V)
{
    V = {R.Id(), R.Str("name"), R.Str("unlock"), R.Str("loop"), R.Str("save"),
         R.Int("recipes"), R.Int("plots"), R.Int("fish"), R.Int("herbs"), R.Int("tools")};
    return V.Id;
}

FName Decode(FReader& R, FInteriorRow& V)
{
    V = {R.Id(), R.Str("name"), R.Str("building"), R.Str("size"), R.Int("displaySlots"),
         R.Int("garden"), R.Str("type"), R.Str("func")};
    return V.Id;
}

bool MatchesSchema(const FJson& Row, const FJson& Spec)
{
    if (!Row.IsObject()) return false;
    for (const auto& Key : Spec["required"].GetArray())
        if (!Key.IsString() || !Row.HasMember(Key)) return false;

    const auto& PK = Field(Row, Spec["primaryKey"].GetString());
    if (!PK.IsInt() && !(PK.IsString() && PK.GetStringLength())) return false;
    for (const auto& Range : Spec["range"].GetObject())
    {
        const auto& Bounds = Range.value;
        if (!Bounds.IsArray() || Bounds.Size() != 2 || !Bounds[0].IsNumber() || !Bounds[1].IsNumber())
            return false;
        if (!Row.HasMember(Range.name)) continue;
        const auto& V = Row[Range.name];
        if (!V.IsNumber() || V.GetDouble() < Bounds[0].GetDouble() || V.GetDouble() > Bounds[1].GetDouble())
            return false;
    }
    return true;
}

template<class Key, class Row>
bool LoadTable(const FString& Directory, const FJson& Schema, const char* Name,
               TMap<Key, Row>& Out, TMap<FString, int32>& Counts, FString& Error, TArray<Key>* Order = nullptr)
{
    const FString TableName = UTF8_TO_TCHAR(Name);
    rapidjson::Document Doc;
    if (!ReadJson(Directory / (TableName + TEXT(".json")), Doc, Error)) return false;
    const auto& Spec = Field(Schema, Name);
    const auto& Rows = Field(Doc, "rows");
    const auto& Expected = Field(Spec, "expectedCount");
    if (!Expected.IsUint() || !Field(Spec, "primaryKey").IsString() || !Field(Spec, "required").IsArray() ||
        !Field(Spec, "range").IsObject() || Field(Doc, "table") != Name || !Rows.IsArray() ||
        Rows.Size() != Expected.GetUint() || Field(Doc, "count") != Expected)
    {
        Error = TableName + TEXT(": invalid schema, table name or row count");
        return false;
    }

    for (const auto& Object : Rows.GetArray())
    {
        if (!MatchesSchema(Object, Spec))
        {
            Error = FString::Printf(TEXT("%s[%d]: schema violation"), *TableName, Out.Num());
            return false;
        }
        FReader Reader{Object};
        Row Value{};
        const auto Id = Decode(Reader, Value);
        if (!Reader.Valid || Out.Contains(Id))
        {
            Error = FString::Printf(TEXT("%s[%d]: invalid field type or duplicate key"), *TableName, Out.Num());
            return false;
        }
        if (Order) Order->Add(Id);
        Out.Add(Id, MoveTemp(Value));
    }
    Counts.Add(TableName, Out.Num());
    Error.Empty();
    return true;
}
}

TUniquePtr<const FDataTable> FDataTable::Load(const FString& Directory, FString& Error)
{
    rapidjson::Document Doc;
    if (!ReadJson(Directory / TEXT("schema.json"), Doc, Error)) return nullptr;
    const auto& Schema = Field(Doc, "tables");
    TUniquePtr<FDataTable> Result(new FDataTable);
    auto Read = [&](const char* Name, auto& Rows) {
        return LoadTable(Directory, Schema, Name, Rows, Result->RowCounts, Error);
    };
    if (!LoadTable(Directory, Schema, "items", Result->Items, Result->RowCounts, Error, &Result->Catalog) || !Read("furniture", Result->Furniture) ||
        !Read("houses", Result->Houses) || !Read("stall", Result->Stalls) ||
        !Read("cars", Result->Cars) || !Read("pets", Result->Pets) ||
        !Read("renovation", Result->Renovations) || !Read("display", Result->Displays) ||
        !Read("visitor", Result->Visitors) || !Read("caps", Result->Caps) ||
        !Read("gameplay", Result->Gameplay) || !Read("interiors", Result->Interiors)) return nullptr;
    if (Schema.MemberCount() != static_cast<unsigned>(Result->RowCounts.Num()))
    {
        Error = TEXT("Unexpected schema table");
        return nullptr;
    }
    rapidjson::Document Rules;
    if (!ReadJson(Directory / TEXT("rules.json"), Rules, Error)) return nullptr;
    for (int32 Level = 1; Level <= Result->Stalls.Num(); ++Level)
    {
        const auto* Row = Result->FindStall(Level);
        if (!Row || Row->Cost <= 0 || Row->Multiplier <= 0 || Row->Upkeep < 0)
        {
            Error = TEXT("stall.json: invalid price, multiplier, upkeep or level");
            return nullptr;
        }
    }
    for (const auto* Key : {TEXT("stamina"), TEXT("focus"), TEXT("mood"), TEXT("hunger")})
    {
        const auto* Cap = Result->FindCap(Key);
        if (!Cap || Cap->Base != 100 || Cap->Max < Cap->Base || Cap->Max > 150 || Cap->WeeklyGain < 0)
        {
            Error = TEXT("caps.json: invalid stat or growth limits");
            return nullptr;
        }
    }
    // JA9 按固定槽位保存来源次数。顺序变化时拒绝加载，以免串用额度。
    const auto CheckSources = [&](FName Key, std::initializer_list<FString> Names, int32 Max, int32 Weekly) {
        const auto& Cap = *Result->FindCap(Key);
        if (Cap.Max != Max || Cap.WeeklyGain != Weekly || Cap.Sources.Num() != static_cast<int32>(Names.size()))
            return false;
        int32 Index = 0;
        for (const auto& Name : Names)
        {
            const auto& Source = Cap.Sources[Index++];
            if (!(Source.What == Name) || Source.Gain <= 0 || (Weekly ? Source.PerWeek : Source.Cap) <= 0)
                return false;
        }
        return true;
    };
    if (!CheckSources(TEXT("stamina"), {TEXT("健身"), TEXT("晨练")}, 150, 6) ||
        !CheckSources(TEXT("focus"), {TEXT("读书"), TEXT("读完一本书")}, 150, 4) ||
        !CheckSources(TEXT("mood"), {TEXT("收藏摆放"), TEXT("特殊场景"), TEXT("定制装修"),
                                     TEXT("交情达到5"), TEXT("隐藏支线")}, 150, 0) ||
        !CheckSources(TEXT("hunger"), {}, 100, 0) || Result->FindCap(TEXT("hunger"))->Grows.Get(true))
    {
        Error = TEXT("caps.json: invalid growth sources or limits");
        return nullptr;
    }
    if (!DecodeRules(Rules, Result->FindStall(1), Result->GameRules))
    {
        Error = TEXT("rules.json: invalid settings or opening costs do not match stall level 1");
        return nullptr;
    }
    return Result;
}
}
