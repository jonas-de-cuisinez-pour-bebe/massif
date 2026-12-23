// Faux Unreal : juste de quoi compiler MsfTrainer.cpp et MsfPilot.cpp hors du jeu, avec une horloge qu'on avance a la main. Voir ../pilote.cpp.
#pragma once
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#define PLATFORM_MAC 0
#define TEXT(x) x
#define UE_DOUBLE_PI 3.14159265358979323846
#define UE_DOUBLE_TWO_PI 6.28318530717958647692
typedef uint8_t uint8; typedef uint16_t uint16; typedef int32_t int32; typedef uint32_t uint32; typedef char TCHAR;
template <class T> struct TArray
{
	std::vector<T> v;
	int32 Add(const T& x) { v.push_back(x); return int32(v.size()) - 1; } int32 Num() const { return int32(v.size()); }
	T& operator[](int32 i) { return v[size_t(i)]; } const T& operator[](int32 i) const { return v[size_t(i)]; }
	auto begin() { return v.begin(); } auto end() { return v.end(); } auto begin() const { return v.begin(); } auto end() const { return v.end(); }
};
template <class T> struct TConstArrayView { const T* p = nullptr; int32 n = 0; };
struct FString
{
	std::string s;
	FString() {} FString(const char* c) : s(c) {}
	bool IsEmpty() const { return s.empty(); } void Reset() { s.clear(); }
	bool operator==(const char* c) const { return s == c; } const char* operator*() const { return s.c_str(); }
	FString& operator+=(const FString& o) { s += o.s; return *this; } FString operator/(const char* o) const { return FString((s + "/" + o).c_str()); }
	static FString Printf(const char* f, ...) { char b[4096]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return FString(b); }
	int32 ParseIntoArray(TArray<FString>& o, const char* sep) const { o.v.clear(); size_t d = 0; while (d <= s.size()) { size_t f = s.find(sep, d); if (f == std::string::npos) f = s.size(); if (f > d) o.v.push_back(FString(s.substr(d, f - d).c_str())); d = f + strlen(sep); } return o.Num(); }
};
struct FCString { static double Atod(const char* c) { return atof(c); } };
struct FMath
{
	template <class A> static A Max(A a, A b) { return a > b ? a : b; } template <class A> static A Min(A a, A b) { return a < b ? a : b; }
	template <class A> static A Clamp(A v, A a, A b) { return v < a ? a : v > b ? b : v; } template <class A> static A Abs(A v) { return v < 0 ? -v : v; }
	static double Sqrt(double v) { return std::sqrt(v); } static double Sin(double v) { return std::sin(v); } static double Cos(double v) { return std::cos(v); } static double Atan(double v) { return std::atan(v); }
	static double Fmod(double a, double b) { return std::fmod(a, b); } static int32 FloorToInt32(double v) { return int32(std::floor(v)); }
};
struct FCriticalSection {}; struct FScopeLock { FScopeLock(FCriticalSection*) {} };
inline double GHeure = 1000;
struct FPlatformTime { static double Seconds() { return GHeure; } };
struct FVector
{
	double X = 0, Y = 0, Z = 0; FVector() {} FVector(double x, double y, double z) : X(x), Y(y), Z(z) {}
	FVector operator+(const FVector& o) const { return { X + o.X, Y + o.Y, Z + o.Z }; } FVector operator-(const FVector& o) const { return { X - o.X, Y - o.Y, Z - o.Z }; } FVector operator*(double k) const { return { X * k, Y * k, Z * k }; }
	double Size2D() const { return std::sqrt(X * X + Y * Y); }
};
struct FDateTime { static FDateTime Now() { return {}; } FString ToString(const char*) const { return "essai"; } };
struct FCommandLine { static std::string& S() { static std::string s; return s; } static const char* Get() { return S().c_str(); } };
struct FParse
{
	static bool Value(const char* l, const char* k, FString& o) { const char* p = strstr(l, k); if (!p) return false; p += strlen(k); const char* f = strchr(p, ' '); o = FString(std::string(p, f ? size_t(f - p) : strlen(p)).c_str()); return true; }
	static bool Value(const char* l, const char* k, double& o) { const char* p = strstr(l, k); if (!p) return false; o = atof(p + strlen(k)); return true; }
};
struct FPaths { static FString ProjectSavedDir() { return "/dev"; } };
struct IFileManager { static IFileManager& Get() { static IFileManager m; return m; } long FileSize(const char*) { return 0; } void Delete(const char*) {} };
enum { FILEWRITE_Append = 8 };
struct FFileHelper { enum class EEncodingOptions { ForceUTF8WithoutBOM }; static bool SaveStringToFile(const FString&, const char*, EEncodingOptions, IFileManager*, int) { return true; } }; // rien ne va sur le disque
inline FString GGameUserSettingsIni("ini");
struct FConfig
{
	bool GetString(const char*, const char*, FString&, const FString&) { return false; } bool GetDouble(const char*, const char*, double&, const FString&) { return false; } bool GetBool(const char*, const char*, bool&, const FString&) { return false; }
	void SetString(const char*, const char*, const char*, const FString&) {} void SetDouble(const char*, const char*, double, const FString&) {} void SetBool(const char*, const char*, bool, const FString&) {} void Flush(bool, const FString&) {}
};
inline FConfig* GConfig = new FConfig;
