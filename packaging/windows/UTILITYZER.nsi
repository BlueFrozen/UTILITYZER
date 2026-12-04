; UTILITYZER by AudioColor - Windows installer (NSIS 3)
;
; By default it installs the VST3 plug-in for the current user only: no administrator rights and
; no UAC prompt. Default folder: %LOCALAPPDATA%\Programs\Common\VST3, the per-user VST3 location
; of the VST3 specification. Nothing else on the system is touched: one plug-in bundle, one folder
; with the uninstaller and the documents, and an "Apps & features" entry for this user.
;
; FL Studio and Renoise only look in C:\Program Files\Common Files\VST3. Choosing that folder is
; possible too: the installer then restarts itself with administrator rights (Windows asks first).
;
; Build (from the repository root):
;   makensis -DVERSION=1.0.0 -DVST3_SRC=<folder holding UTILITYZER.vst3> -DDOCS_DIR=<folder with
;            README.txt LICENSE.txt THIRD-PARTY-NOTICES.txt "Getting started.txt"> -DOUTFILE=<setup.exe>
;            packaging/windows/UTILITYZER.nsi
; Optional code signing of the installer and the uninstaller (both are signed while building):
;   -DSIGN_COMMAND="<signing command, %1 = the file to sign>"

Target amd64-unicode          ; a 64-bit installer for a 64-bit plug-in
ManifestDPIAware true
ManifestSupportedOS all
RequestExecutionLevel user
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
!define APPDIR      "$LOCALAPPDATA\AudioColor\UTILITYZER"
!define UNINSTALLER "Uninstall UTILITYZER.exe"
!define ARP_KEY     "Software\Microsoft\Windows\CurrentVersion\Uninstall\AudioColor UTILITYZER"
!define SETTINGS    "Software\AudioColor\UTILITYZER"

!ifdef SIGN_COMMAND
  !finalize '${SIGN_COMMAND}'
  !uninstfinalize '${SIGN_COMMAND}'
!endif

Name "${PRODUCT} ${VERSION}"
Caption "${PRODUCT} ${VERSION} Setup"
OutFile "${OUTFILE}"
BrandingText "${COMPANY} ${PRODUCT} ${VERSION}"
InstallDir "$LOCALAPPDATA\Programs\Common\VST3"
InstallDirRegKey HKCU "${SETTINGS}" "VST3Folder"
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

!define MUI_ICON   "UTILITYZER.ico"
!define MUI_UNICON "UTILITYZER.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP   "welcome.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "welcome.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "header.bmp"
!define MUI_HEADERIMAGE_RIGHT
!define MUI_ABORTWARNING

Var Elevated   ; 1 when this instance was restarted with administrator rights for a system folder

!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipWhenElevated
!define MUI_WELCOMEPAGE_TITLE "${PRODUCT} ${VERSION} by ${COMPANY}"
!define MUI_WELCOMEPAGE_TEXT "This installs ${PRODUCT}, a master-bus analyzer and utility (VST3 plug-in).$\r$\n$\r$\nBy default it installs for your user account only: no administrator rights are needed and nothing outside your user folder changes.$\r$\n$\r$\nClick Next to continue."
!insertmacro MUI_PAGE_WELCOME
!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipWhenElevated
!insertmacro MUI_PAGE_LICENSE "${DOCS_DIR}\LICENSE.txt"
!define MUI_DIRECTORYPAGE_TEXT_TOP "The default is your personal VST3 folder (no administrator rights). REAPER and Bitwig Studio look there; in Ableton Live set it as the VST3 custom folder.$\r$\n$\r$\nFL Studio and Renoise only look in C:\Program Files\Common Files\VST3 - choose that folder for them; Windows will then ask for administrator rights."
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

Function .onInit
  StrCpy $Elevated 0
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/ELEVATED" $R1
  ${IfNot} ${Errors}
    StrCpy $Elevated 1
  ${EndIf}
FunctionEnd

Function SkipWhenElevated
  ; restarted as administrator: welcome and licence were already shown
  ${If} $Elevated == 1
    Abort
  ${EndIf}
FunctionEnd

; The chosen folder must be writable. A folder in your user profile always is; for a system folder
; (C:\Program Files\...) the installer restarts itself with administrator rights, if you agree.
Function CheckFolderWritable
  ClearErrors
  CreateDirectory "$INSTDIR"
  FileOpen $0 "$INSTDIR\utilityzer-write-test.tmp" w
  ${IfNot} ${Errors}
    FileClose $0
    Delete "$INSTDIR\utilityzer-write-test.tmp"
    Return
  ${EndIf}
  ${If} $Elevated == 1
    MessageBox MB_ICONSTOP|MB_OK "Windows doesn't allow writing to$\r$\n$INSTDIR$\r$\neven with administrator rights. Please choose another folder."
    Abort
  ${EndIf}
  MessageBox MB_ICONQUESTION|MB_YESNO "Installing into$\r$\n$INSTDIR$\r$\nneeds administrator rights.$\r$\n$\r$\nContinue as administrator? (Windows asks for permission.) Choose No to pick another folder." /SD IDNO IDNO stay
  ClearErrors
  ExecShell "runas" "$EXEPATH" '/ELEVATED /D=$INSTDIR'
  ${IfNot} ${Errors}
    Quit
  ${EndIf}
  stay:
  Abort
FunctionEnd

