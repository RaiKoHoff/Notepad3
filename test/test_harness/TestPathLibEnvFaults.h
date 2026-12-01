#ifndef CINTERFACE
#define CINTERFACE
#endif
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>

extern "C" DWORD WINAPI TestPathGetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
extern "C" void WINAPI TestPathOutputDebugStringW(LPCWSTR);
extern "C" DWORD WINAPI TestSearchPathW(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR, LPWSTR*);
extern "C" DWORD WINAPI TestFinalPathW(HANDLE, LPWSTR, DWORD, DWORD);
extern "C" DWORD WINAPI TestLongPathW(LPCWSTR, LPWSTR, DWORD);
extern "C" DWORD WINAPI TestShortPathW(LPCWSTR, LPWSTR, DWORD);
extern "C" DWORD WINAPI TestExpandEnvironmentStringsW(LPCWSTR, LPWSTR, DWORD);
extern "C" DWORD WINAPI TestPathGetModuleFileNameW(HMODULE, LPWSTR, DWORD);
extern "C" DWORD WINAPI TestPathGetCurrentDirectoryW(DWORD, LPWSTR);
extern "C" HRESULT WINAPI TestPathGetKnownFolderPath(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR*);
extern "C" BOOL WINAPI TestPathIsRootW(LPCWSTR);
extern "C" BOOL WINAPI TestPathIsRelativeW(LPCWSTR);
extern "C" HRESULT WINAPI TestPathCoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
extern "C" DWORD WINAPI TestPathGetFileAttributesW(LPCWSTR);
extern "C" BOOL WINAPI TestPathGetFileAttributesExW(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
extern "C" HRESULT WINAPI TestPathCreateItem(LPCWSTR, IBindCtx*, REFIID, void**);
#define GetEnvironmentVariableW TestPathGetEnvironmentVariableW
#define OutputDebugStringW TestPathOutputDebugStringW
#define SearchPathW TestSearchPathW
#define GetFinalPathNameByHandleW TestFinalPathW
#define GetLongPathNameW TestLongPathW
#define GetShortPathNameW TestShortPathW
#define ExpandEnvironmentStringsW TestExpandEnvironmentStringsW
#define GetModuleFileNameW TestPathGetModuleFileNameW
#define GetCurrentDirectoryW TestPathGetCurrentDirectoryW
#define SHGetKnownFolderPath TestPathGetKnownFolderPath
#define PathIsRootW TestPathIsRootW
#define PathIsRelativeW TestPathIsRelativeW
#define CoCreateInstance TestPathCoCreateInstance
#define GetFileAttributesW TestPathGetFileAttributesW
#define GetFileAttributesExW TestPathGetFileAttributesExW
#define SHCreateItemFromParsingName TestPathCreateItem
