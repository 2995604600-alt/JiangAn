#include "SaveSystem.h"
#include "DataTable.h"
#include <charconv>
#include <fstream>

namespace JiangAn
{
FSaveGame::FSaveGame()
{
    const auto& Rules = FDataTable::Get().Rules();
    Economy.Cash = Rules.InitialCash;
    Vitals.Energy = Rules.InitialEnergy;
    Vitals.Focus = Rules.InitialFocus;
    Vitals.Mood = Rules.InitialMood;
    Vitals.Food = Rules.InitialFood;
}

namespace
{
namespace fs = std::filesystem;
constexpr size_t MaxSaveBytes = 1024 * 1024;
constexpr size_t MaxReceipts = 5;
using FEntries = std::map<std::string, int32>;

struct FSaveReader
{
    std::string_view Remaining;

    std::string_view Take()
    {
        const auto End = Remaining.find(',');
        const auto Token = Remaining.substr(0, End);
        Remaining = End == std::string_view::npos ? std::string_view{} : Remaining.substr(End + 1);
        return Token;
    }

    bool Read(int32& Value)
    {
        const auto Token = Take();
        if (Token.empty()) return false;
        const auto End = Token.data() + Token.size();
        const auto Result = std::from_chars(Token.data(), End, Value);
        return Result.ec == std::errc{} && Result.ptr == End && std::to_string(Value) == Token;
    }

    template<class... T>
    bool Fields(T&... Values) { return (Read(Values) && ...); }

