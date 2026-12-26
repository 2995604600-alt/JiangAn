// 逻辑层验证入口：在无 UE 环境运行 FLife 的纯逻辑测试。
#include "Life.h"
#include <cstdio>

int main()
{
    printf("=== FLife 逻辑测试 ===\n");
    bool SaveOK = FLife::Test();
    printf("\n--- 分项 ---\n");
    printf("Test():        %s\n", SaveOK ? "PASS" : "FAIL");
    bool RecoveryOK = FLife::RecoveryTest();
    printf("RecoveryTest():%s\n", RecoveryOK ? "PASS" : "FAIL");
    printf("\n=== %s ===\n", (SaveOK && RecoveryOK) ? "ALL PASS" : "FAILED");
    return (SaveOK && RecoveryOK) ? 0 : 1;
}
