; CI smoke test (test\TestAhkNotepad3.cmd runs it in the Win32 and x64 jobs): Notepad3 starts with
; settings.ini, shows it in the title, opens and closes the About box, and fills the language menu
; once on its first open.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

Np3Start('"settings.ini"')
Pass("main window")

title := WinGetTitle("ahk_id " . Np3Hwnd)
Info("title", title)
ExpectTrue("title names Notepad3", InStr(title, "Notepad3"), title)
ExpectTrue("title names settings.ini", InStr(title, "settings.ini"), title)
ExpectTrue("title names the run folder", InStr(title, RunDir), title)

Np3Cmd(43000) ; IDM_HELP_ABOUT
about := WaitDlg("About Notepad3", 3)
if !about {
    Fail("about box", "not displayed")
} else {
    Pass("about box")
    ExpectTrue("about box closes", DlgEnd(about, IDOK, 2), "still open after IDOK")
}

; The Settings popup (first item IDM_SET_TABSASSPACES) gains the language submenu's three entries on
; its first WM_INITMENUPOPUP, and not again on the next.
if !FileExist(RunDir . "\lng\de-DE\np3lng.dll.mui") {
    Warn("language menu", "no German language pack next to the binary")
} else {
    hMenu := DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr")
    found := false
    Loop DllCall("GetMenuItemCount", "Ptr", hMenu, "Int") {
        pos := A_Index - 1
        popup := DllCall("GetSubMenu", "Ptr", hMenu, "Int", pos, "Ptr")
        if (DllCall("GetMenuItemID", "Ptr", popup, "Int", 0, "UInt") != 42010)
            continue
        found := true
        before := DllCall("GetMenuItemCount", "Ptr", popup, "Int")
        SendMessage(0x0117, popup, pos, , "ahk_id " . Np3Hwnd) ; WM_INITMENUPOPUP
        languages := DllCall("GetSubMenu", "Ptr", popup, "Int", 0, "Ptr")
        english := DllCall("GetMenuState", "Ptr", languages, "UInt", 34501, "UInt", 0, "Int") ; IDS_MUI_LANG_EN_US
        german := DllCall("GetMenuState", "Ptr", languages, "UInt", 34504, "UInt", 0, "Int")  ; IDS_MUI_LANG_DE_DE
        after := DllCall("GetMenuItemCount", "Ptr", popup, "Int")
        SendMessage(0x0117, popup, pos, , "ahk_id " . Np3Hwnd)
        again := DllCall("GetMenuItemCount", "Ptr", popup, "Int")
        ExpectTrue("language menu - English checked", english != -1 && (english & 8), "state " . english)
        ExpectTrue("language menu - German listed", german != -1, "missing")
        Expect("language menu - entries added on first and second open", (after - before) . "," . (again - after), "3,0")
        break
    }
    if !found
        Fail("language menu", "no Settings popup starting with IDM_SET_TABSASSPACES")
}

Np3Finish()
