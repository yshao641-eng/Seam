; Universal installer. The 32-bit NSIS host selects native DLLs and invokes
; the matching Windows registration tools for each supported application view.
Target x86-unicode
Unicode true
RequestExecutionLevel admin
ManifestDPIAware true
ManifestSupportedOS Win10
SetCompressor /SOLID lzma
SetCompressorDictSize 16
CRCCheck force
Name "Duet Input Method"
Caption "Duet Input Method"
BrandingText "Duet 4.0 beta"
OutFile "Duet-IME-Setup.exe"
InstallDir "$PROGRAMFILES\Duet Input Method"
VIProductVersion "4.0.0.0"
VIAddVersionKey /LANG=1033 "ProductName" "Duet Input Method"
VIAddVersionKey /LANG=1033 "ProductVersion" "4.0.0 beta"
VIAddVersionKey /LANG=1033 "FileDescription" "Duet English and Pinyin keyboard setup"
VIAddVersionKey /LANG=1033 "FileVersion" "4.0.0.0"
VIAddVersionKey /LANG=1033 "CompanyName" "Duet"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Duet and its contributors"

!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\DuetInputMethod"
!define MUI_ICON "duet.ico"
!define MUI_UNICON "duet.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "setup-panel.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "setup-panel.bmp"
!define MUI_WELCOMEPAGE_TITLE "$(Title)"
!define MUI_WELCOMEPAGE_TEXT "$(Intro)"
!define MUI_WELCOMEPAGE_BUTTON "$(InstallNow)"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "$(ReadyTitle)"
!define MUI_FINISHPAGE_TEXT "$(Ready)"
!define MUI_FINISHPAGE_NOREBOOTSUPPORT
!insertmacro MUI_PAGE_FINISH
!define MUI_UNCONFIRMPAGE_TEXT_TOP "$(Remove)"
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!define MUI_FINISHPAGE_NOREBOOTSUPPORT
!define MUI_FINISHPAGE_TEXT "$(Removed)"
!insertmacro MUI_UNPAGE_FINISH
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "SimpChinese"

LangString Title ${LANG_ENGLISH} "Install the Duet keyboard"
LangString Title ${LANG_SIMPCHINESE} "安装 Duet 输入法"
LangString Intro ${LANG_ENGLISH} "Type English and Pinyin together. Duet corrects text in place and keeps your current default keyboard.$\r$\n$\r$\nContext is on. Duet can use earlier paragraphs in the same field. Processing stays on this PC. Press Ctrl + Shift + F12 while typing to switch it off.$\r$\n$\r$\nAdd Chinese (Simplified, China) with Basic typing in Settings if needed."
LangString Intro ${LANG_SIMPCHINESE} "在同一个输入框里输入英文和拼音，Duet 会直接转换和更正文字。安装时保留原来的默认键盘。$\r$\n$\r$\n上下文默认开启，可参考当前输入框中先前的段落。所有处理都在本机完成。打字时按 Ctrl + Shift + F12 即可关闭。$\r$\n$\r$\n如有需要，请在语言设置中添加“中文（简体，中国）”并安装“基本键入”。"
LangString InstallNow ${LANG_ENGLISH} "&Install"
LangString InstallNow ${LANG_SIMPCHINESE} "安装(&I)"
LangString ReadyTitle ${LANG_ENGLISH} "Choose Duet with Windows + Space"
LangString ReadyTitle ${LANG_SIMPCHINESE} "按 Windows + 空格选择 Duet"
LangString Ready ${LANG_ENGLISH} "Reopen your writing app. Select Duet · English + 拼音 with Windows + Space.$\r$\n$\r$\nType nihao and pause. It changes to 你好 automatically. Esc restores the spelling. F2 opens alternatives. Enter can send your message right away.$\r$\n$\r$\nMissing from the list? Add Duet under Chinese (Simplified, China) → Language options → Keyboards."
LangString Ready ${LANG_SIMPCHINESE} "重新打开记事本。按 Windows + 空格，选择 Duet · English + 拼音。$\r$\n$\r$\n试着输入 nihao，稍作停顿就会自动显示“你好”。按 Esc 还原拼写，按 F2 查看其他写法。聊天时按一次回车就可能发送消息。$\r$\n$\r$\n若没有看到 Duet，请在“中文（简体，中国）→ 语言选项 → 键盘”中添加。"
LangString Remove ${LANG_ENGLISH} "Press Windows + Space to select another keyboard and close your writing apps before removing Duet."
LangString Remove ${LANG_SIMPCHINESE} "卸载前请按 Windows + 空格切换到其他键盘，然后关闭正在输入的应用。"
LangString Removed ${LANG_ENGLISH} "Duet has been removed from the list of input methods. Restart Windows to release any files still in use."
LangString Removed ${LANG_SIMPCHINESE} "已从输入法列表中移除 Duet。如果有文件仍在使用，请重启 Windows。"
LangString VersionError ${LANG_ENGLISH} "This keyboard requires Windows 10 version 1607 or later, or Windows 11."
LangString VersionError ${LANG_SIMPCHINESE} "请使用 Windows 10 版本 1607 或更高版本，或 Windows 11。"
LangString Exists ${LANG_ENGLISH} "Duet is already installed or files are still in use. Switch keyboards, uninstall Duet Input Method in Settings → Apps, then restart Windows before installing this version."
LangString Exists ${LANG_SIMPCHINESE} "已安装 Duet，或文件仍在使用。请先切换键盘，在“设置 → 应用”中卸载 Duet Input Method，然后重启 Windows 再安装。"
LangString Failed ${LANG_ENGLISH} "Windows could not install the Duet input method. Check the Chinese language features and administrator permissions before trying again."
LangString Failed ${LANG_SIMPCHINESE} "Windows 未能安装 Duet 输入法。请检查中文语言功能和管理员权限后再试。"
LangString CannotRemove ${LANG_ENGLISH} "Windows could not unregister Duet. Switch to another keyboard, close typing apps and retry after restarting Windows."
LangString CannotRemove ${LANG_SIMPCHINESE} "无法注销 Duet 输入法。请切换到其他键盘，关闭正在输入的应用并重启 Windows 后再试。"

