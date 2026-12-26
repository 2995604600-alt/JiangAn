#include "Core/DataTable.h"
#include "Core/EventBus.h"
#include "Core/SaveSystem.h"
#include "Life.h"
#include "TestCase.h"
#include <cstdio>
#include <fstream>

// 独立测试进程使用与 UE StartupModule 相同的加载器和只读实例。
static TUniquePtr<const JiangAn::FDataTable> Loaded;
const JiangAn::FDataTable& JiangAn::FDataTable::Get() { return *Loaded; }

namespace
{
using namespace JiangAn;
namespace fs = std::filesystem;

#define REQUIRE(Expr) do { if (!(Expr)) { \
    std::fprintf(stderr, "%s:%d failed: %s\n", __FILE__, __LINE__, #Expr); return false; \
} } while (false)

std::string Read(const fs::path& Path)
{
    std::ifstream File(Path, std::ios::binary);
    return {std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>()};
}

bool TestTables(const char* Directory)
{
    FString Error;
    Loaded = FDataTable::Load(Directory, Error);
    const auto& Tables = Loaded;
    if (!Tables) std::fprintf(stderr, "%s\n", *Error);
    REQUIRE(Tables && Tables->Counts().Num() == 12);
    CASE("T-ITM-001", Tables->Counts().Find("items") && *Tables->Counts().Find("items") == 100);
    const auto& Rules = Tables->Rules();
    REQUIRE(Rules.SkillRate == 0.03 && Rules.ReputationRate == 0.02 && Rules.DailyCommission == 62);
    REQUIRE(Rules.StallFee == 600 && Rules.StarterTools == 180 && Rules.StarterParts == 60);
    REQUIRE(Tables->FindStall(1)->Cost == 840 && Rules.DaysPerSeason == 30);
    for (const auto& Pair : Tables->Counts().Data)
        std::printf(" %s=%d", *Pair.first, Pair.second);
    std::puts("");
    const auto Item = Tables->FindItem("I01");
    REQUIRE(Item && Item->Name == "一碗面" && Item->Price == 12 && !Tables->FindItem("unknown"));
    REQUIRE(Tables->FindItem("V05") && Tables->FindItem("V05")->Consumable.Get(false));
    REQUIRE(Tables->FindFurniture("F01") && Tables->FindHouse("H1") && Tables->FindHouse("H4"));
    REQUIRE(Tables->FindStall(2) && Tables->FindCar("CAR-L1") && Tables->FindGameplay("G-COOK"));
    REQUIRE(Tables->FindInterior("room30") && Tables->FindCap("stamina") &&
            Tables->FindCap("focus") && Tables->FindCap("hunger"));
    REQUIRE(Tables->FindFurniture("F01")->Name == "床");
    REQUIRE(Tables->FindHouse("H1")->Room.GetValue() == "room27" && !Tables->FindHouse("H4")->Room.IsSet());
    REQUIRE(Tables->FindStall(2)->Multiplier == 1.35);
    REQUIRE(Tables->FindCar("CAR-L1")->SpeedBonus == 0.35 && Tables->FindPet("PET-D1"));
    REQUIRE(Tables->FindRenovation("定制") && Tables->FindDisplay("鱼") && Tables->FindVisitor("挺干净的"));
    REQUIRE(Tables->FindCap("stamina")->Sources.Num() == 2 && Tables->FindCap("focus")->Unlocks.Num() == 2);
    REQUIRE(!Tables->FindCap("hunger")->Grows.GetValue());
    REQUIRE(Tables->FindGameplay("G-COOK")->Recipes == 8 && Tables->FindInterior("room30")->Type == "public");

    // 只损坏隔离的副本。失败不能污染已经发布的数据。
    fs::create_directory("Invalid");
    for (const auto& Entry : fs::directory_iterator(Directory))
        if (Entry.path().extension() == ".json") fs::copy_file(Entry.path(), "Invalid" / Entry.path().filename());
    const fs::path Config = "Invalid/rules.json";
    const auto GoodRules = Read(Config);
    auto BadRules = GoodRules;
    BadRules.replace(BadRules.find("600"), 3, "840");
    std::ofstream(Config, std::ios::binary) << BadRules;
    REQUIRE(!FDataTable::Load("Invalid", Error) && Error.Contains("rules.json"));
    BadRules = GoodRules;
    BadRules.replace(BadRules.find("reputationRate"), 14, "unknown");
    std::ofstream(Config, std::ios::binary) << BadRules;
    REQUIRE(!FDataTable::Load("Invalid", Error) && Error.Contains("rules.json"));
    std::ofstream(Config, std::ios::binary) << GoodRules;
    const fs::path Caps = "Invalid/caps.json";
    auto BrokenCaps = Read(Caps);
    const auto GoodCaps = BrokenCaps;
    BrokenCaps.replace(BrokenCaps.find("晨练"), std::string("晨练").size(), "健身");
    std::ofstream(Caps, std::ios::binary) << BrokenCaps;
    REQUIRE(!FDataTable::Load("Invalid", Error) && Error.Contains("caps.json"));
    std::ofstream(Caps, std::ios::binary) << GoodCaps;
    const fs::path Items = "Invalid/items.json";
    const auto Original = Read(Items);
    auto Duplicate = Original;
    Duplicate.replace(Duplicate.find("\"I02\""), 5, "\"I01\"");
    std::ofstream(Items, std::ios::binary) << Duplicate;
    REQUIRE(!FDataTable::Load("Invalid", Error) && Error.Contains("items"));
    auto Missing = Original;
    Missing.replace(Missing.find("\"name\"", Missing.find("\"rows\"")), 6, "\"other\"");
    std::ofstream(Items, std::ios::binary) << Missing;
    REQUIRE(!FDataTable::Load("Invalid", Error) && Error.Contains("items"));
    auto BadPrice = Original;
    BadPrice.replace(BadPrice.find("12", BadPrice.find("\"price\"")), 2, "0");
    std::ofstream(Items, std::ios::binary) << BadPrice;
    REQUIRE(!FDataTable::Load("Invalid", Error) && Error.Contains("items"));
    std::ofstream(Items, std::ios::binary) << Original;
    const fs::path Schema = "Invalid/schema.json";
    auto WrongCount = Read(Schema);
    WrongCount.replace(WrongCount.find("100", WrongCount.find("expectedCount")), 3, "101");
    std::ofstream(Schema, std::ios::binary) << WrongCount;
    REQUIRE(!FDataTable::Load("Invalid", Error) && Error.Contains("items"));
    REQUIRE(Tables->FindItem("I01") == Item);
    return true;
}

