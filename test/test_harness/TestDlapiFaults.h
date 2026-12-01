#define CINTERFACE
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>

#ifdef __cplusplus
extern "C" {
#endif
DWORD_PTR WINAPI TestDlapiGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags);
HRESULT WINAPI TestDlapiBindToParent(PCIDLIST_ABSOLUTE pidl, REFIID iid, void** parent, PCUITEMID_CHILD* child);
BOOL WINAPI TestDlapiPostMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
HRESULT WINAPI TestDlapiStrRetToBuf(STRRET* value, PCUITEMID_CHILD pidl, LPWSTR buffer, UINT count);
LRESULT WINAPI TestDlapiSendMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
#ifdef __cplusplus
}
#endif

#define SHGetFileInfoW TestDlapiGetFileInfo
#define SHBindToParent TestDlapiBindToParent
#define StrRetToBufW TestDlapiStrRetToBuf
#undef SendMessage
#define SendMessage TestDlapiSendMessage
#undef PostMessage
#define PostMessage TestDlapiPostMessage
