; Administration tool ([Settings2] AdministrationTool.exe=): a name on PATH starts it from there; a name
; only in the program directory starts it from the program directory.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

EnvSet("PATH", RunDir . "\pathdir;" . EnvGet("PATH"))

WaitInfoBox(timeoutMs := 5000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
            if DlgItem(hwnd, 18083)
                return hwnd
        Sleep(50)
    }
    return 0
}
WaitFile(path, timeoutMs := 5000) {
    start := A_TickCount
    while (!FileExist(path) && A_TickCount - start < timeoutMs)
        Sleep(100)
    Sleep(200)
    return FileExist(path)
}
; Runs Help > Administration tool; the follow-up box offers the website, so it is always canceled.
RunAdminTool(check, marker, expectedScript) {
    Np3Cmd(43003) ; IDM_HELP_ADMINEXE
    if ExpectTrue(check . ": tool started", WaitFile(marker), "no marker " . marker)
        Expect(check . ": started script", Trim(FileRead(marker), " `r`n"), expectedScript)
    ib := WaitInfoBox()
    if ib {
        Info(check . ": follow-up box", DlgGetText(ib, 18083))
        DlgEnd(ib, IDCANCEL)
    }
}

Np3Start('"input.txt"')
RunAdminTool("name on PATH", RunDir . "\admin_onpath.txt", RunDir . "\pathdir\np3_admin_onpath.cmd")
Np3Close()

Np3Start('"input.txt"', "settings_appdir.ini")
RunAdminTool("name in the program directory", RunDir . "\admin_appdir.txt", RunDir . "\np3_admin_appdir.cmd")

Manual("fallback path", "SearchPath also searches the program directory, so the explicit program-directory fallback only runs for a missing tool: set a name that exists nowhere and check the 'No administration executable found' box appears (answer Cancel)")
Np3Finish()
