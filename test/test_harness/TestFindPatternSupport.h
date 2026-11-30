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
}