bool TestEventsAndTime()
{
    FEventBus Bus;
    FCalendar Time;
    Bus.Publish(EGameEvent::DayChanged, {});
    REQUIRE(Time.Day() == 1 && Time.Hour() == 7 && !Time.Season(0).IsSet());
    REQUIRE(!Time.Restore(0, 7) && !Time.Restore(2, 24) && Time.Day() == 1);
    std::vector<int> Events;
    FEventBus::FToken First = 0, Cancelled = 0;
    First = Bus.Subscribe(EGameEvent::HourChanged, [&](const FEventPayload& P) {
        Events.push_back(P.Hour);
        Bus.Unsubscribe(First);
        Bus.Unsubscribe(Cancelled);
        Bus.Subscribe(EGameEvent::HourChanged, [&](const FEventPayload& H) { Events.push_back(H.Value); });
    });
    Cancelled = Bus.Subscribe(EGameEvent::HourChanged, [&](const FEventPayload&) { Events.push_back(-1); });
    Bus.Subscribe(EGameEvent::DayChanged, [&](const FEventPayload& P) { Events.push_back(P.Day); });
    REQUIRE(Time.Tick(Bus) && Time.Hour() == 8 && Events == std::vector<int>{8});
    REQUIRE(Time.Restore(3, 23) && Time.Season(3).GetValue() == ESeason::Spring);
    REQUIRE(Time.Tick(Bus) && Time.Day() == 4 && Time.Hour() == 7);
    REQUIRE(Events == std::vector<int>({8, 4, 7}) && Time.Season(3).GetValue() == ESeason::Summer);
    REQUIRE(Time.Restore(12, 9) && Time.Season(3).GetValue() == ESeason::Winter);
    REQUIRE(Time.NextDay(Bus) && Time.Season(3).GetValue() == ESeason::Spring);
    REQUIRE(Time.Restore(30, 23) && Time.Season() == ESeason::Spring);
    REQUIRE(Time.Tick(Bus) && Time.Season() == ESeason::Summer);
    REQUIRE(Time.Restore(61, 7) && Time.Season() == ESeason::Autumn);
    REQUIRE(Time.Restore(120, 23) && Time.Season() == ESeason::Winter);
    REQUIRE(Time.Tick(Bus) && Time.Season() == ESeason::Spring);
    REQUIRE(Time.Restore(1000000, 23) && !Time.Tick(Bus));
    return true;
}

