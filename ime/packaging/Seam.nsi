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
Name "Seam Input Method"
Caption "Seam Input Method"
BrandingText "Seam 4.1 beta 4"
OutFile "Seam-Setup.exe"
InstallDir "$PROGRAMFILES\Seam Input Method"
VIProductVersion "4.1.0.4"
VIAddVersionKey /LANG=1033 "ProductName" "Seam Input Method"
VIAddVersionKey /LANG=1033 "ProductVersion" "4.1.0 beta 4"
VIAddVersionKey /LANG=1033 "FileDescription" "Seam English and Pinyin keyboard setup"
VIAddVersionKey /LANG=1033 "FileVersion" "4.1.0.4"
VIAddVersionKey /LANG=1033 "CompanyName" "Seam"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Seam and its contributors"

!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\SeamInputMethod"
!define MUI_ICON "seam.ico"
!define MUI_UNICON "seam.ico"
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

LangString Title ${LANG_ENGLISH} "Install the Seam keyboard"
LangString Title ${LANG_SIMPCHINESE} "安装 Seam 输入法"
LangString Intro ${LANG_ENGLISH} "Type English and Pinyin together. Seam corrects text in place and keeps your current default keyboard.$\r$\n$\r$\nSeam uses nearby text in ordinary text fields automatically. Processing stays on this PC. It skips passwords and private fields.$\r$\n$\r$\nAdd Chinese (Simplified, China) with Basic typing in Settings if needed."
LangString Intro ${LANG_SIMPCHINESE} "在同一个输入框里输入英文和拼音，Seam 会直接转换和更正文字。安装时保留原来的默认键盘。$\r$\n$\r$\nSeam 自动参考普通输入框内的前文，跳过密码和隐私字段。所有处理都在本机完成。$\r$\n$\r$\n如有需要，请在语言设置中添加“中文（简体，中国）”并安装“基本键入”。"
LangString InstallNow ${LANG_ENGLISH} "&Install"
LangString InstallNow ${LANG_SIMPCHINESE} "安装(&I)"
LangString ReadyTitle ${LANG_ENGLISH} "Choose Seam with Windows + Space"
LangString ReadyTitle ${LANG_SIMPCHINESE} "按 Windows + 空格选择 Seam"
LangString Ready ${LANG_ENGLISH} "Reopen your editor or browser. Select Seam · English + 拼音 with Windows + Space.$\r$\n$\r$\nType nihao woaini to see 你好 我爱你. Tap Shift to confirm. Tap Ctrl to edit and Space to pick a word. Enter can send a message immediately.$\r$\n$\r$\nMissing from the list? Add Seam under Chinese (Simplified, China) → Language options → Keyboards."
LangString Ready ${LANG_SIMPCHINESE} "重新打开编辑器或浏览器。按 Windows + 空格，选择 Seam · English + 拼音。$\r$\n$\r$\n输入 nihao woaini 可以看到“你好 我爱你”。轻按 Shift 确认。轻按 Ctrl 改字，按空格选中。聊天时按一次回车就可能发送消息。$\r$\n$\r$\n若没有看到 Seam，请在“中文（简体，中国）→ 语言选项 → 键盘”中添加。"
LangString Remove ${LANG_ENGLISH} "Select another keyboard with Windows + Space and close your writing apps.$\r$\n$\r$\nUninstalling also clears Seam preferences and saved words for the account running this uninstaller."
LangString Remove ${LANG_SIMPCHINESE} "卸载前请按 Windows + 空格切换到其他键盘，再关闭正在输入的应用。$\r$\n$\r$\n卸载时会清除运行卸载程序的账号所保存的 Seam 设置和词条。"
LangString Removed ${LANG_ENGLISH} "Seam has been removed from the list of input methods. Restart Windows to release any files still in use."
LangString Removed ${LANG_SIMPCHINESE} "已从输入法列表中移除 Seam。如果有文件仍在使用，请重启 Windows。"
LangString VersionError ${LANG_ENGLISH} "This keyboard requires Windows 10 version 1607 or later, or Windows 11."
LangString VersionError ${LANG_SIMPCHINESE} "请使用 Windows 10 版本 1607 或更高版本，或 Windows 11。"
LangString Exists ${LANG_ENGLISH} "Seam is already installed or files are still in use. Switch keyboards, uninstall Seam Input Method in Settings → Apps, then restart Windows before installing this version."
LangString Exists ${LANG_SIMPCHINESE} "已安装 Seam，或文件仍在使用。请先切换键盘，在“设置 → 应用”中卸载 Seam Input Method，然后重启 Windows 再安装。"
LangString Failed ${LANG_ENGLISH} "Windows could not install the Seam input method. Check the Chinese language features and administrator permissions before trying again."
LangString Failed ${LANG_SIMPCHINESE} "Windows 未能安装 Seam 输入法。请检查中文语言功能和管理员权限后再试。"
LangString CannotRemove ${LANG_ENGLISH} "Windows could not unregister Seam. Switch to another keyboard, close typing apps and retry after restarting Windows."
LangString CannotRemove ${LANG_SIMPCHINESE} "无法注销 Seam 输入法。请切换到其他键盘，关闭正在输入的应用并重启 Windows 后再试。"

