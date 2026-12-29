#pragma once

#include "../Data/Rows.h"

namespace JiangAn
{
// 仅在启动时发布完整的表。所有查询指针在表的生命周期内有效。
class FDataTable
{
public:
    static const FDataTable& Get();
    static TUniquePtr<const FDataTable> Load(const FString& Directory, FString& Error);
    const FRelationRules& Contacts() const { return Relations; }
    const FGameRules& Rules() const { return GameRules; }

    const TArray<FName>& ItemIds() const { return Catalog; }
    const FItemRow* FindItem(FName Id) const { return Items.Find(Id); }
    const FFurnitureRow* FindFurniture(FName Id) const { return Furniture.Find(Id); }
    const FHouseRow* FindHouse(FName Id) const { return Houses.Find(Id); }
    const FStallRow* FindStall(int32 Level) const { return Stalls.Find(Level); }
    const FCarRow* FindCar(FName Id) const { return Cars.Find(Id); }
    const FPetRow* FindPet(FName Id) const { return Pets.Find(Id); }
    const FRenovationRow* FindRenovation(const FString& Level) const { return Renovations.Find(Level); }
    const FDisplayRow* FindDisplay(const FString& Name) const { return Displays.Find(Name); }
    const FVisitorRow* FindVisitor(const FString& Text) const { return Visitors.Find(Text); }
    const FCapRow* FindCap(FName Key) const { return Caps.Find(Key); }
    const FGameplayRow* FindGameplay(FName Id) const { return Gameplay.Find(Id); }
    const FInteriorRow* FindInterior(FName Id) const { return Interiors.Find(Id); }
    const TMap<FString, int32>& Counts() const { return RowCounts; }

private:
    FDataTable() = default;
    FGameRules GameRules{};
    FRelationRules Relations{};
    TArray<FName> Catalog;
    TMap<FName, FItemRow> Items;
    TMap<FName, FFurnitureRow> Furniture;
    TMap<FName, FHouseRow> Houses;
    TMap<int32, FStallRow> Stalls;
    TMap<FName, FCarRow> Cars;
    TMap<FName, FPetRow> Pets;
    TMap<FString, FRenovationRow> Renovations;
    TMap<FString, FDisplayRow> Displays;
    TMap<FString, FVisitorRow> Visitors;
    TMap<FName, FCapRow> Caps;
    TMap<FName, FGameplayRow> Gameplay;
    TMap<FName, FInteriorRow> Interiors;
    TMap<FString, int32> RowCounts;
};
}
