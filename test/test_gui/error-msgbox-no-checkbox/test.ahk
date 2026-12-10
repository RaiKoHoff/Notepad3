; An error message (saving a file another process holds without sharing) shows no "do not show again"
; check box; a suppressible message ("No match found") shows it, as a control.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

CheckBoxVisible(box) {
    chk := DlgItem(box, 18084) ; IDC_INFOBOXCHECK
    return chk && DllCall("IsWindowVisible", "Ptr", chk)
}
; Answers No where offered, cancels anything that is not an InfoBox (a Save As dialog), else OK.
Dismiss(box) => DlgEnd(box, !DlgItem(box, 18083) ? IDCANCEL : (DlgItem(box, IDNO) ? IDNO : IDOK))
BoxText(box) =>DlgItem(box, 18083) ? DlgGetText(box, 18083) : WinGetText("ahk_id " . box) ; IDC_INFOBOXTEXT

Np3Start('"locked.txt"')
lock := FileOpen(RunDir . "\locked.txt", "rw -rwd") ; no sharing: Notepad3's write or replace fails
Sci(2025, Sci(2006)) ; SCI_GOTOPOS end
SciRemote(2001, 1, HexBytes("78")) ; SCI_ADDTEXT "x": the document needs saving
Sleep(300)
Np3Cmd(40006) ; IDM_FILE_SAVE
box := WaitDlg("", 5)
if !box {
    Fail("save error box", "no message box after a failed save")
} else {
    text := BoxText(box)
    Info("save error box text", StrReplace(text, "`r`n", " | "))
    ExpectTrue("save error box: no check box", !CheckBoxVisible(box), "the check box is visible")
    ; An access-denied failure asks to relaunch elevated: answer No, never Yes.
    Dismiss(box)
    second := WaitDlg("", 2)
    if second {
        Info("second box text", StrReplace(BoxText(second), "`r`n", " | "))
        ExpectTrue("second box: no check box", !CheckBoxVisible(second), "the check box is visible")
        Dismiss(second)
    }
}
lock.Close()

; Control: "No match found" is suppressible and shows the check box.
Np3Cmd(40375) ; IDM_EDIT_FIND
dlg := WaitDlg("Find Text", 3)
for id in [18004, 18005, 18006, 18009, 18011, 18012, 18013, 18014, 18015]
    DlgSetCheck(dlg, id, false)
DlgSetText(dlg, 18002, "zzz_no_such_text")
PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
box := 0
start := A_TickCount
while (!box && A_TickCount - start < 3000) {
    for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
        if (hwnd != dlg)
            box := hwnd
    Sleep(50)
}
if !box {
    Fail("not-found box", "no message box for a search without match")
} else {
    ExpectTrue("not-found box: check box shown", CheckBoxVisible(box), "the check box is hidden")
    DlgEnd(box, IDOK)
}
DlgEnd(dlg, IDCANCEL)

Manual("box layout", "the error box without check box has no empty gap where the check box would be")
Np3Finish()
