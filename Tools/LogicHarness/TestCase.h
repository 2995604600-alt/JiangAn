#pragma once
#include <cstdio>
#include <set>
#include <string>

// 同一用例可以有多组输入。所有断言均通过后，主程序才打印去重的覆盖清单。
inline std::set<std::string> PassedCases;
#define CASE(Id, Expr) do { \
    if (!(Expr)) { std::fprintf(stderr, "%s %s:%d failed: %s\n", Id, __FILE__, __LINE__, #Expr); return false; } \
    PassedCases.insert(Id); \
} while (false)
