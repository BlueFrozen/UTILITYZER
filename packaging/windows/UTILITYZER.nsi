; UTILITYZER by AudioColor - Windows installer (NSIS 3)
;
; Installs the VST3 plug-in into C:\Program Files\Common Files\VST3: the VST3 folder of Windows,
; which every DAW scans. Writing there needs administrator rights, so Windows asks for permission
; once, when the installer starts (the same for every plug-in installed in that folder). Another
; folder can be chosen on the folder page.
;
; What it installs: the plug-in bundle, the uninstaller with the documents in
; C:\Program Files\AudioColor\UTILITYZER, and an "Installed apps" entry. Nothing else.
;
; Build (from the repository root):
;   makensis -DVERSION=1.0.0 -DVST3_SRC=<folder holding UTILITYZER.vst3> -DDOCS_DIR=<folder with
;            README.txt LICENSE.txt THIRD-PARTY-NOTICES.txt "Getting started.txt"> -DOUTFILE=<setup.exe>
;            packaging/windows/UTILITYZER.nsi
; Optional code signing of the installer and the uninstaller (both are signed while building):
;   -DSIGN_COMMAND="<signing command, %1 = the file to sign>"
; Silent install: UTILITYZER-<version>-Windows-Setup.exe /S [/D=<folder>]  (as administrator)

Target amd64-unicode          ; a 64-bit installer for a 64-bit plug-in
ManifestDPIAware true
ManifestSupportedOS all
RequestExecutionLevel admin
SetCompressor /SOLID lzma

!ifndef VERSION
  !error "Define VERSION, e.g. -DVERSION=1.0.0"
!endif
!ifndef VST3_SRC
  !error "Define VST3_SRC: the folder that contains UTILITYZER.vst3"
!endif
!ifndef DOCS_DIR
  !error "Define DOCS_DIR: the folder with the documents"
!endif
!ifndef OUTFILE
  !define OUTFILE "UTILITYZER-${VERSION}-Windows-Setup.exe"
!endif

!define PRODUCT     "UTILITYZER"
!define COMPANY     "AudioColor"
!define BUNDLE      "UTILITYZER.vst3"
!define BINARY      "UTILITYZER.vst3\Contents\x86_64-win\UTILITYZER.vst3"
!define APPDIR      "$PROGRAMFILES64\AudioColor\UTILITYZER"
!define UNINSTALLER "Uninstall UTILITYZER.exe"
!define ARP_KEY     "Software\Microsoft\Windows\CurrentVersion\Uninstall\AudioColor UTILITYZER"
!define SETTINGS    "Software\AudioColor\UTILITYZER"
; the 1.0.0 test builds installed for the current user only, here:
!define USER_APPDIR "$LOCALAPPDATA\AudioColor\UTILITYZER"
!define USER_VST3   "$LOCALAPPDATA\Programs\Common\VST3"

!ifdef SIGN_COMMAND
  !finalize '${SIGN_COMMAND}'
  !uninstfinalize '${SIGN_COMMAND}'
!endif

Name "${PRODUCT} ${VERSION}"
Caption "${PRODUCT} ${VERSION} Setup"
OutFile "${OUTFILE}"
BrandingText "${COMPANY} ${PRODUCT} ${VERSION}"
InstallDir "$COMMONFILES64\VST3"
InstallDirRegKey HKLM "${SETTINGS}" "VST3Folder"   ; an update goes where the last installation went
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "${VERSION}.0"
VIFileVersion "${VERSION}.0"
VIAddVersionKey /LANG=1033 "ProductName" "${PRODUCT}"
VIAddVersionKey /LANG=1033 "CompanyName" "${COMPANY}"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Copyright (c) 2026 ${COMPANY}. Free software under the GNU GPL v3."
VIAddVersionKey /LANG=1033 "FileDescription" "${PRODUCT} ${VERSION} Setup (VST3 plug-in)"
VIAddVersionKey /LANG=1033 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=1033 "OriginalFilename" "UTILITYZER-${VERSION}-Windows-Setup.exe"

!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "WinVer.nsh"

