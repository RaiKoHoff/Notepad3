#include <cstdio>
#include <string>
#include <shlobj.h>
extern "C" {
#include "PathLib.h"
}

extern "C" {
void TestSetBrowseMode(int);
int TestBrowseShows();
int TestBrowseDialogReleases();
int TestBrowseItemReleases();
LPCWSTR TestBrowseInitial();
void TestFailHeap(int);
bool TestHeapFailed();
void TestSetShellMode(int);
int TestShellSaves();
LPCWSTR TestShellSavePath();
}

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    const std::wstring original = L"C:\\initial\\directory-long-enough-to-allocate";
    std::wstring directory = original;
    TestSetBrowseMode(1);
    CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_SUCCESS);
    CHECK(directory == L"D:\\selected\\directory-long-enough-to-allocate");
    CHECK(wcscmp(TestBrowseInitial(), original.c_str()) == 0);
    CHECK(TestBrowseShows() == 1 && TestBrowseDialogReleases() == 1 && TestBrowseItemReleases() == 2);

    for (int mode = 2; mode <= 5; ++mode) {
        directory = original;
        TestSetBrowseMode(mode);
        DWORD const error = Path_BrowseDirectoryText(nullptr, L"title", directory);
        CHECK(error == static_cast<DWORD>(mode == 2 ? ERROR_CANCELLED : mode == 4 ? ERROR_GEN_FAILURE : ERROR_OUTOFMEMORY));
        CHECK(directory == original && TestBrowseShows() == 1 && TestBrowseDialogReleases() == 1);
        CHECK(TestBrowseItemReleases() == (mode == 2 || mode == 3 ? 1 : 2));
    }
    for (int mode = 6; mode <= 8; ++mode) {
        directory = original;
        TestSetBrowseMode(mode);
        CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_GEN_FAILURE);
        CHECK(directory == original);
        CHECK(TestBrowseShows() == (mode == 7 ? 0 : 1));
        CHECK(TestBrowseDialogReleases() == (mode == 7 ? 0 : 1));
        CHECK(TestBrowseItemReleases() == (mode == 7 ? 0 : mode == 6 ? 1 : 2));
    }

    HPATHL path = Path_Allocate(original.c_str());
    CHECK(path != nullptr);
    TestSetBrowseMode(1);
    CHECK(Path_BrowseDirectory(nullptr, L"title", path, path, true));
    CHECK(wcscmp(Path_Get(path), L"D:\\selected\\directory-long-enough-to-allocate") == 0);
    CHECK(wcscmp(TestBrowseInitial(), original.c_str()) == 0);
    Path_Release(path);
    path = Path_Allocate(original.c_str());
    TestSetBrowseMode(1);
    TestFailHeap(1);
    CHECK(!Path_BrowseDirectory(nullptr, L"title", path, path, true));
    CHECK(TestHeapFailed() && wcscmp(Path_Get(path), original.c_str()) == 0);
    Path_Release(path);
    TestSetBrowseMode(0);
    path = Path_Allocate(L"C:\\target\\file.txt");
    CHECK(path != nullptr);
    TestSetShellMode(1);
    CHECK(Path_CreateFavLnkPath(L"sample", path, L"C:\\favorites"));
    CHECK(TestShellSaves() == 1 && wcscmp(TestShellSavePath(), L"C:\\favorites\\sample.lnk") == 0);
    TestSetShellMode(5);
    CHECK(!Path_CreateFavLnkPath(L"sample", path, L"C:\\favorites") && TestShellSaves() == 0);
    TestSetShellMode(0);
    Path_Release(path);
    if (failures) return 1;
    puts("Directory browse checks passed.");
    return 0;
}
