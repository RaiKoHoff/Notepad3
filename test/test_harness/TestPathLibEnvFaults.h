#ifndef CINTERFACE
#define CINTERFACE
#endif
#include <windows.h>

extern "C" DWORD WINAPI TestPathGetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
extern "C" void WINAPI TestPathOutputDebugStringW(LPCWSTR);
#define GetEnvironmentVariableW TestPathGetEnvironmentVariableW
#define OutputDebugStringW TestPathOutputDebugStringW
