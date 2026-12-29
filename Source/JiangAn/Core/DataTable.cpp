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

bool DecodeRelations(const FJson& Doc,FRelationRules& Out)
{
    FReader R{Doc};
    const auto& People=Field(Doc,"people");
    const auto& Romance=Field(Doc,"romance");
    if (!People.IsArray() || People.Size()!=25 || !Romance.IsArray() || Romance.Size()!=4) return false;
    const auto& Policy=Field(Doc,"story");
    const auto& Goods=Field(Doc,"goods");
    const auto& Hidden=Field(Doc,"hidden");
    if (!Policy.IsObject() || !Goods.IsArray() || Goods.Size()!=12 || !Hidden.IsArray() || Hidden.Size()!=15) return false;
    FReader Config{Policy,true,true};
    Out.Story.Affiliate=Config.Int("affiliate");
    Out.Story.AffiliateFriend=Config.Int("affiliateFriend");
    Out.Story.KeepPercent=Config.Int("keepPercent");
    Out.Story.Postage=Config.Int("postage");
    Out.Story.ShopSkill=Config.Int("shopSkill");
    Out.Story.ShopFriend=Config.Int("shopFriend");
    Out.Story.HomeFriend=Config.Int("homeFriend");
    Out.Story.HillFriend=Config.Int("hillFriend");
    Out.Story.Crossings=Config.Int("crossings");
    Out.Story.Community=Config.Int("community");
    Out.Story.ChapterCash=Config.Int("chapterCash");
    Out.Story.ChapterRep=Config.Int("chapterRep");
    Out.Story.SecondCash=Config.Int("secondCash");
    Out.Story.SkillKeep=Config.Int("skillKeep");
    Out.Story.TrainingKeep=Config.Int("trainingKeep");
    Out.Story.RepLoss=Config.Int("repLoss");
    Out.Story.RemindDay=Config.Int("remindDay");
    Out.Story.RemindInterval=Config.Int("remindInterval");
    Out.Story.CableFare=Config.Int("cableFare");
    Out.Story.CableClose=Config.Int("cableClose");
    Out.Story.CableTime=Config.Int("cableTime");
    Out.Story.BusFare=Config.Int("busFare");
    Out.Story.MarketSkill=Config.Int("marketSkill");
    Out.Story.MarketOpen=Config.Int("marketOpen");
    Out.Story.MarketClose=Config.Int("marketClose");
    Out.Story.Batch=Config.Int("batch");
    Out.Story.Units=Config.Int("units");
    Out.Story.Price=Config.Int("price");
    Out.Story.WarmHour=Config.Int("warmHour");
    Out.Story.HotHour=Config.Int("hotHour");
    Out.Story.WarmLoss=Config.Int("warmLoss");
    Out.Story.HotLoss=Config.Int("hotLoss");
    Out.Story.RainLoss=Config.Int("rainLoss");
    Out.Story.NetOpen=Config.Int("netOpen");
    Out.Story.BathOpen=Config.Int("bathOpen");
    Out.Story.CafeOpen=Config.Int("cafeOpen");
    Out.Story.Loan=Config.Int("loan");
    Out.Story.FriendCap=Config.Int("friendCap");
    Out.Story.AxisCap=Config.Int("axisCap");
    Out.Story.WorkRespect=Config.Int("workRespect");
    Out.Story.ChatFocus=Config.Int("chatFocus");
    Out.Story.ChatMood=Config.Int("chatMood");
    Out.Story.GoodMood=Config.Int("goodMood");
    Out.Story.ChatGain=Config.Int("chatGain");
    Out.Story.HelpEnergy=Config.Int("helpEnergy");
    Out.Story.HelpTime=Config.Int("helpTime");
    Out.Story.HelpDebt=Config.Int("helpDebt");
    Out.Story.HelpMood=Config.Int("helpMood");
    Out.Story.HeartStart=Config.Int("heartStart");
    Out.Story.Lover=Config.Int("lover");
    Out.Story.Engage=Config.Int("engage");
    Out.Story.DateTime=Config.Int("dateTime");
    Out.Story.DateEnergy=Config.Int("dateEnergy");
    Out.Story.DateFocus=Config.Int("dateFocus");
    Out.Story.DateMood=Config.Int("dateMood");
    Out.Story.DateGain=Config.Int("dateGain");
    Out.Story.WeeklyDates=Config.Int("weeklyDates");
    Out.Story.QuestBase=Config.Int("questBase");
    Out.Story.QuestStep=Config.Int("questStep");
    Out.Story.QuestMood=Config.Int("questMood");
    Out.Story.SortCost=Config.Int("sortCost");
    Out.Story.SortFood=Config.Int("sortFood");
    Out.Story.SortWage=Config.Int("sortWage");
    Out.Story.SortHours=Config.Int("sortHours");
    Out.Story.SortClose=Config.Int("sortClose");
    Out.Story.FixCost=Config.Int("fixCost");
    Out.Story.FixFood=Config.Int("fixFood");
    Out.Story.FixWage=Config.Int("fixWage");
    Out.Story.FixHours=Config.Int("fixHours");
    Out.Story.FixClose=Config.Int("fixClose");
    Out.Story.FixMood=Config.Int("fixMood");
    Out.Story.MinMood=Config.Int("minMood");
    Out.Story.MarketRep=Config.Int("marketRep");
    Out.Story.SellerClose=Config.Int("sellerClose");
    Out.Story.HiddenDay=Config.Int("hiddenDay");
    Out.Story.HiddenGain=Config.Int("hiddenGain");
    Out.Story.ToolCap=Config.Int("toolCap");
    Out.Story.GatherGoal=Config.Int("gatherGoal");
    Out.Story.ParkMood=Config.Int("parkMood");
    Out.Story.AxisWeight=Config.Int("axisWeight");
    Out.Story.AlbumSize=Config.Int("albumSize");
    Out.Story.EarlyEnd=Config.Int("earlyEnd");
    Out.Story.EveningStart=Config.Int("eveningStart");
    Out.Story.EveningEnd=Config.Int("eveningEnd");
    Out.Story.NightStart=Config.Int("nightStart");
    Out.Story.CoastStart=Config.Int("coastStart");
    Out.Story.FriendGain=Config.Int("friendGain");
    Out.Story.LookTime=Config.Int("lookTime");
    Out.Story.LookMood=Config.Int("lookMood");
    Out.Story.LookRain=Config.Int("lookRain");
    const auto& Limits=Out.Story;
    for (auto It=Policy.MemberBegin();It!=Policy.MemberEnd();++It)
        if (!It->value.IsInt() || It->value.GetInt()<1 || It->value.GetInt()>10000) return false;
    if (!Config.Valid || Limits.KeepPercent>100 || Limits.SkillKeep>100 || Limits.TrainingKeep>100 ||
        Limits.MarketOpen>=Limits.MarketClose || Limits.MarketClose>23 || Limits.AxisCap!=100 ||
        Limits.FriendCap!=5 || Limits.Engage>Limits.AxisCap || Limits.Lover>=Limits.Engage) return false;
    TMap<FName,int32> UniqueGoods;
    for (const auto& V:Goods.GetArray())
    {
        if (!V.IsString()) return false;
        FName Good(UTF8_TO_TCHAR(V.GetString()));
        if (UniqueGoods.Contains(Good)) return false;
        UniqueGoods.Add(Good,1);
        Out.Goods.Add(Good);
    }
    for (const auto& V:Hidden.GetArray())
    {
        if (!V.IsObject()) return false;
        FReader A{V,true,true};
        FHiddenScene Scene{A.Int("stop"),A.Int("axis"),A.Str("text")};
        if (!A.Valid || Scene.Stop<0 || Scene.Stop>7 || Scene.Axis<0 || Scene.Axis>3 || Scene.Text.IsEmpty()) return false;
        Out.Hidden.Add(Scene);
    }
    Out.DailyLimit=R.Int("dailyLimit");
    Out.DecayDays=R.Int("decayDays");
    Out.Decay=R.Int("decay");
    Out.Trust=R.Int("trust");
    Out.Finale=R.Int("finale");
    Out.HeartGap=R.Int("heartGap");
    if (!R.Valid || Out.DailyLimit!=3 || Out.DecayDays!=14 || Out.Decay!=5 ||
        Out.Trust!=60 || Out.Finale!=80 || Out.HeartGap!=10) return false;
    TMap<FName,int32> Seen;
    for (const auto& J:People.GetArray())
    {
        if (!J.IsObject()) return false;
        FReader X{J,true,true};
        FContact P{X.Id(),X.Str("name"),X.Str("site"),X.Str("likes"),X.Int("stop"),X.Int("axis"),
                   X.Int("respect"),X.Int("close"),X.Int("debt"),{},{},X.Str("work")};
        const auto& Events=Field(J,"events");
        const auto& Lines=Field(J,"lines");
        if (!X.Valid || Seen.Contains(P.Id) || P.Name.IsEmpty() || P.Axis<0 || P.Axis>2 || P.Stop<0 || P.Stop>7 ||
            !Events.IsArray() || Events.Size()!=5 || !Lines.IsArray() || Lines.Size()!=(Seen.Num()<10?20u:12u)) return false;
        for (int32 N:{P.Respect,P.Close,P.Debt}) if (N<0 || N>100) return false;
        for (const auto& E:Events.GetArray())
        {
            if (!E.IsObject()) return false;
            FReader A{E};
            FContactEvent Step{A.Str("scene"),A.Str("summary"),A.Str("result"),
                A.Int("minimum"),A.Int("respect"),A.Int("close"),A.Int("debt"),A.Int("skill"),A.Int("tools"),
                A.Int("cash"),A.Int("energy"),A.Int("food"),A.Int("focus"),A.Int("mood"),A.Int("rep"),A.Int("friend"),A.Int("cure"),A.Str("requires")};
            if (Step.Minimum!=(P.Events.Num()==4?Out.Finale:Out.Trust) || Step.Cash< -600 || Step.Cash>120) return false;
            for (int32 N:{Step.Respect,Step.Close,Step.Debt,Step.Skill,Step.Tools,Step.Energy,Step.Food,
                          Step.Focus,Step.Mood,Step.Rep,Step.Friend,Step.Cure}) if (N<0 || N>100) return false;
            if (!A.Valid || Step.Scene.IsEmpty() || Step.Summary.IsEmpty() || Step.Result.IsEmpty()) return false;
            P.Events.Add(Step);
        }
        for (const auto& L:Lines.GetArray())
        {
            if (!L.IsObject()) return false;
            FReader A{L};
            FContactLine Line{A.Str("when"),A.Str("line")};
            if (!A.Valid || Line.When.IsEmpty() || Line.Text.IsEmpty()) return false;
            P.Lines.Add(Line);
        }
        Seen.Add(P.Id,1);
        Out.People.Add(P);
    }
    for (const auto& J:Romance.GetArray())
    {
        if (!J.IsObject()) return false;
        FReader X{J};
        const auto Id=X.Id();
        FRomance Love{X.Int("playthrough"),{}};
        const auto& Events=Field(J,"events");
        if (!X.Valid || Out.Romance.Contains(Id) || (Id!=FName(TEXT("snow")) && !Seen.Contains(Id)) ||
            Love.Playthrough!=(Id==FName(TEXT("snow"))?2:1) || !Events.IsArray() || Events.Size()!=3) return false;
        for (const auto& E:Events.GetArray())
        {
            if (!E.IsObject()) return false;
            FReader A{E};
            FHeartEvent Step{A.Str("trigger"),A.Str("scene"),A.Int("gain")};
            if (!A.Valid || Step.Trigger.IsEmpty() || Step.Scene.IsEmpty() || Step.Gain!=15) return false;
            Love.Events.Add(Step);
        }
        Out.Romance.Add(Id,Love);
    }
    return true;
}

