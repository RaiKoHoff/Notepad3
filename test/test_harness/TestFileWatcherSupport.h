#pragma once

#include <windows.h>
#include <assert.h>
#include <new>
#include <stdexcept>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <wchar.h>

static int failNewAt;
static int failNewKind;
void* operator new(size_t size) {
    if (failNewAt && --failNewAt == 0) {
        if (failNewKind == 2) { throw std::length_error("injected"); }
        throw std::bad_alloc();
    }
    if (void* p = malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }

#define IS_VALID_HANDLE(h) ((h) && (h) != INVALID_HANDLE_VALUE)
#define WM_FILECHANGEDNOTIFY (WM_USER + 2)
#define WM_FILEWATCHFAILED (WM_USER + 3)
#define ID_WATCHTIMER 1
#define ID_ATOMICSAVETIMER 2
#define FWMTH_BOTH 2
#define MIN_FC_POLL_INTERVAL 100

typedef const wchar_t* HPATHL;
static struct { HWND hwndMain = reinterpret_cast<HWND>(1); } Globals;
static struct { LONG64 FileCheckInterval = 500; } FileWatching;
static struct { int FileWatchingMethod = 0; } Settings2;
static struct { std::wstring CurrentFile = L"C:\\directory\\owned"; } Paths;

[[maybe_unused]] static bool Path_IsEmpty(HPATHL path) { return !path || !*path; }
[[maybe_unused]] static bool Path_IsNotEmpty(HPATHL path) { return !Path_IsEmpty(path); }
[[maybe_unused]] static LPCWSTR Path_Get(HPATHL path) { return path; }
[[maybe_unused]] static std::wstring_view Path_DirectoryViewText(LPCWSTR path) {
    std::wstring_view const text(path);
    size_t const slash = text.rfind(L'\\');
    return slash == std::wstring_view::npos ? text : text.substr(0, slash);
}
static HPATHL TestPathAllocate(LPCWSTR);
static bool TestPathRemoveFileSpec(HPATHL);
static int pathAllocations;
static int pathFrees;
[[maybe_unused]] static void Path_Release(HPATHL path) {
    if (path) { ++pathFrees; free(const_cast<wchar_t*>(path)); }
}
static LONG64 GetTicks_ms() { return (LONG64)GetTickCount64(); }
static bool IsAppClosing() { return false; }
static void CALLBACK WatchTimerProc(HWND, UINT, UINT_PTR, DWORD) {}

static bool TestGetAttributes(HPATHL, GET_FILEEX_INFO_LEVELS, LPVOID);
static HANDLE TestFindFirst(LPCWSTR, BOOL, DWORD);
static BOOL TestFindNext(HANDLE);
static BOOL TestPostMessage(HWND, UINT, WPARAM, LPARAM);
static UINT_PTR TestSetTimer(HWND, UINT_PTR, UINT, TIMERPROC);
static BOOL TestKillTimer(HWND, UINT_PTR);
static DWORD TestWaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD);
static uintptr_t TestBeginThread(void*, unsigned, unsigned (__stdcall*)(void*), void*, unsigned, unsigned*);
static HANDLE TestCreateEvent(LPSECURITY_ATTRIBUTES, BOOL, BOOL, LPCWSTR);
static void DiagLog(const wchar_t*, ...);

#define Path_GetFileAttributesExPath TestGetAttributes
#define Path_Allocate TestPathAllocate
#define Path_RemoveFileSpec TestPathRemoveFileSpec
#define _beginthreadex TestBeginThread
#undef CreateEvent
#define CreateEvent TestCreateEvent
#define FindFirstChangeNotificationW TestFindFirst
#define FindNextChangeNotification TestFindNext
#define FindCloseChangeNotification CloseHandle
#define SetTimer TestSetTimer
#define KillTimer TestKillTimer
#define WaitForMultipleObjects TestWaitForMultipleObjects
#undef PostMessage
#define PostMessage TestPostMessage
