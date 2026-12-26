#pragma once
#include <fstream>
#include <sys/stat.h>

struct FFileHelper
{
    static bool SaveStringToFile(const FString& Data, const char* Path, bool Append = false)
    {
        std::string P(Path);
        size_t Pos = P.rfind('/');
        if (Pos != std::string::npos)
        {
            if (!IFileManager::Get().MakeDirectory(P.substr(0, Pos).c_str(), true)) return false;
        }
        std::ofstream F(P, std::ios::binary | (Append ? std::ios::app : std::ios::trunc));
        if (!F) return false;
        F << Data.S;
        return true;
    }

    static bool LoadFileToString(FString& Out, const char* Path)
    {
        std::ifstream F(Path, std::ios::binary);
        if (!F) return false;
        Out.S.assign(std::istreambuf_iterator<char>(F), std::istreambuf_iterator<char>());
        return true;
    }
};