!define MUI_ICON   "UTILITYZER.ico"
!define MUI_UNICON "UTILITYZER.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP   "welcome.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "welcome.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "header.bmp"
!define MUI_HEADERIMAGE_RIGHT
!define MUI_ABORTWARNING

!define MUI_WELCOMEPAGE_TITLE "${PRODUCT} ${VERSION} by ${COMPANY}"
!define MUI_WELCOMEPAGE_TEXT "This installs ${PRODUCT}, a master-bus analyzer and utility (VST3 plug-in).$\r$\n$\r$\nIt goes into the VST3 folder of Windows (C:\Program Files\Common Files\VST3), where every DAW finds it.$\r$\n$\r$\nClick Next to continue."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${DOCS_DIR}\LICENSE.txt"
!define MUI_DIRECTORYPAGE_TEXT_TOP "${PRODUCT} is installed into the VST3 folder of Windows: FL Studio, Ableton Live, Cubase, Studio One, REAPER, Bitwig Studio and every other VST3 host look there.$\r$\n$\r$\nChoose another folder only if your DAW is set up to scan it."
!define MUI_DIRECTORYPAGE_TEXT_DESTINATION "VST3 folder"
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE CheckFolderWritable
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "${PRODUCT} is installed"
!define MUI_FINISHPAGE_TEXT "Rescan plug-ins in your DAW and look for ${PRODUCT} (by ${COMPANY}) among the VST3 effects.$\r$\n$\r$\nInstalled in:$\r$\n$INSTDIR\${BUNDLE}"
!define MUI_FINISHPAGE_SHOWREADME "${APPDIR}\Getting started.txt"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Open the Getting started guide"
!define MUI_FINISHPAGE_NOREBOOTSUPPORT
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; Windows normally starts the installer with administrator rights (it asks first). If it didn't
; (the permission prompt is switched off for a standard account), say so instead of failing later.
!macro RequireAdmin
  UserInfo::GetAccountType
  Pop $0
  ${If} $0 != "admin"
    MessageBox MB_ICONSTOP|MB_OK "Installing ${PRODUCT} into the VST3 folder of Windows needs administrator rights.$\r$\n$\r$\nRight-click the installer and choose 'Run as administrator', or ask the administrator of this PC." /SD IDOK
    SetErrorLevel 740 ; ERROR_ELEVATION_REQUIRED
    Quit
  ${EndIf}
!macroend

Function .onInit
  ; the plug-in uses functions Windows has since version 1607 of Windows 10 (August 2016): on anything
  ; older no DAW could load it
  ${IfNot} ${AtLeastWin10}
  ${OrIfNot} ${AtLeastBuild} 14393
    MessageBox MB_ICONSTOP|MB_OK "${PRODUCT} needs Windows 10 (version 1607 or newer) or Windows 11." /SD IDOK
    SetErrorLevel 1150 ; ERROR_OLD_WIN_VERSION
    Quit
  ${EndIf}
  !insertmacro RequireAdmin
FunctionEnd

Function un.onInit
  !insertmacro RequireAdmin
FunctionEnd

; The chosen folder must be writable (a read-only or network folder might not be).
Function CheckFolderWritable
  ClearErrors
  CreateDirectory "$INSTDIR"
  FileOpen $0 "$INSTDIR\utilityzer-write-test.tmp" w
  ${If} ${Errors}
    MessageBox MB_ICONSTOP|MB_OK "Windows doesn't allow writing to$\r$\n$INSTDIR$\r$\nPlease choose another folder."
    Abort
  ${EndIf}
  FileClose $0
  Delete "$INSTDIR\utilityzer-write-test.tmp"
FunctionEnd

