// 逻辑层验证替身：只提供 Life.cpp / Freight.h 用得到的最小引擎 API。
// 不是 UE 的替代品，仅用于在无引擎环境编译并运行纯逻辑测试。
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <algorithm>
#include <fstream>
#include <sys/stat.h>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#ifdef _MSC_VER
#define S_ISREG(mode) (((mode) & _S_IFMT) == _S_IFREG)
#define S_ISDIR(mode) (((mode) & _S_IFMT) == _S_IFDIR)
#endif

template <typename T> struct TArray;

using TCHAR = char;
using int64 = long long;
using uint8 = uint8_t;
using int32 = int32_t;
using uint32 = uint32_t;
using uint64 = uint64_t;

#define TEXT(x) x
#define TCHAR_TO_UTF8(x) (x)
#define UTF8_TO_TCHAR(x) (x)
#define MoveTemp(x) std::move(x)
constexpr int NAME_SIZE = 1024;
template<class T> using TUniquePtr = std::unique_ptr<T>;

template<class T>
struct TOptional : std::optional<T>
{
    using std::optional<T>::optional;
    bool IsSet() const { return this->has_value(); }
    const T& GetValue() const { return this->value(); }
    T Get(T Default) const { return this->value_or(Default); }
};

template<class K, class V>
struct TMap
{
    std::map<K, V> Data;
    int32 Num() const { return static_cast<int32>(Data.size()); }
    bool Contains(const K& Key) const { return Data.count(Key) != 0; }
    void Add(const K& Key, V Value) { Data.emplace(Key, std::move(Value)); }
    V* Find(const K& Key)
    {
        auto It=Data.find(Key);
        return It==Data.end()?nullptr:&It->second;
    }
    const V* Find(const K& Key) const
    {
        const auto It = Data.find(Key);
        return It == Data.end() ? nullptr : &It->second;
    }
};

// ---------- FVector2D ----------
struct FVector2D
{
    double X = 0., Y = 0.;
    FVector2D() = default;
    FVector2D(double InX, double InY) : X(InX), Y(InY) {}
    FVector2D operator+(const FVector2D& R) const { return {X + R.X, Y + R.Y}; }
    FVector2D operator-(const FVector2D& R) const { return {X - R.X, Y - R.Y}; }
    FVector2D operator*(float S) const { return {X * S, Y * S}; }
    FVector2D& operator+=(const FVector2D& R) { X += R.X; Y += R.Y; return *this; }
    bool operator==(const FVector2D& R) const { return X == R.X && Y == R.Y; }
};

// ---------- FGuid ----------
struct FGuid
{
    uint64 Sequence;
    static FGuid NewGuid() { static uint64 Next = 0; return {++Next}; }
    std::string ToString() const
    {
        char Buffer[33];
        std::snprintf(Buffer, sizeof(Buffer), "%032llx", static_cast<unsigned long long>(Sequence));
        return Buffer;
    }
};

// ---------- TArray ----------
template <typename T>
struct TArray
{
    std::vector<T> V;
    int32 Num() const { return (int32)V.size(); }
    bool IsEmpty() const { return V.empty(); }
    void Add(const T& X) { V.push_back(X); }
    void Empty() { V.clear(); }
    T& operator[](int32 I) { return V[(size_t)I]; }
    const T& operator[](int32 I) const { return V[(size_t)I]; }
    void Insert(const T& X, int32 At) { V.insert(V.begin() + At, X); }
    void Pop() { if (!V.empty()) V.pop_back(); }
    void SetNum(int32 N) { V.resize((size_t)N); }
    T& Last() { return V.back(); }
    const T& Last() const { return V.back(); }
    bool IsValidIndex(int32 I) const { return I >= 0 && I < (int32)V.size(); }
    typename std::vector<T>::iterator begin() { return V.begin(); }
    typename std::vector<T>::iterator end() { return V.end(); }
    typename std::vector<T>::const_iterator begin() const { return V.begin(); }
    typename std::vector<T>::const_iterator end() const { return V.end(); }
    bool operator==(const TArray& R) const { return V == R.V; }
};

// ---------- FString ----------
struct FString
{
    std::string S;

    FString() = default;
    FString(const char* In) : S(In ? In : "") {}
    FString(std::string In) : S(std::move(In)) {}

    const char* operator*() const { return S.c_str(); }
    int32 Len() const { return (int32)S.size(); }
    bool IsEmpty() const { return S.empty(); }
    void Empty() { S.clear(); }
    bool Contains(const FString& N) const { return S.find(N.S) != std::string::npos; }
    bool StartsWith(const FString& N) const { return S.rfind(N.S, 0) == 0; }
    bool EndsWith(const FString& N) const { return S.size() >= N.S.size() && S.compare(S.size() - N.S.size(), N.S.size(), N.S) == 0; }
    FString ToString() const { return *this; }
    FString Mid(int32 Start, int32 Count) const { return S.substr(Start, Count); }
    FString Replace(const FString& From, const FString& To) const
    {
        std::string R = S;
        size_t P = 0;
        while ((P = R.find(From.S, P)) != std::string::npos) { R.replace(P, From.S.size(), To.S); P += To.S.size(); }
        return R;
    }
    void ParseIntoArray(TArray<FString>& Out, const char* Delim, bool = false) const
    {
        Out.Empty();
        std::vector<FString> Tmp;
        ParseIntoArray(Tmp, Delim);
        for (auto& X : Tmp) Out.Add(X);
    }
    void ParseIntoArray(std::vector<FString>& Out, const char* Delim) const
    {
        Out.clear();
        size_t Start = 0, P;
        while ((P = S.find(Delim, Start)) != std::string::npos)
        {
            Out.push_back(FString(S.substr(Start, P - Start)));
            Start = P + strlen(Delim);
        }
        Out.push_back(FString(S.substr(Start)));
    }

