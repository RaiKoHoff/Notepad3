#include <windows.h>
#include <shobjidl.h>
#include <strsafe.h>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <string>

#include "ToolbarPathsMode.inc"

static bool failNew;
void* operator new(size_t size)
{
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (void* p = malloc(size)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }

struct FakePath { std::wstring text; bool missingBuffer = false; };
using HPATHL = FakePath*;
static int livePaths;
static bool failAllocate, failCopy, failAppend, failRelative, failAbsolute, failAssign, failRename, exists = true, loadBitmap = true;
static int writes, deletes, logs;
static bool selectFile = true;
#if TOOLBAR_TEXT_DIALOG
static int failPathText;
static int dialogCalls;
#endif
static bool renderDirty;
static HBITMAP renderBitmap;
static std::wstring selected = L"C:\\toolbar\\a_very_long_toolbar_bitmap_name.bmp";
static std::wstring iniDefault, iniHot, iniDisabled;
static std::wstring g_tchToolbarBitmap, g_tchToolbarBitmapHot, g_tchToolbarBitmapDisabled;
static struct { bool bCanSaveIniFile = true; } Globals;
static struct { std::wstring IniFile; std::wstring ModuleDirectory; } Paths;
static struct { int ToolBarTheme = 0; } Settings;
constexpr size_t CMDLN_LENGTH_LIMIT = 8192;
constexpr size_t MIDSZ_BUFFER = 512;
constexpr size_t MAX_PATH_EXPLICIT = 260;
constexpr size_t PATHLONG_MAX_CCH = 32768;
constexpr int IDS_MUI_FILTER_BITMAP = 1;
constexpr int IDR_MAINWNDTB = 101;
constexpr int IDR_MAINWNDTB2 = 102;
#define COUNTOF(a) (sizeof(a) / sizeof((a)[0]))

static void DiagLog(LPCWSTR, ...) { ++logs; }
static HPATHL Path_Allocate(LPCWSTR value)
{
    if (failAllocate) { failAllocate = false; return nullptr; }
    ++livePaths;
#if TOOLBAR_TEXT_DIALOG
    if (failPathText) {
        int const failure = failPathText;
        failPathText = 0;
        return new FakePath{ L"", failure == 1 };
    }
#endif
    return new FakePath{ value ? value : L"" };
}
static void Path_Release(HPATHL p) { if (p) { --livePaths; delete p; } }
static LPCWSTR Path_Get(HPATHL p) { return p && !p->missingBuffer ? p->text.c_str() : nullptr; }
static HPATHL Path_Copy(HPATHL p) { if (failCopy) { failCopy = false; return nullptr; } return p ? Path_Allocate(Path_Get(p)) : nullptr; }
#if !TOOLBAR_TEXT_DIALOG
static LPWSTR Path_WriteAccessBuf(HPATHL p, size_t) { return p ? const_cast<LPWSTR>(p->text.c_str()) : nullptr; }
static size_t Path_GetBufCount(HPATHL) { return CMDLN_LENGTH_LIMIT + 1; }
#endif
static bool Path_RelativeToAppChecked(HPATHL, bool, bool, bool)
{
    if (failRelative) { failRelative = false; return false; }
    if (failAssign) { failAssign = false; failNew = true; }
    return true;
}
static bool Path_AbsoluteFromAppChecked(HPATHL, bool) { if (failAbsolute) { failAbsolute = false; return false; } return true; }
static bool Path_Append(HPATHL p, LPCWSTR name)
{
    if (failAppend) { failAppend = false; return false; }
    p->text += L"\\"; p->text += name; return true;
}
static bool Path_IsExistingFile(HPATHL) { return exists; }
static bool Path_IsNotEmpty(HPATHL p) { return p && !p->text.empty(); }
#if !TOOLBAR_TEXT_DIALOG
static void Path_Sanitize(HPATHL) {}
#endif
static bool Path_CanonicalizeExText(HPATHL, LPCWSTR) { return true; }
static bool Path_RenameExtension(HPATHL p, LPCWSTR)
{
    if (failRename) { failRename = false; return false; }
    auto pos = p->text.find_last_of(L'.');
    if (pos != std::wstring::npos) { p->text.erase(pos); }
    return true;
}
static LPCWSTR Path_FindFileName(HPATHL p) { return p->text.c_str() + p->text.find_last_of(L'\\') + 1; }
static bool Path_RemoveFileSpec(HPATHL p) { p->text.erase(p->text.find_last_of(L'\\')); return true; }
static void GetLngString(int, LPWSTR text, size_t count) { StringCchCopyW(text, count, L"Bitmap"); }
static void PrepareFilterStr(LPWSTR) {}
static bool FileOpenDlg(HWND,
#if TOOLBAR_TEXT_DIALOG
    std::wstring& path,
#else
    HPATHL path,
#endif
    LPCWSTR initial, LPCWSTR, LPCWSTR, DWORD)
{
#if TOOLBAR_TEXT_DIALOG
    if (!initial) { std::abort(); }
    ++dialogCalls;
#else
    (void)initial;
#endif
    if (!selectFile) { return false; }
#if TOOLBAR_TEXT_DIALOG
    path = selected;
#else
    path->text = selected;
#endif
    return true;
}
static void IniFileSetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR) { ++writes; }
static void IniFileDelete(LPCWSTR, LPCWSTR, LPCWSTR, bool) { ++deletes; }
static void IniSectionDelete(LPCWSTR, LPCWSTR, bool) { ++deletes; }
static HBITMAP _LoadToolbarBitmapFile(HPATHL) { return loadBitmap ? reinterpret_cast<HBITMAP>(1) : nullptr; }
static HANDLE TestLoadImage(HINSTANCE, LPCWSTR, UINT, int, int, UINT) { return reinterpret_cast<HANDLE>(2); }
#undef LoadImage
#define LoadImage TestLoadImage
static void IniSectionGetStringNoQuotes(LPCWSTR, LPCWSTR key, LPCWSTR, LPWSTR out, size_t count)
{
    const std::wstring& value = wcscmp(key, L"BitmapDefault") == 0 ? iniDefault :
        (wcscmp(key, L"BitmapHot") == 0 ? iniHot : iniDisabled);
    StringCchCopyW(out, count, value.c_str());
}

