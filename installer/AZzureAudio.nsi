Unicode true
; zlib : installeur un peu plus gros mais beaucoup plus rapide à décompresser
SetCompressor zlib
!include x64.nsh
Name "AZzureAudio"
OutFile "../dist/AZzureAudio-Setup-${ARCH}.exe"
InstallDir "$PROGRAMFILES64\AZzureAudio"
RequestExecutionLevel admin
Icon "../res/app.ico"
UninstallIcon "../res/app.ico"
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
!define UN "Software\Microsoft\Windows\CurrentVersion\Uninstall\AZzureAudio"
Function .onInit
  SetRegView 64
  SetShellVarContext all
  ReadRegDWORD $0 HKLM "Software\AZzureAudio" "menu"
  ${If} $0 == 1
    MessageBox MB_ICONEXCLAMATION "Désinstalle d'abord la version .msi (Paramètres > Applications)."
    Abort
  ${EndIf}
FunctionEnd
Section
  SetOutPath $INSTDIR
  File "/oname=AZzureAudio.exe" "../build/${ARCH}/AZzureAudio.exe"
  File "../build/${ARCH}/libmpv-2.dll"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  CreateShortcut "$SMPROGRAMS\AZzureAudio.lnk" "$INSTDIR\AZzureAudio.exe"
  CreateShortcut "$DESKTOP\AZzureAudio.lnk" "$INSTDIR\AZzureAudio.exe"
  !macro SHELL KIND
    WriteRegStr HKLM "Software\Classes\${KIND}\shell\AZzureAudio" "" "Exécuter avec AZzureAudio"
    WriteRegStr HKLM "Software\Classes\${KIND}\shell\AZzureAudio" "Icon" "$INSTDIR\AZzureAudio.exe"
    WriteRegStr HKLM "Software\Classes\${KIND}\shell\AZzureAudio\command" "" '"$INSTDIR\AZzureAudio.exe" "%1\."'
  !macroend
  !insertmacro SHELL Drive
  !insertmacro SHELL Directory
  WriteRegStr HKLM "Software\Classes\Applications\AZzureAudio.exe\shell\open\command" "" '"$INSTDIR\AZzureAudio.exe" "%1"'
  WriteRegStr HKLM "${UN}" "DisplayName" "AZzureAudio"
  WriteRegStr HKLM "${UN}" "DisplayVersion" "1.0.0"
  WriteRegStr HKLM "${UN}" "Publisher" "AZzure"
  WriteRegStr HKLM "${UN}" "DisplayIcon" "$INSTDIR\AZzureAudio.exe"
  WriteRegStr HKLM "${UN}" "UninstallString" '"$INSTDIR\uninstall.exe"'
SectionEnd
Function un.onInit
  SetRegView 64
  SetShellVarContext all
FunctionEnd
Section Uninstall
  Delete "$INSTDIR\AZzureAudio.exe"
  Delete "$INSTDIR\libmpv-2.dll"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\AZzureAudio.lnk"
  Delete "$DESKTOP\AZzureAudio.lnk"
  DeleteRegKey HKLM "Software\Classes\Drive\shell\AZzureAudio"
  DeleteRegKey HKLM "Software\Classes\Directory\shell\AZzureAudio"
  DeleteRegKey HKLM "Software\Classes\Applications\AZzureAudio.exe"
  DeleteRegKey HKLM "${UN}"
SectionEnd
