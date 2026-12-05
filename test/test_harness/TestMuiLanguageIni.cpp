#include <windows.h>
#include <shlobj.h>
#include <cstdio>
#include <cstdlib>
#include "Config\Config.h"

extern "C" int iniSets = 0;
extern "C" int iniDeletes = 0;
// C++ linkage, as Notepad3.cpp defines them; TestMuiLanguage.c cannot define them.
prefix_t g_mxSBPrefix[STATUS_SECTOR_COUNT];
prefix_t g_mxSBPostfix[STATUS_SECTOR_COUNT];

[[noreturn]] static void Unexpected(const char* name)
{
    std::fprintf(stderr, "Unexpected application stub: %s\n", name);
    std::abort();
}

bool Path_AbsoluteFromAppText(std::wstring&, bool) { Unexpected(__func__); }
DWORD Path_GetFileAttributesPath(LPCWSTR) { Unexpected(__func__); }
size_t IniFileGetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, size_t) { Unexpected(__func__); }
bool IniFileSetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR) { ++iniSets; return true; }
long IniFileGetLong(LPCWSTR, LPCWSTR, LPCWSTR, long) { Unexpected(__func__); }
bool IniFileDelete(LPCWSTR, LPCWSTR, LPCWSTR, bool) { ++iniDeletes; return true; }
