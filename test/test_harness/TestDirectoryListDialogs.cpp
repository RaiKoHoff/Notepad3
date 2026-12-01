#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <string>

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static struct { std::wstring OpenWithDir; std::wstring FavoritesDir; } Settings = { L"open", L"favorites" };
static struct { bool NoFadeHidden; } Flags = { false };
static bool initResult;
static int fillResult;
static int iconCalls;
static int endCalls;
static DWORD reportedError;
static LPCWSTR reportedContext;
static DWORD browseError;

#define DL_ALLOBJECTS 224
#define DS_NAME 0
#define EndDialog TestEndDialog

static bool DirList_Init(HWND, LPCWSTR) { SetLastError(ERROR_ACCESS_DENIED); return initResult; }
static int DirList_Fill(HWND, LPCWSTR, DWORD, LPCWSTR, bool, bool, int, bool) { return fillResult; }
static void DirList_StartIconThread(HWND) { ++iconCalls; }
static BOOL TestEndDialog(HWND, INT_PTR result) { CHECK(result == IDCANCEL); ++endCalls; return TRUE; }
static void InfoBoxLastError(LPCWSTR context, DWORD error) { reportedContext = context; reportedError = error; }
static DWORD Path_BrowseDirectoryText(HWND, LPCWSTR, std::wstring& directory) {
    if (browseError == ERROR_SUCCESS) { directory = L"selected"; }
    return browseError;
}
#include "BrowseDirectorySetting.inc"

static INT_PTR InitOpenWith(HWND hwnd, HWND hwndLV) {
#include "OpenWithInit.inc"
    return FALSE;
}

static INT_PTR InitFavorites(HWND hwnd, HWND hwndLV) {
#include "FavoritesInit.inc"
    return FALSE;
}

static INT_PTR BrowseOpenWith(HWND hwnd, HWND hwndLV) {
#include "OpenWithBrowse.inc"
    return FALSE;
}

static INT_PTR BrowseFavorites(HWND hwnd, HWND hwndLV) {
#include "FavoritesBrowse.inc"
    return FALSE;
}

static void Reset()
{
    iconCalls = endCalls = 0;
    reportedError = 0;
    reportedContext = nullptr;
}

int main()
{
    std::wstring directory = L"previous";
    Reset(); browseError = ERROR_CANCELLED;
    CHECK(!_BrowseDirectorySetting(nullptr, L"title", directory, L"test"));
    CHECK(directory == L"previous" && !reportedContext);
    Reset(); browseError = ERROR_OUTOFMEMORY;
    CHECK(!_BrowseDirectorySetting(nullptr, L"title", directory, L"test"));
    CHECK(directory == L"previous" && reportedError == ERROR_OUTOFMEMORY);
    CHECK(reportedContext && wcscmp(reportedContext, L"test") == 0);
    Reset(); browseError = ERROR_SUCCESS;
    CHECK(_BrowseDirectorySetting(nullptr, L"title", directory, L"test"));
    CHECK(directory == L"selected" && !reportedContext);

    for (int favorite = 0; favorite != 2; ++favorite) {
        auto init = favorite ? InitFavorites : InitOpenWith;
        auto browse = favorite ? BrowseFavorites : BrowseOpenWith;
        LPCWSTR context = favorite ? L"FavoritesDlg" : L"OpenWithDlg";

        Reset(); initResult = false; fillResult = 0;
        CHECK(init(nullptr, nullptr) == TRUE);
        CHECK(endCalls == 1 && iconCalls == 0 && reportedError == ERROR_ACCESS_DENIED);
        CHECK(reportedContext && wcscmp(reportedContext, context) == 0);

        Reset(); initResult = true; fillResult = -1;
        CHECK(init(nullptr, nullptr) == TRUE);
        CHECK(endCalls == 1 && iconCalls == 0);
        Reset();
        CHECK(browse(nullptr, nullptr) == TRUE);
        CHECK(endCalls == 1 && iconCalls == 0);

        Reset(); fillResult = 0;
        CHECK(init(nullptr, nullptr) == FALSE);
        CHECK(endCalls == 0 && iconCalls == 1);
        Reset();
        CHECK(browse(nullptr, nullptr) == FALSE);
        CHECK(endCalls == 0 && iconCalls == 1);
    }
    if (failures) return 1;
    puts("Directory-list dialog branch tests passed.");
    return 0;
}