; A DAW that has UTILITYZER loaded keeps its DLL open: Windows then refuses to replace it, and the
; bundle would end up half old, half new. Ask to close the DAW first (a silent install stops with 32).
Function WaitUntilNotInUse
  retry:
  ${If} ${FileExists} "$INSTDIR\${BINARY}"
    ClearErrors
    FileOpen $0 "$INSTDIR\${BINARY}" a
    ${If} ${Errors}
      MessageBox MB_ICONEXCLAMATION|MB_RETRYCANCEL "${PRODUCT} is in use: a DAW has it loaded.$\r$\n$\r$\nClose your DAW (or remove ${PRODUCT} from your project), then click Retry." /SD IDCANCEL IDRETRY retry
      DetailPrint "${PRODUCT} is in use by a DAW: nothing was changed."
      SetErrorLevel 32 ; ERROR_SHARING_VIOLATION
      Abort "${PRODUCT} is in use"
    ${EndIf}
    FileClose $0
  ${EndIf}
FunctionEnd

; The same before uninstalling ($1 = the folder): don't delete half of a plug-in a DAW has loaded.
Function un.WaitUntilNotInUse
  retry:
  ${If} ${FileExists} "$1\${BINARY}"
    ClearErrors
    FileOpen $0 "$1\${BINARY}" a
    ${If} ${Errors}
      MessageBox MB_ICONEXCLAMATION|MB_RETRYCANCEL "${PRODUCT} is in use: a DAW has it loaded.$\r$\n$\r$\nClose your DAW, then click Retry." /SD IDCANCEL IDRETRY retry
      DetailPrint "${PRODUCT} is in use by a DAW: nothing was removed."
      SetErrorLevel 32 ; ERROR_SHARING_VIOLATION
      Abort "${PRODUCT} is in use"
    ${EndIf}
    FileClose $0
  ${EndIf}
FunctionEnd

; A copy of this plug-in (any version, either name) in 'folder', removed so the DAW sees one copy.
!macro RemoveCopyIn folder
  ${If} "${folder}" != "$INSTDIR"
  ${AndIf} ${FileExists} "${folder}\${BINARY}"
    DetailPrint "Removing the earlier copy in ${folder}"
    RMDir /r "${folder}\${BUNDLE}"
  ${EndIf}
  ; the pre-release builds were called AudioColor.vst3: the same plug-in to a DAW
  ${If} ${FileExists} "${folder}\AudioColor.vst3\Contents\x86_64-win\AudioColor.vst3"
    DetailPrint "Removing the pre-release AudioColor.vst3 from ${folder}"
    RMDir /r "${folder}\AudioColor.vst3"
  ${EndIf}
!macroend