    FString& operator+=(const FString& R) { S += R.S; return *this; }
    FString& operator+=(const char* R) { if (R) S += R; return *this; }
    bool operator==(const FString& R) const { return S == R.S; }
    bool operator!=(const FString& R) const { return S != R.S; }
    bool operator<(const FString& R) const { return S < R.S; }

    static FString FromInt(int32 V)
    {
        char B[32];
        snprintf(B, sizeof(B), "%d", V);
        return FString(B);
    }

    // 仅支持 %d 与 %s
    static FString Printf(const char* Fmt, ...);
};

using FName = FString;

inline FString FString::Printf(const char* Fmt, ...)
{
    std::string Out;
    va_list Args;
    va_start(Args, Fmt);
    for (const char* P = Fmt; P && *P; ++P)
    {
        if (*P != '%') { Out += *P; continue; }
        ++P;
        if (!*P) break;
        if (*P == 'd')
        {
            char B[32];
            snprintf(B, sizeof(B), "%d", va_arg(Args, int));
            Out += B;
        }
        else if (*P == 's')
        {
            const char* V = va_arg(Args, const char*);
            Out += (V ? V : "");
        }
        else { Out += *P; }
    }
    va_end(Args);
    return FString(Out);
}

inline FString operator+(const FString& A, const FString& B) { return FString(A.S + B.S); }
inline FString operator+(const FString& A, const char* B) { return FString(A.S + (B ? B : "")); }
inline FString operator+(const char* A, const FString& B) { return FString(std::string(A ? A : "") + B.S); }
// 路径拼接：A / B -> "A/B"
inline FString operator/(const FString& A, const FString& B)
{
    if (A.IsEmpty()) return B;
    if (B.IsEmpty()) return A;
    std::string R = A.S;
    if (R.back() != '/') R += '/';
    R += B.S;
    return R;
}

// ---------- FMath ----------
struct FMath
{
    template <typename T> static T Min(T A, T B) { return A < B ? A : B; }
    template <typename T> static T Max(T A, T B) { return A > B ? A : B; }
    template <typename T> static T Clamp(T V, T Lo, T Hi) { return V < Lo ? Lo : (V > Hi ? Hi : V); }
    static int32 RandRange(int32 Lo, int32 Hi) { return Lo + (std::rand() % (Hi - Lo + 1)); }
};

// ---------- FPaths ----------
struct FPaths
{
    static FString ProjectSavedDir() { return FString("./Saved/"); }
    static FString GetPath(const FString& In)
    {
        size_t P = In.S.rfind('/');
        return P == std::string::npos ? FString("") : FString(In.S.substr(0, P));
    }
};

// ---------- FCString ----------
struct FCString
{
    static int32 Atoi(const char* S) { return S ? (int32)std::strtol(S, nullptr, 10) : 0; }
    static int64 Atoi64(const char* S) { return S ? (int64)std::strtoll(S, nullptr, 10) : 0; }
};

// ---------- IFileManager ----------
enum ECopyResult { COPY_OK = 0, COPY_Fail = 1 };

struct IFileManager
{
    static IFileManager& Get() { static IFileManager M; return M; }

    bool FileExists(const char* P) { struct stat St; return P && ::stat(P, &St) == 0 && S_ISREG(St.st_mode); }

    int64 FileSize(const char* P)
    {
        struct stat St;
        if (!P || ::stat(P, &St) != 0) return -1;
        return (int64)St.st_size;
    }

    bool MakeDirectory(const char* P, bool /*Tree*/)
    {
        if (!P || !*P) return false;
        std::error_code Error;
        std::filesystem::create_directories(P, Error);
        return !Error && IsDirectory(P);
    }

    bool IsDirectory(const char* P) { struct stat St; return P && ::stat(P, &St) == 0 && S_ISDIR(St.st_mode); }

    ECopyResult Copy(const char* Dest, const char* Src, bool /*Overwrite*/)
    {
        std::ifstream F(Src, std::ios::binary);
        if (!F) return COPY_Fail;
        std::string Dir;
        std::string D(Dest);
        size_t P = D.rfind('/');
        if (P != std::string::npos)
        {
            Dir = D.substr(0, P);
            MakeDirectory(Dir.c_str(), true);
        }
        std::ofstream O(Dest, std::ios::binary | std::ios::trunc);
        if (!O) return COPY_Fail;
        O << F.rdbuf();
        return COPY_OK;
    }

    bool Move(const char* Dest, const char* Src, bool /*Overwrite*/)
    {
        if (COPY_OK != Copy(Dest, Src, true)) return false;
        return ::remove(Src) == 0;
    }
};