Var Machine
Var NativeDll
Var NativeReg
Var OtherReg

!macro FixedPaths
  SetShellVarContext all
  ${GetNativeMachineArchitecture} $Machine
  ${If} $Machine == 332
    SetRegView 32
    StrCpy $INSTDIR "$PROGRAMFILES\Seam Input Method"
    StrCpy $NativeReg "$SYSDIR\regsvr32.exe"
    StrCpy $NativeDll "$INSTDIR\Seam32.dll"
    StrCpy $OtherReg ""
  ${ElseIf} $Machine == 34404
  ${OrIf} $Machine == 43620
    SetRegView 64
    StrCpy $INSTDIR "$PROGRAMFILES64\Seam Input Method"
    StrCpy $NativeReg "$WINDIR\Sysnative\regsvr32.exe"
    StrCpy $NativeDll "$INSTDIR\Seam.dll"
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
  IfFileExists "$INSTDIR\Seam.dll" existing
  IfFileExists "$INSTDIR\Seam32.dll" existing
  IfFileExists "$INSTDIR\Seam.dat" existing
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
    Delete /REBOOTOK "$INSTDIR\Seam.dll"
  ${EndIf}
  Delete /REBOOTOK "$INSTDIR\Seam32.dll"
  Delete /REBOOTOK "$INSTDIR\Seam.dat"
  Delete /REBOOTOK "$INSTDIR\Read me.txt"
  Delete /REBOOTOK "$INSTDIR\Notices.txt"
  Delete /REBOOTOK "$INSTDIR\model.json"
  Delete /REBOOTOK "$INSTDIR\Uninstall.exe"
  RMDir /REBOOTOK "$INSTDIR"
!macroend

Section "Seam Input Method"
  ClearErrors
  SetOutPath "$INSTDIR"
  IfErrors fail
  SetOverwrite on
  ${If} $Machine == 43620
    File "arm64\Seam.dll"
  ${ElseIf} $Machine == 34404
    File "x64\Seam.dll"
  ${EndIf}
  File "x86\Seam32.dll"
  File "Seam.dat"
  File "model.json"
  File "Notices.txt"
  File "Read me.txt"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  IfErrors fail

  ; Register the 32-bit view before the native view. Microsoft Text Services
  ; can keep architecture-specific category and language registrations.
  ${If} $OtherReg != ""
    StrCpy $0 99
    ExecWait '"$OtherReg" /s "$INSTDIR\Seam32.dll"' $0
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
  WriteRegStr HKLM "${UNKEY}" "DisplayName" "Seam Input Method"
  WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "4.1.0 beta 4"
  WriteRegStr HKLM "${UNKEY}" "Publisher" "Seam"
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
      ExecWait '"$OtherReg" /u /s "$INSTDIR\Seam32.dll"' $0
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
    ExecWait '"$OtherReg" /u /s "$INSTDIR\Seam32.dll"' $0
    IfErrors fail
    IntCmp $0 0 +2
    Goto fail
  ${EndIf}
  StrCpy $0 99
  ExecWait '"$NativeReg" /u /s "$NativeDll"' $0
  IfErrors fail
  IntCmp $0 0 +2
  Goto fail
  DeleteRegValue HKCU "Software\Seam\InputMethod" "UseNearbyText"
  DeleteRegValue HKCU "Software\Seam\InputMethod" "ShowSpelling"
  DeleteRegValue HKCU "Software\Seam\InputMethod" "KeepSpaces"
  DeleteRegKey HKCU "Software\Seam\InputMethod\Names"
  DeleteRegKey /ifempty HKCU "Software\Seam\InputMethod"
  DeleteRegKey /ifempty HKCU "Software\Seam"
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
