#include "Systems/LifeSession.h"
#include "TestCase.h"

bool TestAssets()
{
    using namespace JiangAn;
    FSaveGame Start;
    FLifeSession Poor(Start);
    CASE("T-AST-004",!Poor.Assets.Buy(27,false) && !Poor.Assets.Rent() && Poor.Snapshot().Economy.Cash==40);
    Start.Economy.Cash=5000;
    Start.Progress.Reputation[1]=2;
    FLifeSession Locked(Start);
    CASE("T-AST-004",!Locked.Assets.Buy(27,true) && Locked.Snapshot().Economy.Cash==5000);
    Start.Progress.Reputation[1]=3;
    const int32 Deposit[]={2500,2700,3000},Full[]={3400,3600,4000},Monthly[]={360,380,400},Rent[]={120,140,160};
    for (int I=0;I<3;++I)
    {
        const int R=27+I;
        FLifeSession L(Start);
        const auto& S=L.Snapshot();
        auto& A=L.Assets;
        CASE("T-AST-001",A.Buy(R,false) && !A.Buy(R,false) && !A.Buy(30,true) && A.CanEnter(R) &&
            S.Economy.Cash==5000-Deposit[I] && L.Items.HasPermit("V03") && !A.CanRest(R));
        CASE("T-AST-002",A.Contract(R).Next==31 && A.Contract(R).Row->Monthly==Monthly[I] && !A.Pay(R));
        CASE("T-AST-003",A.SetLet(R,true) && !A.CanEnter(R) && !A.MoveIn(R) && L.NextDay() &&
            S.Economy.Cash==5000-Deposit[I]+Rent[I]/30 && !A.SetLet(R,true));
        CASE("T-AST-007",FSaveSystem::Save("lease.ja9",S));
        FSaveGame Loaded;
        CASE("T-AST-007",FSaveSystem::Load("lease.ja9",Loaded) && A.Valid(Loaded));
        FLifeSession Copy(Loaded);
        CASE("T-AST-007",Copy.Assets.Contract(R).Let && Copy.Assets.Contract(R).Next==31);
        for (int Day=3;Day<=91;++Day)
        {
            CASE("T-AST-003",Copy.NextDay());
            const auto N=Day-1;
            CASE("T-AST-002",Copy.Snapshot().Economy.Cash==5000-Deposit[I]+Rent[I]*N/30-Monthly[I]*(N/30));
        }
        CASE("T-AST-002",!Copy.Assets.Contract(R).Next && !Copy.Assets.Pay(R) && Copy.Assets.Contract(R).Paid==3);
        FLifeSession Outright(Start);
        CASE("T-AST-001",Outright.Assets.Buy(R,true) && Outright.Snapshot().Economy.Cash==5000-Full[I] &&
            Outright.Assets.Contract(R).Full && !Outright.Assets.Contract(R).Next);
        Start.Economy.Cash=Deposit[I]-1;
        FLifeSession Short(Start);
        CASE("T-AST-004",!Short.Assets.Buy(R,false) && Short.Snapshot().Economy.Cash==Deposit[I]-1);
        Start.Economy.Cash=5000;
    }

    Start.Economy.Cash=3000;
    FLifeSession Late(Start);
    CASE("T-AST-002",Late.Assets.Buy(29,false));
    for (int D=0;D<60;++D) CASE("T-AST-002",Late.NextDay());
    CASE("T-AST-002",Late.Assets.Contract(29).Due==2 && !Late.Assets.Pay(29) &&
        Late.Economy.Settle({850,4}) && Late.Assets.Pay(29) && Late.Assets.Contract(29).Due==1);
    const auto After=Late.Snapshot().Economy.Cash;
    CASE("T-AST-002",Late.NextDay() && Late.Snapshot().Economy.Cash==After-400 &&
        !Late.Assets.Contract(29).Due && Late.Assets.Contract(29).Next==91);

    Start.Economy.Cash=9000;
    Start.Vitals.Energy=40;
    Start.Vitals.Food=40;
    FLifeSession L(Start);
    auto& B=L.Items;
    auto& A=L.Assets;
    CASE("T-ITM-008",!A.CanRest(0) && A.Rent() && !A.Rent() && L.Snapshot().Economy.Cash==8360 &&
        B.HasPermit("V01") && A.Rest(0) && L.Snapshot().Vitals.Energy==60 && L.Snapshot().Vitals.Food==50);
    CASE("T-AST-001",A.Buy(27,false) && A.MoveIn(27) && !A.Rest(27) && !A.SetLet(27,true) &&
        A.Buy(28,true) && A.MoveIn(28) && !A.Rest(28) && A.SetLet(27,true));
    CASE("T-AST-001",L.NextDay() && !A.CanRest(0) && A.Rest(28) && !A.Rest(28));
    for (int N=0;N<72;++N) CASE("T-ITM-008",B.Take("C08").Ok);
    CASE("T-ITM-008",B.Used()==8 && B.Transfer("C08",true).Ok && B.LockerUsed()==1);
    for (int N=1;N<9;++N) CASE("T-ITM-008",B.Transfer("C08",true).Ok);
    CASE("T-ITM-008",B.Used()==7 && B.Take("M01").Ok && !B.Transfer("C08",false).Ok && B.Stored("C08")==9);
    CASE("T-ITM-008",B.Transfer("M01",true).Ok && B.Transfer("C08",false).Ok && B.Stored("C08")==8);
    CASE("T-AST-007",FSaveSystem::Save("home.ja9",L.Snapshot()));
    FSaveGame Loaded;
    CASE("T-AST-007",FSaveSystem::Load("home.ja9",Loaded) && A.Valid(Loaded) && B.Valid(Loaded));
    FLifeSession Restore(Loaded);
    CASE("T-AST-007",Restore.Assets.Current()==28 && Restore.Items.Stored("M01")==1 && !Restore.Assets.Rest(28));
    for (int D=0;D<29;++D) CASE("T-ITM-008",Restore.NextDay());
    CASE("T-ITM-008",!Restore.Items.HasPermit("V01") && !Restore.Items.Transfer("C08",true).Ok &&
        Restore.Items.Transfer("C08",false).Ok);
    CASE("T-AST-003",Restore.Assets.MoveOut() && Restore.Assets.Current()==-1 &&
        Restore.Assets.SetLet(28,true) && !Restore.Assets.MoveIn(28) && Restore.Assets.SetLet(28,false));
    // Fill all 30 stacks; a rejected transfer must leave both containers intact.
    FLifeSession Cabinet(Start);
    auto& Box=Cabinet.Items;
    CASE("T-ITM-008",Cabinet.Assets.Rent());
    for (int N=0;N<270;++N)
        CASE("T-ITM-008",Box.Take("C08").Ok && Box.Transfer("C08",true).Ok);
    CASE("T-ITM-008",Box.Take("M01").Ok && !Box.Transfer("M01",true).Ok && Box.Count("M01")==1 &&
        Box.LockerUsed()==30 && !Box.Stored("M01") && Box.Valid(Cabinet.Snapshot()));
    CASE("T-ITM-008",Box.Transfer("C08",false).Ok && Box.Transfer("C08",true).Ok && Box.Stored("C08")==270);

    FLifeSession Paused(Start);
    auto& Rental=Paused.Assets;
    CASE("T-AST-003",Rental.Buy(28,true) && Rental.SetLet(28,true) && Paused.NextDay() &&
        Rental.SetLet(28,false) && Paused.NextDay() && Rental.LastBill().Rent==0 && Rental.SetLet(28,true));
    CASE("T-AST-003",Paused.NextDay() && Rental.LastBill().Rent==5 && Paused.Snapshot().Economy.Cash==5409);
    Loaded.Assets["r3.house.28.let"]=1;
    CASE("T-AST-007",!A.Valid(Loaded));
    return true;
}
