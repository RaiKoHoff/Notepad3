#include <windows.h>
#include <shlobj.h>
#include <cstdio>
#include <cstdlib>
#include "Config\Config.h"

int iniSets = 0;
int iniDeletes = 0;
prefix_t g_mxSBPrefix[STATUS_SECTOR_COUNT];
prefix_t g_mxSBPostfix[STATUS_SECTOR_COUNT];

[[noreturn]] static void Unexpected(const char* name)
{
    std::fprintf(stderr, "Unexpected application stub: %s\n", name);
    std::abort();
}

DWORD Path_AbsoluteFromAppText(std::wstring&, bool) { Unexpected(__func__); }
DWORD Path_QueryAttributesPath(LPCWSTR, WIN32_FILE_ATTRIBUTE_DATA*) { Unexpected(__func__); }
void DiagLog(const wchar_t*, ...) { Unexpected(__func__); }
bool testLanguageLoad = false; // LoadLanguageResources may read defaults
size_t IniFileGetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR def, LPWSTR out, size_t cch)
{
    if (!testLanguageLoad) { Unexpected(__func__); }
    StringCchCopyW(out, cch, def);
    return wcslen(out);
}
bool IniFileSetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR) { ++iniSets; return true; }
long IniFileGetLong(LPCWSTR, LPCWSTR, LPCWSTR, long def)
{
    if (!testLanguageLoad) { Unexpected(__func__); }
    return def;
}
bool IniFileDelete(LPCWSTR, LPCWSTR, LPCWSTR, bool) { ++iniDeletes; return true; }
