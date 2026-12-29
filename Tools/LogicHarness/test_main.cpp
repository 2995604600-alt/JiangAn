// 逻辑层验证入口：在无 UE 环境运行 FLife 的纯逻辑测试。
#include "Life.h"
#include "TestCase.h"
#include <cstdio>

bool TestItems();
bool TestAssets();
bool TestHome();
bool TestActivities();
bool TestRelations();
bool TestStory();
bool TestTravel();
bool TestR3Route(const char* Reference);
bool TestCore(const char* DataDir);
bool TestLegacyCases();
bool TestR2(const char* Report);

int main(int argc, char** argv)
{
    printf("=== FLife 逻辑测试 ===\n");
    bool SaveOK = FLife::Test();
    printf("\n--- 分项 ---\n");
    printf("Test():        %s\n", SaveOK ? "PASS" : "FAIL");
    bool RecoveryOK = FLife::RecoveryTest();
    printf("RecoveryTest():%s\n", RecoveryOK ? "PASS" : "FAIL");
    bool CoreOK = argc == 3 && TestCore(argv[1]);
    const bool Passed = SaveOK && RecoveryOK && CoreOK && TestLegacyCases() && TestR2(argv[2]) && TestItems() && TestAssets() && TestHome() && TestTravel() && TestR3Route(argv[2]) && TestActivities() && TestRelations() && TestStory();
    if (Passed)
    {
        for (const auto& Id : PassedCases) printf("PASS %s\n", Id.c_str());
        printf("Numbered cases passed (including legacy): %zu\n", PassedCases.size());
    }
    printf("\n=== %s ===\n", Passed ? "ALL PASS" : "FAILED");
    return Passed ? 0 : 1;
}
