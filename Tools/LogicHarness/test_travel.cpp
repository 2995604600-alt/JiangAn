#include "Systems/LifeSession.h"
#include "TestCase.h"
#include <cmath>

bool TestTravel()
{
    using namespace JiangAn;
    using Care=EPetCare;
    FLifeSession Poor;
    CASE("T-AST-005",!Poor.Assets.BuyCar(1).Ok && !Poor.Assets.BuyPet(1).Ok && Poor.Snapshot().Economy.Cash==40);
    FSaveGame Seed;
    Seed.Meta.Day=23;
    Seed.Economy.Cash=5000;
    for (int Id=1;Id<=9;++Id)
    {
        FLifeSession L(Seed);
        auto& A=L.Assets;
        const auto& S=L.Snapshot();
        const auto* Row=A.Model(Id);
        CASE("T-AST-005",Row && A.BuyCar(Id).Ok && !A.BuyCar(Id).Ok && A.Car().Row==Row &&
            S.Economy.Cash==5000-Row->Price && L.Items.HasPermit("V04") && A.Valid(S));
        CASE("T-AST-005",A.Pace(true,false)==1.+Row->SpeedBonus && A.Pace(true,true)*2==A.Pace(true,false) &&
            !A.Pace(true,false,false,true) && A.Car().Capacity()==2+Row->CargoBonus);
        const int N=A.Car().Capacity();
        CASE("T-AST-005",!A.LoadCargo(N+1).Ok && A.LoadCargo(N).Ok && !A.SellCar().Ok &&
            !A.Park(-1,0,1) && !A.Park(1,147,1) && A.Park(3124,-32,-1) && !A.Deliver().Ok);
        FSaveGame Saved;
        CASE("T-AST-007",FSaveSystem::Save("car.ja9",S) && FSaveSystem::Load("car.ja9",Saved) && A.Valid(Saved));
        FLifeSession Copy(Saved);
        auto& Travel=Copy.Assets;
        CASE("T-AST-007",Travel.Car().Distance==3124 && Travel.Car().Lane==-32 && Travel.Car().Cargo==N && Travel.Car().Heading==-1);
        Saved.Assets["r3.car.cargo"]=N+1;
        CASE("T-AST-007",!A.Valid(Saved));
        const auto BeforeDelivery=Copy.Snapshot().Economy.Cash;
        CASE("T-AST-005",Travel.Park(A.RoadLength,0,1) && Travel.Deliver().Ok && !Travel.Deliver().Ok && !Travel.Car().Cargo);
        const auto Cash=Copy.Snapshot().Economy.Cash;
        CASE("T-AST-005",Cash==BeforeDelivery+62+5*Row->CargoBonus && !Copy.Economy.Settle({96,4})
            && Copy.Snapshot().Economy.Cash==Cash);
        CASE("T-AST-005",Copy.NextDay() && Copy.Snapshot().Economy.Cash==Cash-Row->MaintPerDay &&
            Travel.Crash() && !Travel.Crash() && !Travel.Car().Ready(24) && Copy.NextDay() &&
            Travel.Car().Ready(25) && Travel.SellCar().Ok && !Copy.Items.HasPermit("V04") &&
            Copy.Snapshot().Economy.Cash==Cash-20-2*Row->MaintPerDay+Row->Price/2 && Travel.Valid(Copy.Snapshot()));
    }
    for (int Id=1;Id<=12;++Id)
    {
        FLifeSession L(Seed);
        auto& A=L.Assets;
        const auto& S=L.Snapshot();
        const auto* Row=A.Breed(Id);
        CASE("T-AST-006",Row && A.BuyPet(Id).Ok && !A.BuyPet(Id).Ok && A.Pet().Row==Row && A.Met(Id) &&
            S.Economy.Cash==5000-Row->Price && A.Pet().DailyMood()==Row->MoodBonus+1+(Id==8));
        CASE("T-AST-006",A.Pet().Outside(7,false,false,false) && !A.Pet().Outside(7,true,false,false) &&
            !A.Pet().Outside(23,false,false,false) && !A.Pet().Outside(7,false,true,false) &&
            !A.Pet().Outside(7,false,false,true) && A.Pace(false,false)==(Id==2?.93:.95));
        for (int I=0;I<3;++I) CASE("T-AST-006",A.Care(Care::Pat).Ok);
        CASE("T-AST-006",!A.Care(Care::Pat).Ok && A.Pet().Trust==6 && A.Care(Care::Play).Ok &&
            !A.Care(Care::Play).Ok && S.Progress.HalfHour==1 && A.Pet().Mood==73);
        CASE("T-AST-006",A.Care(Care::Feed).Ok && A.Pet().Food==100 && A.Care(Care::Follow).Ok &&
            !A.Pet().Following && S.Economy.Cash==5000-Row->Price-Row->FoodPerDay-(Id==8));
        FSaveGame Saved;
        CASE("T-AST-007",FSaveSystem::Save("pet.ja9",S) && FSaveSystem::Load("pet.ja9",Saved) && A.Valid(Saved));
        FLifeSession Copy(Saved);
        CASE("T-AST-007",Copy.Assets.Pet().Fed && !Copy.Assets.Care(Care::Play).Ok && !Copy.Assets.Care(Care::Pat).Ok);
        Saved.Assets["r3.pet.pats"]=4;
        CASE("T-AST-007",!A.Valid(Saved));
        CASE("T-AST-006",L.NextDay() && !A.Pet().Fed && A.Pet().Food==70 && !A.Pet().Missed &&
            S.Vitals.Mood==70+A.Pet().DailyMood() && A.Care(Care::Pat).Ok);
        const auto Cash=S.Economy.Cash;
        CASE("T-AST-006",A.Rehome().Ok && S.Economy.Cash==Cash+Row->Price/2 && !A.Pet().Row &&
            !A.Rehome().Ok && A.Met(Id) && A.Valid(S));
    }
    // Species bonuses must not leak into other jobs or be applied twice on reload.
    FLifeSession Night(Seed);
    CASE("T-AST-006",Night.Assets.BuyPet(10).Ok && Night.AdvanceHalfHours(23) &&
        Night.Snapshot().Vitals.Mood==70 && Night.AdvanceHalfHours(1) && Night.Snapshot().Vitals.Mood==72);
    FLifeSession Later(Night.Snapshot());
    CASE("T-AST-006",Later.AdvanceHalfHours(2) && Later.Snapshot().Vitals.Mood==72);
    auto StallSeed=Seed;
    StallSeed.Economy.Stall=1;
    FLifeSession Stall(StallSeed);
    FWorkDay Selling;
    Selling.AtStall=true;
    Selling.BaseWage=1000;
    Selling.Hours=4;
    const int32 Normal=Stall.Economy.DailyIncome(Selling).GetValue().Wage;
    CASE("T-AST-006",Stall.Assets.BuyPet(9).Ok &&
        Stall.Economy.DailyIncome(Selling).GetValue().Wage==std::round(Normal*1.02));
    Selling.AtStall=false;
    CASE("T-AST-006",Stall.Economy.DailyIncome(Selling).GetValue().Wage==1000);
    FLifeSession Border(Seed);
    CASE("T-AST-006",Border.Assets.BuyPet(5).Ok && Border.Assets.DeliveryTime(8)==7);
    for (int Trust:{49,50,79,80,100})
    {
        auto WithDog=Border.Snapshot();
        WithDog.Assets["r3.pet.trust"]=Trust;
        FLifeSession Friend(WithDog);
        const auto Dog=Friend.Assets.Pet();
        CASE("T-AST-006",Dog.DailyMood()==Dog.Row->MoodBonus+(Trust<50?1:Trust<80?5:8));
    }
    FLifeSession Away(Seed);
    auto& A=Away.Assets;
    CASE("T-AST-006",A.BuyPet(2).Ok);
    for (int I=1;I<=7;++I)
    {
        CASE("T-AST-006",Away.NextDay() && A.Valid(Away.Snapshot()));
        if (I==3) CASE("T-AST-006",A.Pet().Missed==3 && !A.Pet().Mood && !A.Pet().Outside(7,false,false,false));
        if (I==6) CASE("T-AST-006",A.Pet().Row && A.Pet().Missed==6);
    }
    CASE("T-AST-006",A.LastBill().LostPet && !A.Pet().Row && Away.Snapshot().Economy.Cash==4820);
    Seed.Economy.Cash=450;
    FLifeSession Low(Seed);
    CASE("T-AST-005",Low.Assets.BuyCar(1).Ok && Low.NextDay() && Low.Assets.Car().Fees==1 &&
        !Low.Assets.Car().Ready(24) && !Low.Assets.PayFees().Ok && Low.Assets.SellCar().Ok &&
        Low.Snapshot().Economy.Cash==224);
    return true;
}