Var Machine
Var NativeDll
Var NativeReg
Var OtherReg

!macro FixedPaths
  SetShellVarContext all
  ${GetNativeMachineArchitecture} $Machine
  ${If} $Machine == 332
    SetRegView 32
    StrCpy $INSTDIR "$PROGRAMFILES\Duet Input Method"
    StrCpy $NativeReg "$SYSDIR\regsvr32.exe"
    StrCpy $NativeDll "$INSTDIR\Duet32.dll"
    StrCpy $OtherReg ""
  ${ElseIf} $Machine == 34404
  ${OrIf} $Machine == 43620
    SetRegView 64
    StrCpy $INSTDIR "$PROGRAMFILES64\Duet Input Method"
    StrCpy $NativeReg "$WINDIR\Sysnative\regsvr32.exe"
    StrCpy $NativeDll "$INSTDIR\Duet.dll"
    StrCpy $OtherReg "$WINDIR\SysWOW64\regsvr32.exe"
  ${Else}
    MessageBox MB_OK|MB_ICONSTOP "$(VersionError)" /SD IDOK
    SetErrorLevel 3
    Abort
  ${EndIf}
!macroend

Function .onInit
  !insertmacro FixedPaths
  ReadRegStr $0 HKLM "Software\Microsoft\Windows NT\CurrentVersion" "CurrentBuildNumber"
  ${If} $0 < 14393
    MessageBox MB_OK|MB_ICONSTOP "$(VersionError)" /SD IDOK
    SetErrorLevel 3
    Abort
  ${EndIf}
  ReadRegStr $0 HKLM "${UNKEY}" "DisplayName"
  StrCmp $0 "" +2
  Goto existing
  IfFileExists "$INSTDIR\Duet.dll" existing
  IfFileExists "$INSTDIR\Duet32.dll" existing
  IfFileExists "$INSTDIR\Duet.dat" existing
  IfFileExists "$INSTDIR\Uninstall.exe" existing
  IfFileExists "$INSTDIR\Notices.txt" existing
  IfFileExists "$INSTDIR\Read me.txt" existing
  IfFileExists "$INSTDIR\model.json" existing
  Return
  existing:
    MessageBox MB_OK|MB_ICONEXCLAMATION "$(Exists)" /SD IDOK
    SetErrorLevel 2
    Abort
