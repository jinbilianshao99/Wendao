Unicode true
Name "问道苍生"
OutFile "release/Wendao-0.10.0-Windows-x64-Setup.exe"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\Wendao"
SetCompressor zlib
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
Section
 SetOutPath "$INSTDIR"
 File /r "win\*"
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 CreateShortcut "$SMPROGRAMS\问道苍生.lnk" "$INSTDIR\Wendao.exe"
 CreateShortcut "$DESKTOP\问道苍生.lnk" "$INSTDIR\Wendao.exe"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Wendao" "DisplayName" "问道苍生 0.10.0"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Wendao" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd
Section "Uninstall"
 Delete "$SMPROGRAMS\问道苍生.lnk"
 Delete "$DESKTOP\问道苍生.lnk"
 DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Wendao"
 !include "remove.nsh"
 Delete "$INSTDIR\Uninstall.exe"
 RMDir "$INSTDIR"
SectionEnd
