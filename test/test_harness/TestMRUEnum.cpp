#include <windows.h>
#include <strsafe.h>
#include <cstdio>
#include <cwchar>

struct MRULIST {
    int iSize;
    LPWSTR pszItems[4];
};
using LPMRULIST = MRULIST*;

#define StringCchLenW(s, n) wcsnlen_s((s), (n) ? (n) : STRSAFE_MAX_CCH)
#include "MRUEnum.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    WCHAR first[] = L"first";
    WCHAR second[] = L"12345678";
    WCHAR exact[] = L"1234567";
    MRULIST mru = { 4, { first, second, exact, nullptr } };
    WCHAR output[8] = {};
    CHECK(MRU_Enum(&mru, 0, nullptr, 0) == 3);
    CHECK(MRU_Enum(&mru, 0, output, 8) == 5 && wcscmp(output, first) == 0);
    CHECK(MRU_Enum(&mru, 1, output, 8) == 7 && wcscmp(output, L"1234567") == 0);
    CHECK(MRU_Enum(&mru, 2, output, 8) == 7 && wcscmp(output, exact) == 0);
    CHECK(MRU_Enum(&mru, -1, output, 8) == -1);
    CHECK(MRU_Enum(&mru, 3, output, 8) == -1);
    CHECK(MRU_Enum(nullptr, 0, output, 8) == 0);
    if (failures) { return 1; }
    std::puts("MRU enumeration checks passed");
    return 0;
}