bool TestMigration()
{
    const std::string Base = ",2,9,70,70,70,70,5,1,0,0,0,0,0,0,0,0,0,0,0,0";
    const std::string History = Base + ",18,8,1,2,4,8,3,2,9,0,2,4,248,2,8,5,-1,1,-180,2,7,4,-1,6,-60";
    const std::string Books = History + ",9,7,2,3,2,60";
    const std::string Cases[] = {
        "JA1,1,7,60,90,75,70,0,0",
        "JA2,2,9,70,70,70,70,5,1,0,0,0,0,0,0,0,0,0,0,2,1",
        "JA3,2,9,70,70,70,70,5,1,0,0,0,0,0,0,0,0,0,0,0,0,0,6,0,1,0,0",
        "JA4" + History, "JA5" + Books, "JA6" + Books + ",1,57,2,9,0,0,57"
    };
    FSaveGame State;
    for (int I = 0; I < 6; ++I)
    {
        std::ofstream("legacy.dat") << Cases[I];
        FLife Reference;
        REQUIRE(Reference.Load("legacy.dat"));
        REQUIRE(FSaveSystem::Load("legacy.dat", State));
        REQUIRE(State.Meta.Playthrough == 1 && !State.Vitals.Focus.IsSet());
        if (I == 0)
            CASE("T-SAV-009", State.Relations.Bond[5] == 0 && State.Economy.Cash == 60 && State.Vitals.Energy == 90);
        REQUIRE(State.Economy.Cash == Reference.Cash && State.Economy.PartsPaid == Reference.PartsPaid);
        REQUIRE(State.Relations.Bond[5] == Reference.Bond[5] && State.Relations.Visit[5] == Reference.Visit[5]);
        REQUIRE(State.Economy.Receipts.size() == static_cast<size_t>(Reference.Receipts.Num()));
        REQUIRE(State.Story.BookHelp == Reference.BookHelp && State.Economy.Freight.Total == Reference.Freight.Total);
        REQUIRE(FSaveSystem::Save("migrated.dat", State));
        const auto Bytes = Read("migrated.dat");
        REQUIRE(Bytes.find("JA9,Meta,") == 0);
        FSaveGame Check;
        REQUIRE(FSaveSystem::Load("migrated.dat", Check) && FSaveSystem::Save("again.dat", Check));
        CASE("T-SAV-013", Read("again.dat") == Bytes);
        CASE("T-SAV-014", Check.Economy.Receipts.size() == State.Economy.Receipts.size());
        for (size_t J = 0; J < Check.Economy.Receipts.size(); ++J)
        {
            const auto& Receipt = Check.Economy.Receipts[J];
            const auto& Ref = Reference.Receipts[static_cast<int>(J)];
            CASE("T-SAV-014", Receipt.Day == Ref.Day && Receipt.Hour == Ref.Hour && Receipt.Amount == Ref.Amount &&
                Receipt.Kind == Ref.Kind && Receipt.Customer == Ref.Customer && Receipt.Quantity == Ref.Quantity);
        }
        const auto& Freight = Check.Economy.Freight;
        const auto& Ref = Reference.Freight;
        CASE("T-SAV-015", Freight.Trips == Ref.Trips && Freight.Total == Ref.Total && Freight.Day == Ref.Day &&
            Freight.Hour == Ref.Hour && Freight.Type == Ref.Type && Freight.Stars == Ref.Stars && Freight.Paid == Ref.Paid);
        REQUIRE(!FSaveSystem::Deserialize(Cases[I] + ",0", State));
        REQUIRE(!FSaveSystem::Deserialize(Cases[I].substr(0, Cases[I].rfind(',')), State));
    }
    CASE("T-SAV-010", FSaveSystem::Deserialize(Cases[2], State) && State.Economy.Cash == 70 && State.Economy.Receipts.empty());
    CASE("T-SAV-011", !FSaveSystem::Deserialize("JA4" + Base, State) && State.Economy.Cash == 70);
    for (const auto& Bad : {"JA4" + Base + ",0,6,0,1,0,0,1,2,9,1,6,2,50",
                            "JA6" + Books + ",1,57,2,9,0,0,56", Cases[0] + ","})
        REQUIRE(!FSaveSystem::Deserialize(Bad, State) && State.Economy.Cash == 70);
    const char* Invalid[] = {"1000001", "24", "1000000001", "101", "101", "101", "6", "2"};
    for (int I = 0; I < 8; ++I)
    {
        auto Bad = Cases[0];
        size_t Start = 0;
        for (int J = 0; J <= I; ++J) Start = Bad.find(',', Start) + 1;
        Bad.replace(Start, Bad.find(',', Start) - Start, Invalid[I]);
        CASE("T-SAV-012", !FSaveSystem::Deserialize(Bad, State) && State.Economy.Cash == 70);
    }
    return true;
}

