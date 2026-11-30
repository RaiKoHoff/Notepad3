static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    FindReplaceInit();
    CHECK(IsFindPatternEmpty() && LengthOfFindPattern() == 0);

    SetFindPattern(L"wide \u00e9");
    CHECK(!IsFindPatternEmpty() && LengthOfFindPattern() == 6);
    CHECK(std::wcscmp(GetFindPattern(), L"wide \u00e9") == 0);
    SetFindPatternMB("utf8 \xf0\x9f\x98\x80");
    CHECK(std::wcscmp(GetFindPattern(), L"utf8 \U0001f600") == 0);
    CHECK(LengthOfFindPattern() == 7);
    CHECK(SetFindPatternMB("\xff") && std::wcscmp(GetFindPattern(), L"\ufffd") == 0);
    CHECK(SetFindPatternMB(NULL) && IsFindPatternEmpty());
    SetFindPattern(L"prefix suffix");
    SetFindPattern(GetFindPattern() + 7);
    CHECK(std::wcscmp(GetFindPattern(), L"suffix") == 0);
    SetFindPattern(NULL);
    CHECK(IsFindPatternEmpty() && LengthOfFindPattern() == 0);

    SetFindPattern(L"previous");
    wchar_t longPattern[256];
    std::wmemset(longPattern, L'x', 255);
    longPattern[255] = L'\0';
    for (int failure = 1; failure <= 2; ++failure) {
        int const before = diagnostics;
        failNew = failure;
        SetFindPattern(longPattern);
        CHECK(failNew == 0 && diagnostics == before + 1);
        CHECK(std::wcscmp(GetFindPattern(), L"previous") == 0);
    }

    for (int failure = 1; failure <= 2; ++failure) {
        int const before = diagnostics;
        failConversionAt = failure;
        CHECK(!SetFindPatternMB("replacement"));
        CHECK(failConversionAt == 0 && diagnostics == before + 1);
        CHECK(std::wcscmp(GetFindPattern(), L"previous") == 0);
    }

    selectionData.chFindPattern = StrgCreate(L"");
    selectionText = "selection \xc3\xa9";
    CHECK(FindReplaceUseSelection() == &selectionData);
    CHECK(prepared == 1 && std::wcscmp(GetFindPattern(), L"selection \u00e9") == 0);
    CHECK(std::wcscmp(StrgGet(selectionData.chFindPattern), L"selection \u00e9") == 0);
    char longSelection[256];
    std::memset(longSelection, 'y', 255);
    longSelection[255] = '\0';
    selectionText = longSelection;
    for (int failure = 1; failure <= 2; ++failure) {
        int const before = diagnostics;
        failNew = failure;
        CHECK(FindReplaceUseSelection() == NULL);
        CHECK(failNew == 0 && diagnostics == before + 1 && prepared == 1);
        CHECK(std::wcscmp(GetFindPattern(), L"selection \u00e9") == 0);
    }
    failConversionAt = 2;
    CHECK(FindReplaceUseSelection() == NULL);
    CHECK(failConversionAt == 0 && prepared == 1);
    CHECK(std::wcscmp(GetFindPattern(), L"selection \u00e9") == 0);
    selectionText = "";
    CHECK(FindReplaceUseSelection() == NULL && prepared == 1);
    StrgDestroy(selectionData.chFindPattern);
    FindReplaceRelease();
    if (failures) { return 1; }
    std::puts("Find pattern tests passed.");
    return 0;
}
