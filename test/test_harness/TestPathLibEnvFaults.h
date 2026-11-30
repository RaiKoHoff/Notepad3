#ifndef CINTERFACE
#define CINTERFACE
#endif
#include <windows.h>

extern "C" DWORD WINAPI TestPathGetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
extern "C" void WINAPI TestPathOutputDebugStringW(LPCWSTR);
extern "C" DWORD WINAPI TestSearchPathW(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR, LPWSTR*);
extern "C" DWORD WINAPI TestFinalPathW(HANDLE, LPWSTR, DWORD, DWORD);
extern "C" DWORD WINAPI TestLongPathW(LPCWSTR, LPWSTR, DWORD);
extern "C" DWORD WINAPI TestShortPathW(LPCWSTR, LPWSTR, DWORD);
extern "C" DWORD WINAPI TestExpandEnvironmentStringsW(LPCWSTR, LPWSTR, DWORD);
#define GetEnvironmentVariableW TestPathGetEnvironmentVariableW
#define OutputDebugStringW TestPathOutputDebugStringW
#define SearchPathW TestSearchPathW
#define GetFinalPathNameByHandleW TestFinalPathW
#define GetLongPathNameW TestLongPathW
#define GetShortPathNameW TestShortPathW
#define ExpandEnvironmentStringsW TestExpandEnvironmentStringsW
