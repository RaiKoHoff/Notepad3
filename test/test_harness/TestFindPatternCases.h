static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static void TestPreparedFind()
{
    EDITFINDREPLACE efr = INIT_EFR_DATA;
    efr.chFindPattern = StrgCreate(L"current");
    SetFindPattern(L"last");
    CHECK(std::wcscmp(_EditGetFindStrg(NULL, &efr, true), L"current") == 0);
    CHECK(std::wcscmp(GetFindPattern(), L"current") == 0);

    StrgReset(efr.chFindPattern, L"");
    SetFindPattern(L"last");
    CHECK(std::wcscmp(_EditGetFindStrg(NULL, &efr, true), L"last") == 0);
    CHECK(std::wcscmp(StrgGet(efr.chFindPattern), L"last") == 0);

    StrgReset(efr.chFindPattern, L"");
    SetFindPattern(L"");
    Settings.SearchByClipboardIfEmpty = true;
    clipboardText = L"clipboard";
    mruText = L"history";
    clipboardReads = mruReads = 0;
    CHECK(std::wcscmp(_EditGetFindStrg(NULL, &efr, true), L"clipboard") == 0);
    CHECK(clipboardReads == 1 && mruReads == 0);

    StrgReset(efr.chFindPattern, L"");
    SetFindPattern(L"");
    clipboardText = L"";
    CHECK(std::wcscmp(_EditGetFindStrg(NULL, &efr, true), L"history") == 0);
    CHECK(mruReads == 1);

    StrgReset(efr.chFindPattern, L"a*b?c");
    efr.bWildcardSearch = true;
    efr.fuFlags = 0;
    CHECK(std::wcscmp(_EditGetFindStrg(NULL, &efr, false), L"a.*b.c") == 0);
    CHECK((efr.fuFlags & SCFIND_REGEXP) != 0);
    CHECK(std::wcscmp(GetFindPattern(), L"a*b?c") == 0);

    efr.bWildcardSearch = false;
    efr.fuFlags = 0;
    efr.bTransformBS = true;
    StrgReset(efr.chFindPattern, L"a\\tb");
    CHECK(std::wcscmp(_EditGetFindStrg(NULL, &efr, false), L"a\tb") == 0);
    efr.fuFlags = SCFIND_REGEXP;
    CHECK(std::wcscmp(_EditGetFindStrg(NULL, &efr, false), L"a\\tb") == 0);

    wchar_t longText[5001];
    std::wmemset(longText, L'x', 5000);
    longText[5000] = L'\0';
    efr.fuFlags = 0;
    efr.bTransformBS = false;
    StrgReset(efr.chFindPattern, longText);
    CHECK(std::wcslen(_EditGetFindStrg(NULL, &efr, false)) == 5000);
    StrgReset(efr.chFindPattern, L"");
    SetFindPattern(L"");
    clipboardText = longText;
    CHECK(std::wcslen(_EditGetFindStrg(NULL, &efr, true)) == FNDRPL_BUFFER);
    CHECK(clipboardCapacity == FNDRPL_BUFFER + 1);
    StrgReset(efr.chFindPattern, L"");
    SetFindPattern(L"");
    clipboardText = L"";
    mruText = longText;
    CHECK(std::wcslen(_EditGetFindStrg(NULL, &efr, true)) == FNDRPL_BUFFER);
    CHECK(mruCapacity == FNDRPL_BUFFER + 1);

    StrgReset(efr.chFindPattern, longText);
    SetFindPattern(L"previous");
    for (int failure = 1; failure <= 2; ++failure) {
        int const before = diagnostics;
        failNew = failure;
        CHECK(_EditGetFindStrg(NULL, &efr, false) == NULL);
        CHECK(failNew == 0 && diagnostics == before + 1);
        CHECK(std::wcscmp(GetFindPattern(), L"previous") == 0);
    }

    StrgReset(efr.chFindPattern, L"a*b");
    efr.bWildcardSearch = true;
    efr.fuFlags = 0;
    for (int failure = 1; failure <= 2; ++failure) {
        int const before = diagnostics;
        failNew = failure;
        CHECK(_EditGetFindStrg(NULL, &efr, false) == NULL);
        CHECK(failNew == 0 && diagnostics == before + 1 && efr.fuFlags == 0);
        CHECK(std::wcscmp(GetFindPattern(), L"a*b") == 0);
    }
    int const before = diagnostics;
    failPatternHeap = true;
    CHECK(_EditGetFindStrg(NULL, &efr, false) == NULL);
    CHECK(!failPatternHeap && diagnostics == before + 1 && efr.fuFlags == 0);
    CHECK(std::wcscmp(GetFindPattern(), L"a*b") == 0);
    StrgDestroy(efr.chFindPattern);

    efr.bWildcardSearch = false;
    SetFindPattern(longText);
    efr.chFindPattern = StrgCreate(NULL);
    failDynStrgAlloc = true;
    CHECK(_EditGetFindStrg(NULL, &efr, true) == NULL);
    CHECK(!failDynStrgAlloc && StrgIsEmpty(efr.chFindPattern));
    CHECK(std::wcscmp(GetFindPattern(), longText) == 0);
    StrgDestroy(efr.chFindPattern);

    efr.chFindPattern = StrgCreate(L"");
    failDynStrgRealloc = true;
    CHECK(_EditGetFindStrg(NULL, &efr, true) == NULL);
    CHECK(!failDynStrgRealloc && StrgIsEmpty(efr.chFindPattern));
    CHECK(std::wcscmp(GetFindPattern(), longText) == 0);
    StrgDestroy(efr.chFindPattern);
    efr.chFindPattern = NULL;
    int const beforeInvalid = diagnostics;
    CHECK(_EditGetFindStrg(NULL, &efr, true) == NULL);
    CHECK(_EditGetFindStrg(NULL, &efr, false) == NULL);
    CHECK(diagnostics == beforeInvalid + 2);
}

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
    TestPreparedFind();
    FindReplaceRelease();
    if (failures) { return 1; }
    std::puts("Find pattern tests passed.");
    return 0;
}
