; Edition:
;;  24/12/2026 by Tsukini
;
; File Name:
;;  xnote.nsi
;
; File Description:
;;  Windows installer of xnote (NSIS): the files of the portable zip, Start menu, Add or remove programs, uninstaller.
;;  The uninstaller removes the files it installed, never a base: nothing is deleted recursively. A folder that holds
;;  something else is refused (exit 2), an update goes back to the folder of the installed copy
;;  makensis -DVERSION=x.y.z -DSOURCE=<unzipped folder> -DFILES=<removal list> -DOUTFILE=<setup.exe> packaging/windows/xnote.nsi

Unicode true
SetCompressor /SOLID lzma

!ifndef VERSION
    !define VERSION "0.0.0"
!endif
!ifndef SOURCE
    !error "SOURCE (folder of the unzipped release: xnote.exe and its files) is required"
!endif
!ifndef FILES
    !error "FILES (NSIS lines removing each installed file) is required"
!endif
!ifndef OUTFILE
    !define OUTFILE "xnote-windows-x64-setup.exe"
!endif
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\xnote"

!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"

Name "xnote ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\xnote"
RequestExecutionLevel admin
BrandingText "xnote ${VERSION}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "xnote"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "xnote installer"
VIAddVersionKey "CompanyName" "TsukiNi22"
VIAddVersionKey "LegalCopyright" "MIT"

!define MUI_ICON "${__FILEDIR__}\xnote.ico"
!define MUI_UNICON "${__FILEDIR__}\xnote.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\xnote.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Start xnote"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${SOURCE}\LICENSE"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "French"

; A running xnote is never killed (a base may be open): the user closes it; a silent run stops with an error
!macro DEFINE_REQUIRE_CLOSED PREFIX
    Function ${PREFIX}RequireClosed
        retry:
        IfFileExists "$INSTDIR\xnote.exe" 0 closed
        ClearErrors
        FileOpen $0 "$INSTDIR\xnote.exe" a
        IfErrors 0 opened
        MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "Close xnote, then retry." /SD IDCANCEL IDRETRY retry
        SetErrorLevel 2
        Abort "xnote is running"
        opened:
        FileClose $0
        closed:
    FunctionEnd
!macroend
!insertmacro DEFINE_REQUIRE_CLOSED ""
!insertmacro DEFINE_REQUIRE_CLOSED "un."

Function .onInit
    ${IfNot} ${RunningX64}
        MessageBox MB_ICONSTOP "xnote needs a 64 bits Windows." /SD IDOK
        Abort
    ${EndIf}
    SetRegView 64
    SetShellVarContext all

    ; An update goes where the program is (InstallDirRegKey would read the 32 bits view); /D= still wins
    ${If} $INSTDIR == "$PROGRAMFILES64\xnote"
        ReadRegStr $0 HKLM "Software\xnote" "InstallDir"
        ${If} $0 != ""
            StrCpy $INSTDIR $0
        ${EndIf}
    ${EndIf}
FunctionEnd

Function un.onInit
    SetRegView 64
    SetShellVarContext all
FunctionEnd

Section "xnote"
    ; A folder of its own or an update: never mixed with files of something else
    ${DirState} "$INSTDIR" $0
    ${If} $0 == 1
    ${AndIfNot} ${FileExists} "$INSTDIR\xnote.exe"
        MessageBox MB_ICONSTOP "$INSTDIR is not empty: choose a folder of its own for xnote." /SD IDOK
        SetErrorLevel 2
        Abort
    ${EndIf}

    Call RequireClosed
    SetOutPath "$INSTDIR"
    File /r "${SOURCE}\*"
    WriteUninstaller "$INSTDIR\uninstall.exe"

    ; Start menu
    CreateDirectory "$SMPROGRAMS\xnote"
    CreateShortcut "$SMPROGRAMS\xnote\xnote.lnk" "$INSTDIR\xnote.exe"
    CreateShortcut "$SMPROGRAMS\xnote\Uninstall xnote.lnk" "$INSTDIR\uninstall.exe"

    ; Add or remove programs
    WriteRegStr HKLM "Software\xnote" "InstallDir" "$INSTDIR"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayName" "xnote"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "Publisher" "TsukiNi22"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "URLInfoAbout" "https://github.com/TsukiNi22/xnote"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\xnote.exe"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
    Call un.RequireClosed
    !include "${FILES}"
    Delete "$INSTDIR\uninstall.exe"
    RMDir "$INSTDIR" ; only when empty: a bases folder of the user stays
    Delete "$SMPROGRAMS\xnote\xnote.lnk"
    Delete "$SMPROGRAMS\xnote\Uninstall xnote.lnk"
    RMDir "$SMPROGRAMS\xnote"
    DeleteRegKey HKLM "${UNINSTALL_KEY}"
    DeleteRegKey HKLM "Software\xnote"
    ; the bases, settings and tools stay in %LOCALAPPDATA%\xnote and %APPDATA%\xnote
SectionEnd
