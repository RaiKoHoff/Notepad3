#ifndef CINTERFACE
#define CINTERFACE
#endif
#include <windows.h>
#include <shlobj.h>

extern "C" DWORD WINAPI TestRunExpandEnvironmentStringsW(LPCWSTR, LPWSTR, DWORD);
extern "C" HRESULT WINAPI TestRunGetKnownFolderPath(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR*);
extern "C" DWORD WINAPI TestRunGetCurrentDirectoryW(DWORD, LPWSTR);
extern "C" DWORD WINAPI TestRunGetModuleFileNameW(HMODULE, LPWSTR, DWORD);

#define ExpandEnvironmentStringsW TestRunExpandEnvironmentStringsW
#define SHGetKnownFolderPath TestRunGetKnownFolderPath
#define GetCurrentDirectoryW TestRunGetCurrentDirectoryW
#define GetModuleFileNameW TestRunGetModuleFileNameW