    bool Entries(FEntries& Values)
    {
        int32 Count;
        if (!Read(Count) || Count < 0 || static_cast<size_t>(Count) > Remaining.size() / 3) return false;
        for (int32 I = 0; I < Count; ++I)
        {
            const auto Id = Take();
            int32 Quantity;
            if (!Read(Quantity) || !Values.emplace(Id, Quantity).second) return false;
        }
        return true;
    }
};

bool ReadRelations(FSaveReader& Input, FSaveRelations& R)
{
    for (size_t I = 0; I < R.Bond.size(); ++I)
        if (!Input.Fields(R.Bond[I], R.Visit[I])) return false;
    return true;
}

bool ReadReceipts(FSaveReader& Input, FSaveEconomy& E, int32 MaxKind)
{
    int32 Count;
    if (!Input.Read(Count) || Count < 0 || static_cast<size_t>(Count) > MaxReceipts) return false;
    E.Receipts.resize(Count);
    for (auto& R : E.Receipts)
        if (!Input.Fields(R.Day, R.Hour, R.Kind, R.Customer, R.Quantity, R.Amount) || R.Kind > MaxKind)
            return false;
    return true;
}

bool ReadFreight(FSaveReader& Input, FSaveFreight& F)
{
    return Input.Fields(F.Trips, F.Total, F.Day, F.Hour, F.Type, F.Stars, F.Paid);
}

// JA1–JA6 是逐版追加字段的格式。只读实际存在的段，再逐版补足缺失的状态。
bool ReadLegacy(FSaveReader& Input, int32 Version, FSaveGame& S)
{
    auto& E = S.Economy;
    auto& V = S.Vitals;
    auto& B = S.Story;
    if (!Input.Fields(S.Meta.Day, S.Meta.Hour, E.Cash, V.Energy, V.Food, V.Mood, E.Skill, E.Stall))
        return false;
    if (Version >= 2 && !ReadRelations(Input, S.Relations)) return false;
    if (Version >= 3 && !Input.Fields(B.Story, E.Stock, E.Tools, E.Price, E.Sales, E.Profit)) return false;
    if (Version >= 4 && !ReadReceipts(Input, E, Version >= 5 ? 6 : 5)) return false;
    if (Version >= 5 && !Input.Fields(B.BookStep, B.BookHelp, B.BookDay, B.Recommended, B.GroupDay, E.PartsPaid))
        return false;
    if (Version >= 6 && (!ReadFreight(Input, E.Freight) || E.Freight.Trips < 1)) return false;

    // JA4 → JA5：首批六件随摊位赠送。先限制旧值，防止坏档在迁移时溢出。
    if (Version < 5 && E.Stall)
    {
        const int64 Paid = (static_cast<int64>(E.Sales) + E.Stock - 6) * 10;
        if (Paid > 1100000000) return false;
        E.PartsPaid = Paid > 0 ? static_cast<int32>(Paid) : 0;
    }
    // 其余新增块沿用构造默认值。成长后的数值不能混入原型档。
    return V.Energy <= 100 && V.Mood <= 100;
}

bool ReadProgress(FSaveReader& Input, FSaveProgress& P)
{
    if (Input.Take() != "Progress" || !Input.Fields(P.EnergyGain, P.FocusGain, P.HalfHour)) return false;
    for (auto& Count : P.Training) if (!Input.Read(Count)) return false;
    for (auto& Count : P.MoodAwards) if (!Input.Read(Count)) return false;
    return Input.Fields(P.TiredDays, P.SickDays, P.WorkHours, P.Overworked,
        P.Reputation[0], P.LastContact[0], P.Reputation[1], P.LastContact[1],
        P.SettledDay, P.StallFunds, P.ContractWeek, P.Invested, P.RentUntil);
}

bool ReadBlocks(FSaveReader& Input, int32 Version, FSaveGame& S)
{
    auto& E = S.Economy;
    auto& V = S.Vitals;
    auto& B = S.Story;
    int32 Focus;
    if (Input.Take() != "Meta" || !Input.Fields(S.Meta.Day, S.Meta.Hour, S.Meta.PlaySeconds) ||
        (Version >= 8 && !Input.Read(S.Meta.Playthrough)) ||
        Input.Take() != "Vitals" || !Input.Fields(V.Energy, V.Food, V.Mood, Focus,
            V.EnergyCap, V.FoodCap, V.MoodCap, V.FocusCap) || Focus < -1) return false;
    if (Focus >= 0) V.Focus = Focus;
    return Input.Take() == "Economy" &&
        Input.Fields(E.Cash, E.Skill, E.Stall, E.Stock, E.Tools, E.Price, E.Sales, E.Profit, E.PartsPaid) &&
        ReadReceipts(Input, E, 6) && ReadFreight(Input, E.Freight) &&
        Input.Take() == "Assets" && Input.Entries(S.Assets) &&
        Input.Take() == "Inventory" && Input.Entries(S.Inventory) &&
        Input.Take() == "Relations" && ReadRelations(Input, S.Relations) &&
        Input.Take() == "Story" &&
        Input.Fields(B.Story, B.BookStep, B.BookHelp, B.BookDay, B.Recommended, B.GroupDay) &&
        (Version < 9 || ReadProgress(Input, S.Progress));
}

std::string Serialize(const FSaveGame& S)
{
    std::string Data = "JA" + std::to_string(FSaveGame::Version);
    auto Fields = [&](auto... Values) { ((Data += "," + std::to_string(Values)), ...); };
    auto Entries = [&](const FEntries& Values) {
        Fields(Values.size());
        for (const auto& Pair : Values)
        {
            Data += "," + Pair.first;
            Fields(Pair.second);
        }
    };
    const auto& E = S.Economy;
    const auto& V = S.Vitals;
    const auto& B = S.Story;
    Data += ",Meta";
    Fields(S.Meta.Day, S.Meta.Hour, S.Meta.PlaySeconds, S.Meta.Playthrough);
    Data += ",Vitals";
    Fields(V.Energy, V.Food, V.Mood, V.Focus.Get(-1), V.EnergyCap, V.FoodCap, V.MoodCap, V.FocusCap);
    Data += ",Economy";
    Fields(E.Cash, E.Skill, E.Stall, E.Stock, E.Tools, E.Price, E.Sales, E.Profit, E.PartsPaid);
    Fields(E.Receipts.size());
    for (const auto& R : E.Receipts) Fields(R.Day, R.Hour, R.Kind, R.Customer, R.Quantity, R.Amount);
    const auto& F = E.Freight;
    Fields(F.Trips, F.Total, F.Day, F.Hour, F.Type, F.Stars, F.Paid);
    Data += ",Assets";
    Entries(S.Assets);
    Data += ",Inventory";
    Entries(S.Inventory);
    Data += ",Relations";
    for (size_t I = 0; I < S.Relations.Bond.size(); ++I) Fields(S.Relations.Bond[I], S.Relations.Visit[I]);
    Data += ",Story";
    Fields(B.Story, B.BookStep, B.BookHelp, B.BookDay, B.Recommended, B.GroupDay);
    const auto& P = S.Progress;
    Data += ",Progress";
    Fields(P.EnergyGain, P.FocusGain, P.HalfHour);
    for (auto Count : P.Training) Fields(Count);
    for (auto Count : P.MoodAwards) Fields(Count);
    Fields(P.TiredDays, P.SickDays, P.WorkHours, P.Overworked,
           P.Reputation[0], P.LastContact[0], P.Reputation[1], P.LastContact[1],
           P.SettledDay, P.StallFunds, P.ContractWeek, P.Invested, P.RentUntil);
    return Data;
}

bool InRange(int32 Value, int32 Low, int32 High)
{
    return Value >= Low && Value <= High;
}

bool ValidFreight(const FSaveGame& S)
{
    const auto& F = S.Economy.Freight;
    if (F.Trips == 0)
        return !F.Total && !F.Day && !F.Hour && !F.Type && !F.Stars && !F.Paid;
    if (S.Story.Story != 18 || !InRange(F.Day, 1, S.Meta.Day) || !InRange(F.Trips, 1, F.Day * 8) ||
        !InRange(F.Hour, 9, 22) || (F.Day == S.Meta.Day && F.Hour > S.Meta.Hour) ||
        !InRange(F.Type, 0, 2) || !InRange(F.Stars, 0, 2) || !InRange(F.Total, 0, 1000000000))
        return false;

    // 仅用于核验历史货运账本。旧 FFreight::Income 以开工时间结算，账本记录完工时间。
    const int32 Bonus = (F.Day + (F.Hour - 2) / 2) % 3 == F.Type ? 13 : 0;
    const int32 Market = F.Day % 3 == 0 ? (F.Type == 2 ? -15 : 7) : 0;
    const int32 Paid = 57 + Bonus + Market + F.Stars * (6 + 6 * F.Type);
    return F.Paid == Paid && InRange(F.Total, Paid + 42 * (F.Trips - 1), Paid + 110 * (F.Trips - 1));
}

bool ValidReceipts(const FSaveGame& S)
{
    const auto& E = S.Economy;
    if (E.Receipts.size() > MaxReceipts || (!E.Stall && !E.Receipts.empty())) return false;
    int32 Last = S.Meta.Day * 24 + S.Meta.Hour;
    for (const auto& R : E.Receipts)
    {
        if (!FCalendar::IsValid(R.Day, R.Hour) || R.Day * 24 + R.Hour > Last ||
            !InRange(R.Quantity, 1, 8) || !InRange(R.Kind, 0, 6)) return false;
        Last = R.Day * 24 + R.Hour;
        if (R.Kind < 4)
        {
            if (!InRange(R.Customer, 0, 5) || !InRange(R.Amount, 1, 600)) return false;
        }
        else if (R.Customer != -1 || !InRange(R.Amount, -420, -1)) return false;
        if (R.Kind == 6)
        {
            const int32 Mask = S.Story.BookHelp;
            const int32 Helpers = (Mask & 1) + ((Mask >> 1) & 1) + ((Mask >> 2) & 1);
            if (R.Day > S.Story.GroupDay || (R.Quantity != 3 && R.Quantity != 8) ||
                R.Amount != (R.Quantity == 3 ? -27 : -64 + Helpers * 4)) return false;
        }
    }
    return true;
}

bool ValidEntries(const FEntries& Values)
{
    for (const auto& Pair : Values)
        if (Pair.first.empty() || Pair.first.find_first_of(",\r\n\0", 0, 4) != std::string::npos ||
            Pair.second <= 0) return false;
    return true;
}

bool ValidProgress(const FSaveGame& S)
{
    const auto& P = S.Progress;
    const auto& Tables = FDataTable::Get();
    const auto& R = Tables.Rules();
    const auto& Energy = *Tables.FindCap(TEXT("stamina"));
    const auto& Focus = *Tables.FindCap(TEXT("focus"));
    const auto& Mood = *Tables.FindCap(TEXT("mood"));
    if (!InRange(P.HalfHour, 0, 1) || (S.Meta.Hour == FCalendar::LastHour && P.HalfHour) ||
        !InRange(P.EnergyGain, 0, Energy.WeeklyGain) || !InRange(P.FocusGain, 0, Focus.WeeklyGain) ||
        P.EnergyGain > S.Vitals.EnergyCap - Energy.Base || P.FocusGain > S.Vitals.FocusCap - Focus.Base)
        return false;
    for (int32 I = 0; I < 4; ++I)
        if (!InRange(P.Training[I], 0, (I < 2 ? Energy : Focus).Sources[I % 2].PerWeek)) return false;
    for (int32 I = 0; I < 5; ++I)
        if (!InRange(P.MoodAwards[I], 0, Mood.Sources[I].Cap)) return false;
    for (int32 I = 0; I < 2; ++I)
        if (!InRange(P.Reputation[I], 0, R.ReputationCap) || !InRange(P.LastContact[I], 0, S.Meta.Day))
            return false;
    return InRange(P.TiredDays, 0, R.SickAfterDays - 1) && InRange(P.SickDays, 0, R.SickDays) &&
           InRange(P.WorkHours, 0, FCalendar::LastHour - FCalendar::FirstHour) && InRange(P.Overworked, 0, 1) &&
           InRange(P.SettledDay, 0, S.Meta.Day) && InRange(P.StallFunds, 0, S.Economy.Stall ? S.Economy.Cash : 0) &&
           InRange(P.ContractWeek, 0, FCalendar::Week(S.Meta.Day)) && InRange(P.Invested, 0, 1) &&
           (!P.Invested || S.Meta.Playthrough == 2) && InRange(P.RentUntil, 0, S.Meta.Day + R.RentDays - 1);
}

bool Validate(const FSaveGame& S)
{
    const auto& V = S.Vitals;
    const auto& E = S.Economy;
    const auto& B = S.Story;
    if (!FCalendar::IsValid(S.Meta.Day, S.Meta.Hour) || S.Meta.PlaySeconds < 0 ||
        !InRange(V.EnergyCap, 100, 150) || !InRange(V.MoodCap, 100, 150) ||
        !InRange(V.FocusCap, 100, 150) || V.FoodCap != 100 ||
        !InRange(V.Energy, 0, V.EnergyCap) || !InRange(V.Mood, 0, V.MoodCap) ||
        !InRange(V.Food, 0, V.FoodCap) || (V.Focus.IsSet() && !InRange(V.Focus.GetValue(), 0, V.FocusCap)))
        return false;
    const auto& Tables = FDataTable::Get();
    const auto& Rules = Tables.Rules();
    if (!InRange(S.Meta.Playthrough, 1, 2) ||
        !InRange(E.Skill, 0, S.Meta.Playthrough == 1 ? Rules.SkillCap : Rules.SecondSkillCap) ||
        (E.Stall != 0 && !Tables.FindStall(E.Stall))) return false;
    if (!InRange(E.Cash, 0, 1000000000) || !InRange(E.Stock, 0, 30) || !InRange(E.Tools, 0, 3) ||
        !InRange(E.Price, 0, 2) || !InRange(E.Sales, 0, 100000000) ||
        !InRange(E.Profit, -1000000000, 1000000000) || !InRange(E.PartsPaid, 0, 1100000000))
        return false;
    for (size_t I = 0; I < S.Relations.Bond.size(); ++I)
        if (!InRange(S.Relations.Bond[I], 0, 5) || !InRange(S.Relations.Visit[I], 0, S.Meta.Day))
            return false;
    if (!InRange(B.Story, 0, 18) || !InRange(B.BookStep, 0, 9) || !InRange(B.BookHelp, 0, 7) ||
        !InRange(B.BookDay, 0, S.Meta.Day) || !InRange(B.GroupDay, 0, S.Meta.Day) ||
        !InRange(B.Recommended, 0, 63) || (B.BookHelp >> ((B.BookStep + 1) / 3)) ||
        (B.BookStep < 9 && (B.BookDay || B.GroupDay)) || (!B.BookDay && B.Recommended) ||
        (!E.Stall && (E.PartsPaid || B.GroupDay))) return false;
    const auto Cross=S.Assets.find("r4.cross");
    if (Cross!=S.Assets.end() && Cross->second>FDataTable::Get().Contacts().Story.Crossings) return false;
    return ValidProgress(S) && ValidReceipts(S) && ValidFreight(S) && ValidEntries(S.Assets) && ValidEntries(S.Inventory);
}

// 所有中间文件与主档同目录。rename 替换目标前绝不删除旧档。
FSaveSystem::FPath Suffix(FSaveSystem::FPath Path, const char* Extension)
{
    Path += Extension;
    return Path;
}

bool ReadBytes(const fs::path& Path, std::string& Data)
{
    std::error_code Error;
    if (!fs::is_regular_file(Path, Error)) return false;
    const auto Size = fs::file_size(Path, Error);
    if (Error || !Size || Size > MaxSaveBytes) return false;
    std::ifstream Stream(Path, std::ios::binary);
    Data.resize(static_cast<size_t>(Size));
    return Stream.read(Data.data(), static_cast<std::streamsize>(Size)) && Stream.peek() == EOF;
}

bool BackupCurrent(const fs::path& Path)
{
    std::error_code Error;
    if (!fs::exists(Path, Error)) return !Error;
    if (!fs::is_regular_file(Path, Error)) return false;
    FSaveGame Check;
    if (!FSaveSystem::Load(Path, Check))
    {
        // 保留不可识别版本的原始字节，不能用它覆盖最后一份有效备份。
        const FString Id = FGuid::NewGuid().ToString();
        auto Archive = Suffix(Path, ".unreadable-");
        Archive += TCHAR_TO_UTF8(*Id);
        return fs::copy_file(Path, Archive, fs::copy_options::none, Error);
    }
    const auto Stage = Suffix(Path, ".bak.tmp");
    if (!fs::copy_file(Path, Stage, fs::copy_options::overwrite_existing, Error) ||
        !FSaveSystem::Load(Stage, Check)) return false;
    fs::rename(Stage, Suffix(Path, ".bak"), Error);
    return !Error;
}
}

bool FSaveSystem::Deserialize(std::string_view Data, FSaveGame& Out)
{
    if (Data.empty() || Data.size() > MaxSaveBytes || Data.back() == ',') return false;
    FSaveReader Input{Data};
    const auto Tag = Input.Take();
    if (Tag.size() != 3 || Tag.substr(0, 2) != "JA") return false;
    const int32 Version = Tag[2] - '0';
    if (Version < 1 || Version > FSaveGame::Version) return false;
    FSaveGame Next;
    // 旧档没有精力字段或显式写了 -1 时，保留缺省语义，不套用新开局数值。
    Next.Vitals.Focus = TOptional<int32>{};
    const bool Parsed = Version >= 7 ? ReadBlocks(Input, Version, Next) :
        (Data.size() <= 4096 && ReadLegacy(Input, Version, Next));
    if (!Parsed || !Input.Remaining.empty()) return false;
    // JA1–JA7 的合法范围和开摊条件不能随新版本一起放宽。
    if (Version <= 7)
    {
        const auto& E = Next.Economy;
        if (!InRange(E.Skill, 0, 5) || !InRange(E.Stall, 0, 1) || (E.Stall && E.Skill != 5))
            return false;
    }
    if (!Validate(Next)) return false;
    Out = std::move(Next);
    return true;
}

bool FSaveSystem::Load(const FPath& Path, FSaveGame& Out)
{
    std::string Data;
    return ReadBytes(Path, Data) && Deserialize(Data, Out);
}

bool FSaveSystem::Save(const FPath& Path, const FSaveGame& State)
{
    if (!Validate(State) || Path.empty()) return false;
    const auto Data = Serialize(State);
    if (Data.size() > MaxSaveBytes) return false;
    std::error_code Error;
    if (Path.has_parent_path()) fs::create_directories(Path.parent_path(), Error);
    if (Error) return false;

    const auto Draft = Suffix(Path, ".writing");
    const auto Temp = Suffix(Path, ".tmp");
    std::ofstream Stream(Draft, std::ios::binary | std::ios::trunc);
    Stream.write(Data.data(), static_cast<std::streamsize>(Data.size()));
    Stream.close();
    FSaveGame Check;
    if (!Stream || !Load(Draft, Check) || Serialize(Check) != Data || !BackupCurrent(Path)) return false;
    fs::rename(Draft, Temp, Error);
    if (Error) return false;
    fs::rename(Temp, Path, Error);
    return !Error;
}

EResume FSaveSystem::Resume(const FPath& Path, FSaveGame& Out)
{
    const auto Temp = Suffix(Path, ".tmp");
    const auto Backup = Suffix(Path, ".bak");
    if (Load(Path, Out)) return EResume::Current;
    if (Load(Temp, Out)) return EResume::Pending;
    if (Load(Backup, Out)) return EResume::Backup;
    std::error_code Error;
    for (const auto& File : {Path, Temp, Backup})
        if (fs::exists(File, Error) || Error) return EResume::Damaged;
    return EResume::Fresh;
}
}
