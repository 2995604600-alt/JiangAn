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
            std::string Dir = P.substr(0, Pos);
            std::string Cur;
            for (size_t I = 0; I < Dir.size(); ++I)
            {
                Cur += Dir[I];
                if (Dir[I] == '/') mkdir(Cur.c_str(), 0755);
            }
            mkdir(Dir.c_str(), 0755);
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