bool TestSaveVersions()
{
    FSaveGame S, Check;
    REQUIRE(S.Meta.Playthrough == 1 && S.Economy.Cash == 40 && S.Vitals.Energy == 100 &&
            S.Vitals.Focus.Get(-1) == 100 && S.Vitals.Mood == 70 && S.Vitals.Food == 75);
    CASE("T-VIT-001", S.Vitals.EnergyCap == 100 && S.Vitals.FocusCap == 100 && S.Vitals.MoodCap == 100);
    REQUIRE(S.Vitals.FoodCap == 100);
    const std::string Old = "JA7,Meta,1,7,0,Vitals,90,75,70,-1,100,100,100,100,Economy,60,";
    const std::string Tail = ",6,0,1,0,0,0,0,0,0,0,0,0,0,0,Assets,0,Inventory,0,"
                             "Relations,0,0,0,0,0,0,0,0,0,0,0,0,Story,0,0,0,0,0,0";
    REQUIRE(FSaveSystem::Deserialize(Old + "5,1" + Tail, Check));
    REQUIRE(Check.Economy.Cash == 60 && Check.Vitals.Energy == 90 && !Check.Vitals.Focus.IsSet());
    for (const auto& Bad : {"6,1", "5,2", "4,1"})
        REQUIRE(!FSaveSystem::Deserialize(Old + Bad + Tail, Check) && Check.Economy.Cash == 60);
    REQUIRE(FSaveSystem::Save("old7.dat", Check) && FSaveSystem::Load("old7.dat", Check));
    REQUIRE(Check.Meta.Playthrough == 1 && Check.Economy.Stall == 1 && !Check.Vitals.Focus.IsSet());

    S.Meta.PlaySeconds = 123;
    S.Economy.Skill = 7;
    S.Economy.Stall = 4;
    REQUIRE(FSaveSystem::Save("new.dat", S) && FSaveSystem::Load("new.dat", Check));
    REQUIRE(Check.Economy.Skill == 7 && Check.Economy.Stall == 4 && Check.Meta.PlaySeconds == 123);
    S.Economy.Skill = 8;
    REQUIRE(!FSaveSystem::Save("new.dat", S));
    S.Meta.Playthrough = 2;
    S.Economy.Skill = 10;
    REQUIRE(FSaveSystem::Save("new.dat", S) && FSaveSystem::Load("new.dat", Check));
    REQUIRE(Check.Meta.Playthrough == 2 && Check.Economy.Skill == 10 && Check.Economy.Stall == 4);
    const auto Bytes = Read("new.dat");
    REQUIRE(Bytes.find("JA9,Meta,1,7,123,2,") == 0);
    auto Previous = Bytes.substr(0, Bytes.find(",Progress,"));
    REQUIRE(!FSaveSystem::Deserialize(Previous, Check));
    Previous[2] = '8';
    REQUIRE(FSaveSystem::Deserialize(Previous, Check) && Check.Meta.Playthrough == 2 &&
            Check.Economy.Skill == 10 && Check.Economy.Stall == 4 && !Check.Progress.SettledDay);
    REQUIRE(FSaveSystem::Save("migrated8.dat", Check) && Read("migrated8.dat") == Bytes);
    REQUIRE(!FSaveSystem::Deserialize(Bytes.substr(0, Bytes.size() - 2), Check) && Check.Economy.Skill == 10);
    for (const auto& Bad : {"11,4", "10,5", "10,-1"})
    {
        auto Broken = Bytes;
        Broken.replace(Broken.find(",10,4,") + 1, 4, Bad);
        REQUIRE(!FSaveSystem::Deserialize(Broken, Check) && Check.Economy.Skill == 10);
    }
    for (int Cycle : {0, 1, 3})
    {
        S.Meta.Playthrough = Cycle;
        REQUIRE(!FSaveSystem::Save("new.dat", S) && Read("new.dat") == Bytes);
    }
    return true;
}

