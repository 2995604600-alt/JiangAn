// 逻辑层验证入口：在无 UE 环境运行 FLife 的纯逻辑测试。
#include "Life.h"
#include <cstdio>

bool TestCore(const char* DataDir);

int main(int argc, char** argv)
{
    printf("=== FLife 逻辑测试 ===\n");
    bool SaveOK = FLife::Test();
    printf("\n--- 分项 ---\n");
    printf("Test():        %s\n", SaveOK ? "PASS" : "FAIL");
    bool RecoveryOK = FLife::RecoveryTest();
    printf("RecoveryTest():%s\n", RecoveryOK ? "PASS" : "FAIL");
    bool CoreOK = argc == 2 && TestCore(argv[1]);
    const bool Passed = SaveOK && RecoveryOK && CoreOK;
    printf("\n=== %s ===\n", Passed ? "ALL PASS" : "FAILED");
    return Passed ? 0 : 1;
}