#include "ToolbarPaths.inc"

static int failures;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

int main()
{
    iniDefault = L"default-long-bitmap-setting";
    iniHot = L"hot-long-bitmap-setting";
    iniDisabled = L"disabled-long-bitmap-setting";
    LoadToolbarSettings();
    CHECK(g_tchToolbarBitmap == iniDefault && g_tchToolbarBitmapHot == iniHot && g_tchToolbarBitmapDisabled == iniDisabled);
    std::wstring previous = g_tchToolbarBitmap;
    failNew = true;
    _AssignAdvancedSetting(g_tchToolbarBitmap, L"new-setting-that-needs-a-much-larger-allocation-than-before", L"BitmapDefault");
    CHECK(g_tchToolbarBitmap == previous && logs == 1);
    iniDefault.assign(200, L'n');
    failNew = true;
    LoadToolbarSettings();
    CHECK(g_tchToolbarBitmap == previous && g_tchToolbarBitmapHot == iniHot && g_tchToolbarBitmapDisabled == iniDisabled);

    writes = deletes = logs = 0;
    CHECK(SelectExternalToolBar(nullptr));
    CHECK(writes == 3 && deletes == 0 && Settings.ToolBarTheme == 2);
    CHECK(g_tchToolbarBitmap == selected && g_tchToolbarBitmapHot.find(L"Hot.bmp") != std::wstring::npos);
    CHECK(g_tchToolbarBitmapDisabled.find(L"Disabled.bmp") != std::wstring::npos && livePaths == 0);

    previous = g_tchToolbarBitmap;
    writes = deletes = 0;
    failRelative = true;
    CHECK(!SelectExternalToolBar(nullptr));
    CHECK(g_tchToolbarBitmap == previous && writes == 0 && deletes == 0 && livePaths == 0);
    std::wstring const previousHot = g_tchToolbarBitmapHot;
    std::wstring const previousDisabled = g_tchToolbarBitmapDisabled;
    failRename = true;
    CHECK(SelectExternalToolBar(nullptr));
    CHECK(writes == 1 && deletes == 0 && g_tchToolbarBitmapHot == previousHot &&
        g_tchToolbarBitmapDisabled == previousDisabled && livePaths == 0);
    selectFile = false;
    deletes = 0;
#if TOOLBAR_TEXT_DIALOG
    failAllocate = true;
#endif
    CHECK(!SelectExternalToolBar(nullptr) && deletes == 2 && livePaths == 0);
#if TOOLBAR_TEXT_DIALOG
    CHECK(failAllocate);
    failAllocate = false;
#endif
    selectFile = true;

#if TOOLBAR_TEXT_DIALOG
    for (int failure = 0; failure <= 2; ++failure) {
        writes = deletes = logs = 0;
        int const previousCalls = dialogCalls;
        int const previousTheme = Settings.ToolBarTheme;
        if (failure) { failPathText = failure; } else { failAllocate = true; }
        CHECK(!SelectExternalToolBar(nullptr));
        CHECK(dialogCalls == previousCalls + 1 && writes == 0 && deletes == 0 && logs == 1 && livePaths == 0);
        CHECK(Settings.ToolBarTheme == previousTheme && g_tchToolbarBitmap == previous &&
            g_tchToolbarBitmapHot == previousHot && g_tchToolbarBitmapDisabled == previousDisabled);
    }
#endif

    HPATHL path = Path_Allocate(L"C:\\a_long_directory\\toolbar.bmp");
    previous = g_tchToolbarBitmap;
    failRelative = true;
    CHECK(!_SetToolbarBitmapPath(g_tchToolbarBitmap, path) && g_tchToolbarBitmap == previous);
    failAssign = true;
    path->text.assign(200, L'x');
    CHECK(!_SetToolbarBitmapPath(g_tchToolbarBitmap, path) && g_tchToolbarBitmap == previous);
    writes = deletes = 0;
    failAppend = true;
    _UpdateToolbarBitmapVariant(path, L"Hot.bmp", g_tchToolbarBitmapHot, L"BitmapHot");
    CHECK(writes == 0 && deletes == 0 && g_tchToolbarBitmapHot == previousHot);
    exists = false;
    _UpdateToolbarBitmapVariant(path, L"Hot.bmp", g_tchToolbarBitmapHot, L"BitmapHot");
    CHECK(g_tchToolbarBitmapHot.empty() && deletes == 1);
    exists = true;
    deletes = 0;
    Path_Release(path);

    bool dirty = false;
    bool preparationFailed = false;
    previous = g_tchToolbarBitmapDisabled;
    failAllocate = true;
    CHECK(!_LoadConfiguredToolbarBitmap(g_tchToolbarBitmapDisabled, L"BitmapDisabled", true, &dirty, &preparationFailed));
    CHECK(g_tchToolbarBitmapDisabled == previous && preparationFailed && !dirty && deletes == 0 && livePaths == 0);
    failAbsolute = true;
    CHECK(!_LoadConfiguredToolbarBitmap(g_tchToolbarBitmapDisabled, L"BitmapDisabled", true, &dirty, &preparationFailed));
    CHECK(g_tchToolbarBitmapDisabled == previous && preparationFailed && !dirty && deletes == 0 && livePaths == 0);
    CHECK(_LoadConfiguredToolbarBitmap(g_tchToolbarBitmapDisabled, L"BitmapDisabled", true, &dirty, &preparationFailed));
    CHECK(g_tchToolbarBitmapDisabled == previous && !preparationFailed && !dirty && livePaths == 0);
    exists = false;
    CHECK(!_LoadConfiguredToolbarBitmap(g_tchToolbarBitmapDisabled, L"BitmapDisabled", true, &dirty, &preparationFailed));
    CHECK(g_tchToolbarBitmapDisabled.empty() && !preparationFailed && dirty && deletes == 1 && livePaths == 0);

    exists = true;
    Settings.ToolBarTheme = 2;
    previous = g_tchToolbarBitmap;
    failAbsolute = true;
    deletes = 0;
    TestRenderToolbar();
    CHECK(Settings.ToolBarTheme == 2 && g_tchToolbarBitmap == previous && !renderDirty && deletes == 0);
    CHECK(renderBitmap == reinterpret_cast<HBITMAP>(2) && livePaths == 0);
    loadBitmap = false;
    TestRenderToolbar();
    CHECK(Settings.ToolBarTheme == 0 && g_tchToolbarBitmap.empty() && renderDirty && deletes == 1);
    CHECK(renderBitmap == reinterpret_cast<HBITMAP>(2) && livePaths == 0);
    return failures ? 1 : 0;
}
