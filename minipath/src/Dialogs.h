// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* Dialogs.h                                                                   *
*   Definitions for metapath dialog boxes                                     *
*   Based on code from metapath, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#include <uxtheme.h>

BOOL GetDirectory(HWND,int,LPWSTR,LPCWSTR,BOOL);
BOOL GetDirectory2(HWND,int,LPWSTR,const KNOWNFOLDERID*);

INT_PTR CALLBACK RunDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
INT_PTR RunDlg(HWND);

INT_PTR CALLBACK GotoDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
INT_PTR GotoDlg(HWND);

INT_PTR CALLBACK AboutDlgProc(HWND,UINT,WPARAM,LPARAM) noexcept;
INT_PTR OptionsPropSheet(HWND, HINSTANCE);

INT_PTR CALLBACK GetFilterDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
BOOL GetFilterDlg(HWND);

INT_PTR CALLBACK RenameFileDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
BOOL RenameFileDlg(HWND);

INT_PTR CALLBACK CopyMoveDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
BOOL CopyMoveDlg(HWND, UINT*);

INT_PTR CALLBACK OpenWithDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
BOOL OpenWithDlg(HWND, LPDLITEM);

INT_PTR CALLBACK NewDirDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
BOOL NewDirDlg(HWND,LPWSTR);

INT_PTR CALLBACK FindWinDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
INT_PTR CALLBACK FindTargetDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;

int  ErrorMessage(int, UINT, ...);
DWORD MsgBoxLastError(LPCWSTR lpszMessage, DWORD dwErrID);

#define SetExplorerTheme(hwnd) SetWindowTheme((hwnd), L"Explorer", nullptr)

inline void InitWindowCommon(HWND hwnd, BOOL bSetExplorerTheme)
{
    if (bSetExplorerTheme) {
        SetExplorerTheme(hwnd);
    } else {
        SetWindowTheme(hwnd, L"", L"");
    }
    //SetWindowLayoutRTL(hwnd, Settings.DialogsLayoutRTL);
}


// End of Dialogs.h
