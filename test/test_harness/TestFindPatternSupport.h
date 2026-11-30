#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string>

static int failNew;
void* operator new(size_t size) {
    if (failNew == 1) { failNew = 0; throw std::bad_alloc(); }
    if (failNew == 2) { failNew = 0; throw std::length_error("injected"); }
    if (void* p = std::malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

extern "C" {
#include "TestFindReplaceSupport.h"
#include "DynStrg.h"
#include "FindReplace.h"

static bool failPatternHeap;
static bool failDynStrgAlloc;
static bool failDynStrgRealloc;
LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
    if (failDynStrgAlloc) { failDynStrgAlloc = false; return NULL; }
    return HeapAlloc(heap, flags, bytes);
}
LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T bytes) {
    if (failDynStrgRealloc) { failDynStrgRealloc = false; return NULL; }
    return HeapReAlloc(heap, flags, memory, bytes);
}
BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID memory) {
    return HeapFree(heap, flags, memory);
}
static LPVOID TestPatternAllocMem(size_t bytes, DWORD flags) {
    if (failPatternHeap) { failPatternHeap = false; return NULL; }
    return AllocMem(bytes, flags);
}
#define AllocMem TestPatternAllocMem

GLOBALS_T Globals;
SETTINGS_T Settings;
PATHS_T Paths;
HANDLE g_hndlScintilla;

int timsort(void*, size_t, size_t, int (*)(const void*, const void*)) { std::abort(); }
DWORD InfoBoxLastError(LPCWSTR, DWORD) { std::abort(); }
DWORD GetWindowsBuildNumber(LPDWORD, LPDWORD) { std::abort(); }
LRESULT WINAPI Scintilla_DirectFunction(HANDLE, UINT, WPARAM, LPARAM) { std::abort(); }

static int diagnostics;
void TestPatternDiagLog(const wchar_t*, ...) { ++diagnostics; }
#define DiagLog TestPatternDiagLog

static int failConversionAt;
int TestPatternMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH input, int inputLength, LPWSTR output, int outputLength) {
    if (failConversionAt && --failConversionAt == 0) { return 0; }
    return MultiByteToWideChar(codePage, flags, input, inputLength, output, outputLength);
}
#define MultiByteToWideChar TestPatternMultiByteToWideChar

static LPCSTR selectionText = "";
static EDITFINDREPLACE selectionData = INIT_EFR_DATA;
static int prepared;
#define SciCall_IsSelectionEmpty TestPatternSelectionEmpty
#define SciCall_GetCurrentPos TestPatternCurrentPos
bool SciCall_IsSelectionEmpty() { return false; }
DocPos SciCall_GetCurrentPos() { return 0; }
size_t SciCall_GetSelText(const char* text) {
    size_t const len = std::strlen(selectionText);
    if (text) { std::memcpy(const_cast<char*>(text), selectionText, len + 1); }
    return len;
}
void EditSelectWordAtPos(DocPos, bool) { std::abort(); }
LPEDITFINDREPLACE FindReplacePrepare() { ++prepared; return &selectionData; }
void ReleaseEFR(LPEDITFINDREPLACE) {}

static LPCWSTR clipboardText = L"";
static LPCWSTR mruText = L"";
static size_t clipboardCapacity;
static int mruCapacity;
static int clipboardReads;
static int mruReads;
void EditGetClipboardW(LPWSTR output, size_t capacity) {
    ++clipboardReads;
    clipboardCapacity = capacity;
    StringCchCopyW(output, capacity, clipboardText);
}
int MRU_Enum(LPMRULIST, int, LPWSTR output, int capacity) {
    ++mruReads;
    mruCapacity = capacity;
    StringCchCopyN(output, capacity, mruText, capacity);
    return (int)wcslen(output);
}
}