Section "UTILITYZER (VST3)" SecMain
  SectionIn RO

  ; a silent install (/S) skips the folder page and its check: check here, and stop cleanly
  ClearErrors
  CreateDirectory "$INSTDIR"
  FileOpen $0 "$INSTDIR\utilityzer-write-test.tmp" w
  ${If} ${Errors}
    DetailPrint "Can't write to $INSTDIR (it needs administrator rights): nothing was installed."
    SetErrorLevel 5
    Abort "Can't write to $INSTDIR"
  ${EndIf}
  FileClose $0
  Delete "$INSTDIR\utilityzer-write-test.tmp"

  ; an earlier installation in another folder: remove that copy, so the DAW finds only one
  ReadRegStr $1 HKCU "${SETTINGS}" "VST3Folder"
  ${If} $1 != ""
  ${AndIf} $1 != $INSTDIR
  ${AndIf} ${FileExists} "$1\${BINARY}"
    DetailPrint "Removing the earlier copy in $1"
    RMDir /r "$1\${BUNDLE}"
  ${EndIf}

  ; the plug-in bundle (replaces an earlier version of UTILITYZER in this folder)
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

  ; remember the folder, and list the plug-in in Apps & features (for this user)
  WriteRegStr HKCU "${SETTINGS}" "VST3Folder" "$INSTDIR"
  WriteRegStr HKCU "${SETTINGS}" "Version" "${VERSION}"
  WriteRegStr HKCU "${ARP_KEY}" "DisplayName" "${PRODUCT} (VST3)"
  WriteRegStr HKCU "${ARP_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${ARP_KEY}" "Publisher" "${COMPANY}"
  WriteRegStr HKCU "${ARP_KEY}" "DisplayIcon" "${APPDIR}\UTILITYZER.ico"
  WriteRegStr HKCU "${ARP_KEY}" "InstallLocation" "$INSTDIR\${BUNDLE}"
  WriteRegStr HKCU "${ARP_KEY}" "UninstallString" '"${APPDIR}\${UNINSTALLER}"'
  WriteRegStr HKCU "${ARP_KEY}" "QuietUninstallString" '"${APPDIR}\${UNINSTALLER}" /S'
  WriteRegDWORD HKCU "${ARP_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${ARP_KEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR\${BUNDLE}" "/S=0K" $2 $3 $4
  IntFmt $2 "0x%08X" $2
  WriteRegDWORD HKCU "${ARP_KEY}" "EstimatedSize" "$2"

  ; a pre-release build named AudioColor.vst3 is the same plug-in to a DAW: two copies confuse it
  ${If} ${FileExists} "$INSTDIR\AudioColor.vst3\Contents\x86_64-win\AudioColor.vst3"
    DetailPrint "Removing the pre-release AudioColor.vst3 from this folder"
    RMDir /r "$INSTDIR\AudioColor.vst3"
  ${EndIf}
  ${If} $INSTDIR != "$COMMONFILES64\VST3"
  ${AndIf} ${FileExists} "$COMMONFILES64\VST3\AudioColor.vst3\Contents\x86_64-win\AudioColor.vst3"
    MessageBox MB_ICONINFORMATION|MB_OK "A pre-release build of this plug-in (AudioColor.vst3) is in$\r$\n$COMMONFILES64\VST3$\r$\n$\r$\nYour DAW would see two copies of the same plug-in: delete that AudioColor.vst3 folder (it needs administrator rights). Your sessions keep working with ${PRODUCT}." /SD IDOK
  ${EndIf}
SectionEnd

Section "Uninstall"
  ; the folder comes from the command line when this uninstaller restarted itself as administrator
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/FOLDER=" $1
  ${If} ${Errors}
    ReadRegStr $1 HKCU "${SETTINGS}" "VST3Folder"
  ${EndIf}

  ${If} $1 != ""
  ${AndIf} ${FileExists} "$1\${BINARY}"
    ClearErrors
    FileOpen $0 "$1\utilityzer-write-test.tmp" w
    ${If} ${Errors}
      ; a system folder: removing the plug-in from it needs administrator rights
      ClearErrors
      ${GetOptions} $R0 "/ELEVATED" $R1
      ${If} ${Errors}
        MessageBox MB_ICONQUESTION|MB_YESNO "${PRODUCT} is in$\r$\n$1$\r$\nwhich needs administrator rights to change.$\r$\n$\r$\nContinue as administrator? (Windows asks for permission.)" /SD IDNO IDNO keep
        ClearErrors
        ExecShell "runas" "${APPDIR}\${UNINSTALLER}" '/ELEVATED "/FOLDER=$1"'
        ${IfNot} ${Errors}
          Quit
        ${EndIf}
      ${EndIf}
      keep:
      MessageBox MB_ICONEXCLAMATION|MB_OK "${PRODUCT} was not removed from$\r$\n$1$\r$\nDelete its UTILITYZER.vst3 folder as administrator, then run this uninstaller again." /SD IDOK
      Abort
    ${EndIf}
    FileClose $0
    Delete "$1\utilityzer-write-test.tmp"
    RMDir /r "$1\${BUNDLE}"
  ${EndIf}

  Delete "${APPDIR}\README.txt"
  Delete "${APPDIR}\LICENSE.txt"
  Delete "${APPDIR}\THIRD-PARTY-NOTICES.txt"
  Delete "${APPDIR}\Getting started.txt"
  Delete "${APPDIR}\UTILITYZER.ico"
  Delete "${APPDIR}\${UNINSTALLER}"
  RMDir "${APPDIR}"
  RMDir "$LOCALAPPDATA\AudioColor"   ; only if empty: your reference library and settings (in %APPDATA%) stay
  DeleteRegKey HKCU "${ARP_KEY}"
  DeleteRegKey HKCU "${SETTINGS}"
  DeleteRegKey /ifempty HKCU "Software\AudioColor"
SectionEnd
