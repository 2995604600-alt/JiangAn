#pragma once
#include "CoreMinimal.h"

struct FShift
{
 const TCHAR* Label;
 int CostHours, Income, Stamina, Satiety, MoodChange, Close;
};
struct FStreetReceipt
{
 int Day,Hour,Kind,Customer,Quantity,Amount;
};
struct FFreightLedger
{
 int Trips=0,Total=0,Day=0,Hour=0,Type=0,Stars=0,Paid=0;
};
struct FLife
{
 FFreightLedger Freight;
 int Day=1, Hour=7, Cash=60, Energy=90, Food=75, Mood=70, Skill=0, Stall=0;
 int Bond[6]={}, Visit[6]={};
 int Story=0,Stock=6,Tools=0,Price=1,Sales=0,Profit=0;
 // Each chapter progresses from offer to work to hand-in. Step 9 opens the cart.
 int BookStep=0,BookHelp=0,BookDay=0,Recommended=0,GroupDay=0,PartsPaid=0;
 int BookPlace() const {return FMath::Min(2,BookStep/3);}
 int Helpers() const {return (BookHelp&1)+((BookHelp>>1)&1)+((BookHelp>>2)&1);}
 int GroupPrice(int N) const {return N==3?27:64-Helpers()*4;}
 FString BookQuest(int Place,int Action);
 FString GroupBuy(int N);
 FString CanRead() const;
 const TCHAR* ReaderReply(int P) const;
 int SupplyCost() const {return PartsPaid;}
 int UpgradeCost() const {return Tools*(120+60*Tools);}
 int Turnover() const {return Profit+SupplyCost()+UpgradeCost();}
 int Rider() const {return (Day+Sales+Hour/3)%6;}
 int Fault() const {return (Sales+Day+Hour+Tools)%3;}
 int Tip() const {return 24+Tools*6+Bond[Rider()]*3;}
 FString Repair(int Option,int Answer);
 TArray<FStreetReceipt> Receipts;
 void Record(int Kind,int Customer,int Count,int Amount);
 const TCHAR* Review(int P) const;
 int Clients() const;
 FString Manage(int C);
 int Contact() const;
 FString Quest(int P);
 int RecoveryStop(FString& Suggestion) const;
 FShift MarketOffer(int P,int C) const;
 FString VisitMarket(int P,int C);
 FShift Errand(int P) const;
 FString RunErrand(int P);
 bool Talk(int P,bool Help);
 FShift Base(int P,int C) const;
 FShift Offer(int Place,int Choice) const;
 FString Apply(int Place,int Choice);
 enum class EResume { Fresh, Current, Pending, Backup, Damaged };
 EResume Resume(const FString& Path);
 static bool RecoveryTest();
 bool Save(const FString& Path) const;
 bool Load(const FString& Path);
 static bool Test();
};
