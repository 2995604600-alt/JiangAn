#include "Core/DataTable.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

namespace JiangAn
{
const FDataTable& FDataTable::Get()
{
    static const auto Tables = [] {
        FString Error;
        auto Result = Load(FPaths::ProjectDir() / TEXT("Data"), Error);
        if (!Result)
        {
            UE_LOG(LogTemp, Fatal, TEXT("JiangAn data load failed: %s"), *Error);
        }
        return Result;
    }();
    return *Tables;
}
}

class FJiangAnModule : public FDefaultGameModuleImpl
{
public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
        const auto& Tables = JiangAn::FDataTable::Get();
        UE_LOG(LogTemp, Display, TEXT("JiangAn loaded %d data tables"), Tables.Counts().Num());
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FJiangAnModule, JiangAn, "JiangAn");