bool DecodeRules(const FJson& Object, const FStallRow* First, FGameRules& Rules)
{
    FReader R{Object};
    R.RequireNumbers = true;
    Rules = {R.Int("initialCash"), R.Int("initialEnergy"), R.Int("initialFocus"),
             R.Int("initialMood"), R.Int("initialFood"), R.Int("daysPerSeason"),
             {R.Int("springRain"), R.Int("summerRain"), R.Int("autumnRain"), R.Int("winterRain")},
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
    for (int32 Rate:Rules.RainPercent) if (Rate<0 || Rate>100) return false;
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
         R.Int("recipes"), R.Int("plots"), R.Int("fish"), R.Int("herbs"), R.Int("tools"),
         R.Int("halfHours"), R.Int("stamina"), R.Int("skill"), R.Int("wiltDays"),
         R.Int("brewHalfHours"), R.Str("permit"), {}, {}};
    if (V.Id==FName(TEXT("G-FISH")))
    {
        const auto& J=Field(R.Object,"fishery");
        if (!J.IsObject()) { R.Valid=false; return V.Id; }
        FReader X{J,true,true};
        auto& T=V.Fishery;
        T={X.Int("chance"),X.Int("bookBonus"),X.Int("rareChance"),X.Int("respect"),X.Int("ticket"),X.Int("deposit"),
            X.Int("rental"),X.Int("pack"),X.Int("uses"),{}};
        for (int32 N:{T.Chance,T.BookBonus,T.RareChance,T.Respect,T.Ticket,T.Deposit,T.Rental,T.Pack,T.Uses})
            if (N<=0 || N>100) R.Valid=false;
        const auto& Prices=Field(J,"buyback");
        if (!X.Valid || !R.Valid || T.Chance+T.BookBonus>100 || !Prices.IsArray() || Prices.Size()!=5)
            { R.Valid=false; return V.Id; }
        for (const auto& Price:Prices.GetArray())
            if (Price.IsInt() && Price.GetInt()>=0 && Price.GetInt()<=100) T.Buyback.Add(Price.GetInt());
            else R.Valid=false;
    }
    const auto& Actions=Field(R.Object,"actions");
    if (!Actions.IsArray() || Actions.Empty() || Actions.Size()>8) { R.Valid=false; return V.Id; }
    for (const auto& J:Actions.GetArray())
    {
        if (!J.IsObject()) { R.Valid=false; break; }
        FReader X{J};
        FActivityOption A{X.Str("name"),X.Str("output"),X.Str("tool"),X.Str("purchase"),X.Int("energy"),X.Int("food"),
            X.Int("focus"),X.Int("mood"),X.Int("fee"),X.Int("days"),X.Int("quantity"),X.Int("cure"),X.Int("base"),{},{}};
        if (!X.Valid || A.Name.IsEmpty()) R.Valid=false;
        for (int32 N:{A.Energy,A.Food,A.Focus,A.Mood,A.Fee,A.Days,A.Quantity,A.Cure,A.Base})
            if (N<0 || N>100) R.Valid=false;
        const auto& Inputs=Field(J,"inputs");
        if (Inputs.IsArray())
        {
            for (const auto& I:Inputs.GetArray())
                if (I.IsString()) A.Inputs.Add(UTF8_TO_TCHAR(I.GetString())); else R.Valid=false;
        }
        else if (!Inputs.IsNull()) R.Valid=false;
        const auto& Fish=Field(J,"catchIds");
        if (Fish.IsArray())
        {
            for (const auto& I:Fish.GetArray())
                if (I.IsInt() && I.GetInt()>=21 && I.GetInt()<=24) A.CatchIds.Add(I.GetInt()); else R.Valid=false;
        }
        else if (!Fish.IsNull()) R.Valid=false;
        V.Actions.Add(A);
    }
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
    rapidjson::Document Contacts;
    if (!ReadJson(Directory / TEXT("relations.json"),Contacts,Error) || !DecodeRelations(Contacts,Result->Relations))
    {
        Error=TEXT("relations.json: invalid profiles or events");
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
    const TCHAR* Lines[]={TEXT("G-COOK"),TEXT("G-FARM"),TEXT("G-FISH"),TEXT("G-GATHER"),TEXT("G-FIX")};
    const int32 Counts[]={8,5,4,8,8};
    for (int32 K=0;K<5;++K)
    {
        const auto* G=Result->FindGameplay(Lines[K]);
        Error=TEXT("gameplay.json: invalid activity or item reference");
        if (!G || G->Actions.Num()!=Counts[K] || G->HalfHours<=0 || (K==2?G->Stamina!=0:G->Stamina<=0) ||
            (K==1 && G->WiltDays<=0) || (K==3 && G->BrewHalfHours<=0) || (K==4 && G->Skill<=0) ||
            ((K==2 || K==3) && !Result->FindItem(FName(*G->Permit)))) return nullptr;
        for (int32 I=0;I<G->Actions.Num();++I)
        {
            const auto& A=G->Actions[I];
            if (!A.Purchase.IsEmpty() && !Result->FindItem(FName(*A.Purchase))) return nullptr;
            for (const auto& Input:A.Inputs)
                if (!Result->FindItem(FName(*Input))) return nullptr;
            if ((K==0 || (K==3 && I>=5)) && (A.Output.IsEmpty() || !A.Inputs.Num())) return nullptr;
            if (K==0 && (A.Output!=FString::Printf(TEXT("dish.%d"),I+1) || A.Fee || !A.Purchase.IsEmpty())) return nullptr;
            if (K==3 && I>=5 && A.Output!=FString::Printf(TEXT("brew.%d"),I-4)) return nullptr;
            if (K==1 && I<2 && !Result->FindItem(FName(*A.Output))) return nullptr;
            if (K==1 && I>=2 && A.Output!=FString::Printf(TEXT("crop.%d"),I+1)) return nullptr;
            if (K==1 && (!A.Quantity || !A.Days || !A.Fee || A.Output.IsEmpty())) return nullptr;
            if (K==2 && (!A.CatchIds.Num() || !A.Fee)) return nullptr;
            if (K==3 && I<5 && !Result->FindItem(FName(*A.Output))) return nullptr;
            if (K==4 && (!A.Base || !Result->FindItem(FName(*A.Tool)))) return nullptr;
        }
    }
    Error=TEXT("");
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
    for (const auto& Id:Result->Relations.Goods) if (!Result->FindItem(Id)) return nullptr;
    if (!DecodeRules(Rules, Result->FindStall(1), Result->GameRules))
    {
        Error = TEXT("rules.json: invalid settings or opening costs do not match stall level 1");
        return nullptr;
    }
    return Result;
}
}