FunctionEnd

Function un.onInit
  !insertmacro FixedPaths
FunctionEnd

!macro RemoveFiles
  SetOutPath "$WINDIR"
  ${If} $OtherReg != ""
    Delete /REBOOTOK "$INSTDIR\Duet.dll"
  ${EndIf}
  Delete /REBOOTOK "$INSTDIR\Duet32.dll"
  Delete /REBOOTOK "$INSTDIR\Duet.dat"
  Delete /REBOOTOK "$INSTDIR\Read me.txt"
  Delete /REBOOTOK "$INSTDIR\Notices.txt"
  Delete /REBOOTOK "$INSTDIR\model.json"
  Delete /REBOOTOK "$INSTDIR\Uninstall.exe"
  RMDir /REBOOTOK "$INSTDIR"
!macroend

Section "Duet Input Method"
  ClearErrors
  SetOutPath "$INSTDIR"
  IfErrors fail
  SetOverwrite on
  ${If} $Machine == 43620
    File "arm64\Duet.dll"
  ${ElseIf} $Machine == 34404
    File "x64\Duet.dll"
  ${EndIf}
  File "x86\Duet32.dll"
  File "Duet.dat"
  File "model.json"
  File "Notices.txt"
  File "Read me.txt"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  IfErrors fail

  ; Register the 32-bit view before the native view. Microsoft Text Services
  ; can keep architecture-specific category and language registrations.
  ${If} $OtherReg != ""
    StrCpy $0 99
    ExecWait '"$OtherReg" /s "$INSTDIR\Duet32.dll"' $0
    IfErrors fail
    IntCmp $0 0 +2
    Goto fail
  ${EndIf}
  StrCpy $0 99
  ExecWait '"$NativeReg" /s "$NativeDll"' $0
  IfErrors rollback32
  IntCmp $0 0 +2
  Goto rollback32
  ClearErrors
  WriteRegStr HKLM "${UNKEY}" "DisplayName" "Duet Input Method"
  WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "4.0.0 beta"
  WriteRegStr HKLM "${UNKEY}" "Publisher" "Duet"
  WriteRegStr HKLM "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "DisplayIcon" "$NativeDll,0"
  WriteRegStr HKLM "${UNKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${UNKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKLM "${UNKEY}" "EstimatedSize" 48900
  WriteRegDWORD HKLM "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNKEY}" "NoRepair" 1
  IfErrors rollback
  SetErrorLevel 0
  Goto done
  rollback:
    DeleteRegKey HKLM "${UNKEY}"
    ExecWait '"$NativeReg" /u /s "$NativeDll"' $0
  rollback32:
    ${If} $OtherReg != ""
      ExecWait '"$OtherReg" /u /s "$INSTDIR\Duet32.dll"' $0
    ${EndIf}
  fail:
    !insertmacro RemoveFiles
    MessageBox MB_OK|MB_ICONSTOP "$(Failed)" /SD IDOK
    SetErrorLevel 4
    Abort
  done:
SectionEnd

Section "Uninstall"
  ClearErrors
  ${If} $OtherReg != ""
    StrCpy $0 99
    ExecWait '"$OtherReg" /u /s "$INSTDIR\Duet32.dll"' $0
    IfErrors fail
    IntCmp $0 0 +2
    Goto fail
  ${EndIf}
  StrCpy $0 99
  ExecWait '"$NativeReg" /u /s "$NativeDll"' $0
  IfErrors fail
  IntCmp $0 0 +2
  Goto fail
  DeleteRegValue HKCU "Software\Duet\InputMethod" "UseNearbyText"
  DeleteRegKey /ifempty HKCU "Software\Duet\InputMethod"
  DeleteRegKey /ifempty HKCU "Software\Duet"
  DeleteRegKey HKLM "${UNKEY}"
  !insertmacro RemoveFiles
  SetErrorLevel 0
  Goto done
  fail:
    MessageBox MB_OK|MB_ICONSTOP "$(CannotRemove)" /SD IDOK
    SetErrorLevel 5
    Abort
  done:
SectionEnd