bool TestRecovery()
{
    const std::string Path = "R1/Save.dat";
    FSaveGame S, Back;
    CASE("T-SAV-003", FSaveSystem::Resume(Path, Back) == EResume::Fresh);
    CASE("T-SAV-001", FSaveSystem::Save(Path, S) && fs::exists(Path) &&
         !fs::exists(Path + ".writing") && !fs::exists(Path + ".tmp"));
    S.Economy.Cash = 129;
    S.Assets["H1"] = 1;
    S.Inventory["I01"] = 2;
    S.Vitals.Focus = 80;
    REQUIRE(FSaveSystem::Save(Path, S));
    CASE("T-SAV-004", FSaveSystem::Resume(Path, Back) == EResume::Current && Back.Economy.Cash == 129);
    REQUIRE(Back.Assets == S.Assets && Back.Inventory == S.Inventory && Back.Vitals.Focus.GetValue() == 80);
    REQUIRE(FSaveSystem::Load(Path + ".bak", Back) && Back.Economy.Cash == 40);
    fs::copy_file(Path, Path + ".tmp");
    REQUIRE(FSaveSystem::Resume(Path, Back) == EResume::Current);
    fs::remove(Path + ".tmp");
    std::ofstream(Path) << "partial";
    CASE("T-SAV-006", FSaveSystem::Resume(Path, Back) == EResume::Backup && Back.Economy.Cash == 40);
    REQUIRE(FSaveSystem::Save(Path + ".tmp", S));
    CASE("T-SAV-005", FSaveSystem::Resume(Path, Back) == EResume::Pending && Back.Economy.Cash == 129);
    REQUIRE(FSaveSystem::Save(Path, Back));
    std::ofstream(Path) << "partial-2";
    REQUIRE(FSaveSystem::Save(Path, Back));
    std::set<std::string> Archived;
    for (const auto& Entry : fs::directory_iterator("R1"))
        if (Entry.path().filename().string().find("Save.dat.unreadable-") == 0) Archived.insert(Read(Entry.path()));
    CASE("T-SAV-008", Archived.size() == 2 && Archived.count("partial") && Archived.count("partial-2"));
    REQUIRE(FSaveSystem::Load(Path + ".bak", Back) && Back.Economy.Cash == 40);
    const auto Original = Read(Path);
    auto Damaged = Original;
    Damaged.replace(Damaged.find(",Economy,"), 9, ",Unknown,");
    REQUIRE(!FSaveSystem::Deserialize(Damaged, Back) && Back.Economy.Cash == 40);
    auto Invalid = Back;
    Invalid.Meta.Hour = 24;
    REQUIRE(!FSaveSystem::Save(Path, Invalid) && Read(Path) == Original);
    fs::create_directory(Path + ".tmp");
    CASE("T-SAV-002", !FSaveSystem::Save(Path, Back) && Read(Path) == Original);
    FSaveGame Draft;
    CASE("T-SAV-001", FSaveSystem::Load(Path + ".writing", Draft) && Draft.Economy.Cash == 40);
    fs::remove(Path + ".tmp");
    fs::remove(Path + ".writing");
    fs::create_directory(Path + ".writing");
    CASE("T-SAV-002", !FSaveSystem::Save(Path, Back) && Read(Path) == Original);
    std::ofstream(Path) << "bad";
    std::ofstream(Path + ".bak") << "bad";
    CASE("T-SAV-007", FSaveSystem::Resume(Path, S) == EResume::Damaged && S.Economy.Cash == 129);
    return true;
}
}

bool TestCore(const char* DataDir)
{
    std::puts("\n--- R1 ---");
    REQUIRE(TestTables(DataDir));
    std::puts("DataTable:     PASS");
    REQUIRE(TestEventsAndTime());
    std::puts("EventBus/Calendar: PASS");
    REQUIRE(TestMigration());
    REQUIRE(TestSaveVersions());
    std::puts("JA1-JA8 -> JA9: PASS");
    REQUIRE(TestRecovery());
    std::puts("Save recovery: PASS");
    return true;
}
