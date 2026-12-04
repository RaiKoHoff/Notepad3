#include <cstdlib>
#include <new>
#include <stdexcept>
#include <string>

extern "C" {
#include "Helpers.h"
#include "PathLib.h"
DWORD InfoBoxLastError(LPCWSTR message, DWORD error);
PATHS_T Paths{};
bool TestSetCurrentFile(LPCWSTR text)
{
    try {
        Paths.CurrentFile = text ? text : L"";
        return true;
    }
    catch (const std::bad_alloc&) {
        return false;
    }
}
bool TestSetWorkingDirectory(LPCWSTR text)
{
    try {
        Paths.WorkingDirectory = text;
        return true;
    }
    catch (const std::bad_alloc&) {
        return false;
    }
    catch (const std::length_error&) {
        return false;
    }
}
}

#include "ResolveSelectionForOpen.inc"

extern "C" bool TestHyperlinkPathPreparation(LPCWSTR szUnEscW, bool* prepared)
{
    *prepared = false;
#include "HyperlinkPathPreparation.inc"
    *prepared = true;
#if !HYPERLINK_PATH_TEXT
    Path_Release(hfile_pth);
#endif
    return true;
}

extern "C" HPATHL TestResolveSelectionForOpen(int* line, bool* isDir)
{
    std::wstring path;
    return _ResolveSelectionForOpen(path, line, isDir) ? Path_Allocate(path.c_str()) : NULL;
}

extern "C" bool TestResolveSelectionToPath(LPCWSTR token, HPATHL output, bool* isDir)
{
    std::wstring path;
    bool const exists = ResolveSelectionToPath(token, path, isDir);
    Path_Reset(output, path.c_str());
    return exists;
}

extern "C" bool TestExtractSelection(WCHAR* output, size_t capacity)
{
    std::wstring token;
    bool const ok = ExtractSelectionOrTokenAtCaret(token);
    return SUCCEEDED(StringCchCopyW(output, capacity, token.c_str())) && ok;
}

extern "C" bool TestDirectoryView(HPATHL path, LPCWSTR expected)
{
    return Path_DirectoryViewText(Path_Get(path)) == std::wstring_view(expected);
}

extern "C" bool TestRemoveFileSpec(HPATHL path)
{
    std::wstring const directory(Path_DirectoryViewText(Path_Get(path)));
    return Path_Reset(path, directory.c_str()) > 0;
}

extern "C" bool TestCanonicalizeEx(HPATHL path, LPCWSTR base)
{
    std::wstring text(Path_Get(path) ? Path_Get(path) : L"");
    return Path_CanonicalizeText(text, base) && Path_Reset(path, text.c_str()) >= 0 &&
        text == (Path_Get(path) ? Path_Get(path) : L"");
}

extern "C" int TestComparePaths(HPATHL first, HPATHL second, LPCWSTR base, bool normalize)
{
    return Path_StrgComparePathText(Path_Get(first) ? Path_Get(first) : L"",
                                    Path_Get(second) ? Path_Get(second) : L"", base, normalize);
}

static bool failNextNew;
static int failNewAt;
static int newCalls;

extern "C" void TestFailNextNew(void)
{
    failNextNew = true;
}

extern "C" void TestFailNewAt(int at)
{
    failNewAt = at;
    newCalls = 0;
}

// Disarms the counted fault and reports whether it fired.
extern "C" bool TestNewFailed(void)
{
    bool const failed = failNewAt == 0;
    failNewAt = 0;
    return failed;
}

#if !DOC_ANCHOR_HANDLE
// An armed allocation failure is meant for the function under test, not for this copy.
extern "C" bool TestCanonicalizeWithDocAnchor(HPATHL path)
{
    bool const failNew = failNextNew;
    int const failAt = failNewAt;
    failNextNew = false;
    failNewAt = 0;
    std::wstring text(Path_Get(path));
    failNextNew = failNew;
    failNewAt = failAt;
    if (!Path_CanonicalizeWithDocAnchorText(text)) {
        return false;
    }
    return Path_Reset(path, text.c_str()) > 0;
}
#endif

void* operator new(size_t size)
{
    if (failNextNew) {
        failNextNew = false;
        throw std::bad_alloc();
    }
    if (failNewAt && ++newCalls == failNewAt) {
        failNewAt = 0;
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) {
        return memory;
    }
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
