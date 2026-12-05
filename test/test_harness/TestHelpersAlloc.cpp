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

// C++ linkage, as DarkMode.h declares it; TestHelpers.c cannot define it.
DWORD GetWindowsBuildNumber(LPDWORD, LPDWORD) { std::abort(); }

#include "ResolveSelectionForOpen.inc"

// Fixture copies abort on truncation: a short buffer is a harness error, not a production result.
static void CopyOut(WCHAR* output, size_t capacity, const std::wstring& text)
{
    if (FAILED(StringCchCopyW(output, capacity, text.c_str()))) {
        std::abort();
    }
}

extern "C" bool TestHyperlinkPathPreparation(LPCWSTR szUnEscW, bool* prepared)
{
    *prepared = false;
#include "HyperlinkPathPreparation.inc"
    *prepared = true;
    return true;
}

extern "C" bool TestResolveSelectionForOpen(WCHAR* output, size_t capacity, int* line, bool* isDir)
{
    std::wstring path;
    if (!_ResolveSelectionForOpen(path, line, isDir)) {
        return false;
    }
    CopyOut(output, capacity, path);
    return true;
}

extern "C" bool TestResolveSelectionToPath(LPCWSTR token, WCHAR* output, size_t capacity, bool* isDir)
{
    std::wstring path;
    bool const exists = ResolveSelectionToPath(token, path, isDir);
    CopyOut(output, capacity, path);
    return exists;
}

extern "C" bool TestExtractSelection(WCHAR* output, size_t capacity)
{
    std::wstring token;
    bool const ok = ExtractSelectionOrTokenAtCaret(token);
    return SUCCEEDED(StringCchCopyW(output, capacity, token.c_str())) && ok;
}

extern "C" bool TestDirectoryView(LPCWSTR path, LPCWSTR expected)
{
    return Path_DirectoryViewText(path) == std::wstring_view(expected);
}

extern "C" bool TestRemoveFileSpec(WCHAR* path, size_t capacity)
{
    std::wstring const directory(Path_DirectoryViewText(path));
    CopyOut(path, capacity, directory);
    return !directory.empty();
}

extern "C" bool TestCanonicalizeEx(WCHAR* path, size_t capacity, LPCWSTR base)
{
    std::wstring text(path);
    if (!Path_CanonicalizeText(text, base)) {
        return false;
    }
    CopyOut(path, capacity, text);
    return true;
}

extern "C" int TestComparePaths(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize)
{
    return Path_StrgComparePathText(first, second, base, normalize);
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

// An armed allocation failure is meant for the function under test, not for this copy.
extern "C" bool TestCanonicalizeWithDocAnchor(WCHAR* path, size_t capacity)
{
    bool const failNew = failNextNew;
    int const failAt = failNewAt;
    failNextNew = false;
    failNewAt = 0;
    std::wstring text(path);
    failNextNew = failNew;
    failNewAt = failAt;
    if (!Path_CanonicalizeWithDocAnchorText(text)) {
        return false;
    }
    CopyOut(path, capacity, text);
    return true;
}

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