Section "UTILITYZER (VST3)" SecMain
  SectionIn RO

  ; a silent install (/S) skips the folder page and its check: check here, and stop cleanly
  ClearErrors
  CreateDirectory "$INSTDIR"
  FileOpen $0 "$INSTDIR\utilityzer-write-test.tmp" w
  ${If} ${Errors}
    DetailPrint "Can't write to $INSTDIR: nothing was installed."
    SetErrorLevel 5
    Abort "Can't write to $INSTDIR"
  ${EndIf}
  FileClose $0
  Delete "$INSTDIR\utilityzer-write-test.tmp"
  Call WaitUntilNotInUse

  ; earlier copies in other folders - an installation into another folder, the per-user folder of
  ; the 1.0.0 test builds - and the pre-release AudioColor.vst3 in any of them
  ReadRegStr $1 HKLM "${SETTINGS}" "VST3Folder"
  ${If} $1 != ""
    !insertmacro RemoveCopyIn "$1"
  ${EndIf}
  !insertmacro RemoveCopyIn "$INSTDIR"
  !insertmacro RemoveCopyIn "$COMMONFILES64\VST3"
  !insertmacro RemoveCopyIn "${USER_VST3}"
  ReadRegStr $2 HKCU "${SETTINGS}" "VST3Folder"
  ${If} $2 != ""
    !insertmacro RemoveCopyIn "$2"
  ${EndIf}
  ; ... and the per-user test build's uninstaller, documents and Installed-apps entry
  ${If} ${FileExists} "${USER_APPDIR}\${UNINSTALLER}"
    DetailPrint "Removing the per-user test installation's uninstaller"
    Delete "${USER_APPDIR}\README.txt"
    Delete "${USER_APPDIR}\LICENSE.txt"
    Delete "${USER_APPDIR}\THIRD-PARTY-NOTICES.txt"
    Delete "${USER_APPDIR}\Getting started.txt"
    Delete "${USER_APPDIR}\UTILITYZER.ico"
    Delete "${USER_APPDIR}\${UNINSTALLER}"
    RMDir "${USER_APPDIR}"
    RMDir "$LOCALAPPDATA\AudioColor"   ; only if empty
  ${EndIf}
  DeleteRegKey HKCU "${ARP_KEY}"
  DeleteRegKey HKCU "${SETTINGS}"
  DeleteRegKey /ifempty HKCU "Software\AudioColor"

  ; the plug-in bundle (after the clean-up above: a folder can have more than one spelling)
  RMDir /r "$INSTDIR\${BUNDLE}"
  SetOutPath "$INSTDIR"
  File /r "${VST3_SRC}\${BUNDLE}"

  ; documents and the uninstaller
  SetOutPath "${APPDIR}"
  File "${DOCS_DIR}\README.txt"
  File "${DOCS_DIR}\LICENSE.txt"
  File "${DOCS_DIR}\THIRD-PARTY-NOTICES.txt"
  File "${DOCS_DIR}\Getting started.txt"
  File "UTILITYZER.ico"
  WriteUninstaller "${APPDIR}\${UNINSTALLER}"

  ; remember the folder, and list the plug-in in Installed apps (for every user of this PC)
  WriteRegStr HKLM "${SETTINGS}" "VST3Folder" "$INSTDIR"
  WriteRegStr HKLM "${SETTINGS}" "Version" "${VERSION}"
  WriteRegStr HKLM "${ARP_KEY}" "DisplayName" "${PRODUCT} (VST3)"
  WriteRegStr HKLM "${ARP_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${ARP_KEY}" "Publisher" "${COMPANY}"
  WriteRegStr HKLM "${ARP_KEY}" "DisplayIcon" "${APPDIR}\UTILITYZER.ico"
  WriteRegStr HKLM "${ARP_KEY}" "InstallLocation" "$INSTDIR\${BUNDLE}"
  WriteRegStr HKLM "${ARP_KEY}" "UninstallString" '"${APPDIR}\${UNINSTALLER}"'
  WriteRegStr HKLM "${ARP_KEY}" "QuietUninstallString" '"${APPDIR}\${UNINSTALLER}" /S'
  WriteRegDWORD HKLM "${ARP_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${ARP_KEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR\${BUNDLE}" "/S=0K" $3 $4 $5
  IntFmt $3 "0x%08X" $3
  WriteRegDWORD HKLM "${ARP_KEY}" "EstimatedSize" "$3"
SectionEnd

Section "Uninstall"
  ReadRegStr $1 HKLM "${SETTINGS}" "VST3Folder"
  Call un.WaitUntilNotInUse
  ${If} $1 != ""
  ${AndIf} ${FileExists} "$1\${BINARY}"
    RMDir /r "$1\${BUNDLE}"
    ${If} ${FileExists} "$1\${BUNDLE}"
      MessageBox MB_ICONEXCLAMATION|MB_OK "$1\${BUNDLE} couldn't be removed completely (is a DAW using it?).$\r$\nClose your DAW and delete that folder." /SD IDOK
    ${EndIf}
  ${EndIf}

  Delete "${APPDIR}\README.txt"
  Delete "${APPDIR}\LICENSE.txt"
  Delete "${APPDIR}\THIRD-PARTY-NOTICES.txt"
  Delete "${APPDIR}\Getting started.txt"
  Delete "${APPDIR}\UTILITYZER.ico"
  Delete "${APPDIR}\${UNINSTALLER}"
  RMDir "${APPDIR}"
  RMDir "$PROGRAMFILES64\AudioColor"   ; only if empty
  DeleteRegKey HKLM "${ARP_KEY}"
  DeleteRegKey HKLM "${SETTINGS}"
  DeleteRegKey /ifempty HKLM "Software\AudioColor"
  ; your reference library and settings (%APPDATA%\AudioColor) stay
SectionEnd
