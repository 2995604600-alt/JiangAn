#include "Core/DataTable.h"
#include "Core/EventBus.h"
#include "Core/SaveSystem.h"
#include "Life.h"
#include <cstdio>
#include <fstream>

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
    auto Tables = FDataTable::Load(Directory, Error);
    if (!Tables) std::fprintf(stderr, "%s\n", *Error);
    REQUIRE(Tables && Tables->Counts().Num() == 12);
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
        REQUIRE(State.Economy.Cash == Reference.Cash && State.Economy.PartsPaid == Reference.PartsPaid);
        REQUIRE(State.Relations.Bond[5] == Reference.Bond[5] && State.Relations.Visit[5] == Reference.Visit[5]);
        REQUIRE(State.Economy.Receipts.size() == static_cast<size_t>(Reference.Receipts.Num()));
        REQUIRE(State.Story.BookHelp == Reference.BookHelp && State.Economy.Freight.Total == Reference.Freight.Total);
        REQUIRE(FSaveSystem::Save("migrated.dat", State));
        const auto Bytes = Read("migrated.dat");
        REQUIRE(Bytes.find("JA7,Meta,") == 0);
        FSaveGame Check;
        REQUIRE(FSaveSystem::Load("migrated.dat", Check) && FSaveSystem::Save("again.dat", Check));
        REQUIRE(Read("again.dat") == Bytes);
        REQUIRE(!FSaveSystem::Deserialize(Cases[I] + ",0", State));
        REQUIRE(!FSaveSystem::Deserialize(Cases[I].substr(0, Cases[I].rfind(',')), State));
    }
    REQUIRE(FSaveSystem::Deserialize(Cases[2], State));
    REQUIRE(State.Economy.Cash == 70 && State.Economy.Receipts.empty());
    for (const auto& Bad : {"JA4" + Base, "JA4" + Base + ",0,6,0,1,0,0,1,2,9,1,6,2,50",
                            "JA6" + Books + ",1,57,2,9,0,0,56", Cases[0] + ","})
        REQUIRE(!FSaveSystem::Deserialize(Bad, State) && State.Economy.Cash == 70);
    const char* Invalid[] = {"1000001", "24", "1000000001", "101", "101", "101", "6", "2"};
    for (int I = 0; I < 8; ++I)
    {
        auto Bad = Cases[0];
        size_t Start = 0;
        for (int J = 0; J <= I; ++J) Start = Bad.find(',', Start) + 1;
        Bad.replace(Start, Bad.find(',', Start) - Start, Invalid[I]);
        REQUIRE(!FSaveSystem::Deserialize(Bad, State) && State.Economy.Cash == 70);
    }
    return true;
}

bool TestRecovery()
{
    const std::string Path = "R1/Save.dat";
    FSaveGame S, Back;
    REQUIRE(FSaveSystem::Resume(Path, Back) == EResume::Fresh);
    REQUIRE(FSaveSystem::Save(Path, S));
    S.Economy.Cash = 129;
    S.Assets["H1"] = 1;
    S.Inventory["I01"] = 2;
    S.Vitals.Focus = 80;
    REQUIRE(FSaveSystem::Save(Path, S));
    REQUIRE(FSaveSystem::Resume(Path, Back) == EResume::Current && Back.Economy.Cash == 129);
    REQUIRE(Back.Assets == S.Assets && Back.Inventory == S.Inventory && Back.Vitals.Focus.GetValue() == 80);
    REQUIRE(FSaveSystem::Load(Path + ".bak", Back) && Back.Economy.Cash == 60);
    std::ofstream(Path) << "partial";
    REQUIRE(FSaveSystem::Resume(Path, Back) == EResume::Backup && Back.Economy.Cash == 60);
    REQUIRE(FSaveSystem::Save(Path + ".tmp", S));
    REQUIRE(FSaveSystem::Resume(Path, Back) == EResume::Pending && Back.Economy.Cash == 129);
    REQUIRE(FSaveSystem::Save(Path, Back) && Read(Path + ".unreadable") == "partial");
    REQUIRE(FSaveSystem::Load(Path + ".bak", Back) && Back.Economy.Cash == 60);
    const auto Original = Read(Path);
    auto Damaged = Original;
    Damaged.replace(Damaged.find(",Economy,"), 9, ",Unknown,");
    REQUIRE(!FSaveSystem::Deserialize(Damaged, Back) && Back.Economy.Cash == 60);
    auto Invalid = Back;
    Invalid.Meta.Hour = 24;
    REQUIRE(!FSaveSystem::Save(Path, Invalid) && Read(Path) == Original);
    fs::create_directory(Path + ".tmp");
    REQUIRE(!FSaveSystem::Save(Path, Back) && Read(Path) == Original);
    fs::remove(Path + ".tmp");
    fs::remove(Path + ".writing");
    fs::create_directory(Path + ".writing");
    REQUIRE(!FSaveSystem::Save(Path, Back) && Read(Path) == Original);
    std::ofstream(Path) << "bad";
    std::ofstream(Path + ".bak") << "bad";
    REQUIRE(FSaveSystem::Resume(Path, S) == EResume::Damaged && S.Economy.Cash == 129);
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
    std::puts("JA1-JA6 -> JA7: PASS");
    REQUIRE(TestRecovery());
    std::puts("Save recovery: PASS");
    return true;
}
