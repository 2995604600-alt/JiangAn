#include "Life.h"
#include "TestCase.h"

// 只锁定只读原型的可观察行为。这些结果不能替代新系统验收。
static bool RecoveryAndErrands()
{
    FString Tip;
    FLife H;
    CASE("T-REC-001", H.RecoveryStop(Tip) == -1);
    H.Food = H.Cash = 0;
    H.Hour = 11;
    CASE("T-REC-002", H.RecoveryStop(Tip) == 2);
    H.Energy = 0;
    CASE("T-REC-003", H.RecoveryStop(Tip) == 0);
    FLife Late;
    Late.Hour = H.Hour = 23;
    CASE("T-REC-004", Late.RecoveryStop(Tip) == 1);
    CASE("T-REC-005", H.RecoveryStop(Tip) == 1);

    for (int N = 0; N < 6; ++N)
    {
        FLife W;
        W.Day = 3;
        W.Bond[N] = 2;
        const auto Job = W.Errand(N);
        W.Hour = Job.Close;
        CASE("T-ERR-001", !W.RunErrand(N).IsEmpty() && W.Cash == 60 && W.Visit[N] == 0);
        W.Hour -= 3;
        CASE("T-ERR-004", W.RunErrand(N).IsEmpty() && W.Hour == Job.Close - 2 && W.Cash == 60 + Job.Income);
        CASE("T-ERR-002", W.Bond[N] == 3);
        CASE("T-ERR-003", W.Visit[N] == W.Day);
        CASE("T-ERR-005", !W.RunErrand(N).IsEmpty() && W.Cash == 60 + Job.Income && W.Hour == Job.Close - 2);
    }
    FLife Empty;
    Empty.Hour = 11;
    Empty.Food = 0;
    CASE("T-ERR-006", Empty.RunErrand(2).IsEmpty() && Empty.Food == 25);
    return true;
}

static bool StallAndRepair()
{
    FLife L;
    CASE("T-ECO-001", L.Cash == 60);
    CASE("T-ECO-004", L.Stock == 6);
    FLife Opening;
    Opening.Skill = 5;
    CASE("T-STL-001", !Opening.Apply(4, 1).IsEmpty() && Opening.Cash == 60 && !Opening.Stall);
    Opening.Skill = 4;
    Opening.Cash = 700;
    CASE("T-STL-006", !Opening.Apply(4, 1).IsEmpty() && Opening.Cash == 700 && !Opening.Stall);
    Opening.Cash = 600;
    CASE("T-ECO-002", !Opening.Apply(4, 1).IsEmpty() && !Opening.Stall);
    Opening.Skill = 5;
    Opening.Cash = 599;
    CASE("T-STL-007", !Opening.Apply(4, 1).IsEmpty() && Opening.Cash == 599 && !Opening.Stall);
    Opening.Cash = 600;
    CASE("T-ECO-003", Opening.Apply(4, 1).IsEmpty() && Opening.Cash == 0 && Opening.Stall == 1);
    CASE("T-STL-002", Opening.Apply(4, 1).IsEmpty() && Opening.Cash == 55 && Opening.Stall == 1);
    CASE("T-STL-003", Opening.Apply(4, 0).IsEmpty() && Opening.Sales > 0);
    for (int Day = 0; Day < 8; ++Day)
        CASE("T-STL-004", L.Apply(4, 0).IsEmpty() && L.Apply(2, 1).IsEmpty() &&
             L.Apply(3, 0).IsEmpty() && L.Apply(1, 0).IsEmpty() && L.Stall == 0);
    const int Before = L.Cash;
    CASE("T-STL-005", L.Apply(4, 1).IsEmpty() && L.Stall == 1 && L.Cash == Before - 600);

    FLife Shop;
    Shop.Skill = 5;
    Shop.Tools = Shop.Stall = 1;
    Shop.Hour = 10;
    Shop.Cash = 700;
    const int Base = Shop.Offer(4, 0).Income;
    const int Who = Shop.Rider();
    FLife Normal = Shop, Fine = Shop, Discount = Shop, Wrong = Shop;
    CASE("T-REP-001", Normal.Repair(0, 0).IsEmpty() && Normal.Profit == Base && Normal.Cash == 700 + Base);
    CASE("T-REP-002", Fine.Repair(1, Shop.Fault()).IsEmpty() && Fine.Profit == Base + Shop.Tip());
    CASE("T-REP-003", Discount.Repair(2, 0).IsEmpty() && Discount.Profit == Base - 18);
    CASE("T-REP-004", Wrong.Repair(1, (Shop.Fault() + 1) % 3).IsEmpty() && Wrong.Profit == Base);
    for (const auto* Trial : {&Normal, &Fine, &Discount, &Wrong})
        CASE("T-REP-005", Trial->Receipts.Num() == 1 && Trial->Receipts[0].Amount == Trial->Profit);
    CASE("T-REP-008", Fine.Bond[Who] == 1 && Discount.Bond[Who] == 2 && Wrong.Bond[Who] == 0);
    Shop.Hour = 18;
    CASE("T-REP-006", !Shop.Repair(1, 0).IsEmpty() && Shop.Stock == 6);
    Shop.Hour = 17;
    Shop.Energy = 25;
    CASE("T-REP-007", !Shop.Repair(1, 0).IsEmpty() && Shop.Energy == 25 && Shop.Stock == 6);
    return true;
}

static bool Economy()
{
    FLife S;
    S.Cash = 2000;
    for (int Job : {30, 21, 50, 40, 10, 1})
    {
        const int P = S.Contact();
        CASE("T-ECO-015", S.Quest(P).IsEmpty() && S.Apply(Job / 10, Job % 10).IsEmpty() && S.Quest(P).IsEmpty());
    }
    CASE("T-ECO-015", S.Story == 18);
    S.Skill = 5;
    CASE("T-ECO-005", S.Apply(4, 1).IsEmpty() && S.Manage(0).IsEmpty() && S.SupplyCost() == 60);
    CASE("T-ECO-006", S.Manage(1).IsEmpty() && S.Manage(2).IsEmpty() && S.Tools == 1 && S.UpgradeCost() == 180);
    CASE("T-ECO-007", S.Apply(4, 0).IsEmpty() && S.Turnover() == 248);
    CASE("T-ECO-008", S.Sales == 4);
    CASE("T-ECO-009", S.Stock == 8);
    CASE("T-ECO-010", S.Profit == 8);
    FLife Friend;
    CASE("T-ECO-011", Friend.Talk(5, true) && Friend.Offer(5, 0).Income == 42);
    CASE("T-ECO-012", S.Receipts.Num() == 3 && S.Receipts[0].Amount == 248 &&
         S.Receipts[1].Amount == -180 && S.Receipts[2].Amount == -60);
    S.Cash = 9999;
    for (int I = 0; I < 7; ++I)
    {
        S.Stock = 0;
        ++S.Day;
        CASE("T-ECO-013", S.Manage(0).IsEmpty());
    }
    CASE("T-ECO-013", S.Receipts.Num() == 5);
    CASE("T-ECO-014", S.Receipts.Last().Day == S.Day - 4);
    return true;
}

bool TestLegacyCases()
{
    return RecoveryAndErrands() && StallAndRepair() && Economy();
}
