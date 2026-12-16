; ============================================================
;  Max - real Windows setup wizard (NSIS)
;  Build:  makensis max_setup.nsi   (from the max project root)
; ============================================================

Unicode true
!include "MUI2.nsh"

!define APPNAME "Max"
!define VERSION "1.0.0.0"

Name "${APPNAME} ${VERSION} - AI Setup Wizard"
OutFile "MaxSetup.exe"
InstallDir "$PROFILE\max"
InstallDirRegKey HKCU "Software\${APPNAME}" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma
BrandingText "${APPNAME} - your laptop's best friend"

!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\start_max.bat"
!define MUI_FINISHPAGE_RUN_TEXT "Wake Max up now (first conversation)"
!define MUI_WELCOMEPAGE_TITLE "Welcome to the Max Setup Wizard"
!define MUI_WELCOMEPAGE_TEXT "This wizard installs Max: a private AI best friend who lives on this laptop. He listens for 'Hey Max', talks out loud, sets reminders, cares for this machine, and keeps everything local.$\r$\n$\r$\nEverything is free and runs offline. No account. No keys. No cloud."
!define MUI_UNWELCOMEFINISHPAGE

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; ---------- helpers ----------

Function RefreshPath
  ReadRegStr $0 HKLM "SYSTEM\CurrentControlSet\Control\Session Manager\Environment" "Path"
  ReadRegStr $1 HKCU "Environment" "Path"
  System::Call 'Kernel32::SetEnvironmentVariable(t "PATH", t "$0;$1")'
FunctionEnd

; ---------- sections ----------

Section "Max core (required)" SEC_CORE
  SectionIn RO

  DetailPrint "Checking Python..."
  nsExec::ExecToLog 'powershell -NoProfile -Command "if (Get-Command python -ErrorAction SilentlyContinue) { exit 0 } else { exit 100 }"'
  Pop $0
  ${If} $0 == 100
    DetailPrint "Installing Python (a few minutes)..."
    nsExec::ExecToLog 'winget install -e --id Python.Python.3.11 --silent --accept-package-agreements --accept-source-agreements'
    Pop $0
    Call RefreshPath
  ${Else}
    DetailPrint "Python found."
  ${EndIf}

  DetailPrint "Checking Ollama..."
  nsExec::ExecToLog 'powershell -NoProfile -Command "if (Get-Command ollama -ErrorAction SilentlyContinue) { exit 0 } else { exit 100 }"'
  Pop $0
  ${If} $0 == 100
    DetailPrint "Installing Ollama - Max's brain engine (a few minutes)..."
    nsExec::ExecToLog 'winget install -e --id Ollama.Ollama --silent --accept-package-agreements --accept-source-agreements'
    Pop $0
    Call RefreshPath
  ${Else}
    DetailPrint "Ollama found."
  ${EndIf}

  SetOutPath "$INSTDIR"
  DetailPrint "Installing Max's files..."
  File /r /x .venv /x models /x __pycache__ /x logs /x data /x knowledge /x skills /x exports /x .git /x installer /x .gitignore /x voice_samples /x LICENSE /x MaxSetup.exe *.*
  CopyFiles /SILENT "$EXEPATH" "$INSTDIR\MaxSetup.exe"
  SetOutPath "$INSTDIR\models\piper"
  File "models/piper/max-medium.onnx"
  File "models/piper/max-medium.onnx.json"
  SetOutPath "$INSTDIR\voice_samples"
  File "voice_samples/max_voice_sample.wav"
  SetOutPath "$INSTDIR"

  WriteRegStr HKCU "Software\${APPNAME}" "InstallDir" $INSTDIR

  DetailPrint "Creating Max's private environment..."
  nsExec::ExecToLog 'cmd /c cd /d "$INSTDIR" && python -m venv .venv'
  Pop $0
  IntCmp $0 0 +3
    DetailPrint "ERROR: could not create Python environment (code $0)."
    Abort "Python environment creation failed. Is Python installed? Reboot and run setup again."

  DetailPrint "Installing Max's packages (several minutes)..."
  nsExec::ExecToLog 'cmd /c cd /d "$INSTDIR" && ".venv\Scripts\python.exe" -m pip install --upgrade pip --quiet && ".venv\Scripts\python.exe" -m pip install -r requirements.txt --quiet'
  Pop $0
  IntCmp $0 0 +3
    DetailPrint "ERROR: package installation failed (code $0)."
    Abort "Package installation failed. Check your internet connection and run setup again."

  DetailPrint "Downloading Max's ears, wake word and voice (biggest download)..."
  nsExec::ExecToLog 'cmd /c cd /d "$INSTDIR" && ".venv\Scripts\python.exe" download_models.py'
  Pop $0

  DetailPrint "Downloading Max's brain (Llama 3.2 3B, ~2GB)..."
  nsExec::ExecToLog 'cmd /c start "" /min ollama serve'
  Pop $0
  Sleep 3000
  nsExec::ExecToLog 'cmd /c ollama pull llama3.2:3b'
  Pop $0
  IntCmp $0 0 +3
    DetailPrint "WARNING: brain download returned code $0. Run 'ollama pull llama3.2:3b' later."
    Goto +2
  DetailPrint "Brain ready."

  DetailPrint "Max is installed."
  WriteUninstaller "Uninstall Max.exe"
SectionEnd

Section "Windows integration (autostart, watchdog, nightly check)" SEC_INTEG
  nsExec::ExecToLog 'cmd /c cd /d "$INSTDIR" && register_autostart.bat'
  Pop $0
SectionEnd

Section "Desktop shortcut" SEC_DESK
  SetOutPath "$INSTDIR"
  CreateShortcut "$DESKTOP\Max.lnk" "wscript.exe" '"$INSTDIR\start_max.vbs"' "$INSTDIR"
SectionEnd

Section "Start Menu shortcut" SEC_MENU
  SetOutPath "$INSTDIR"
  CreateDirectory "$SMPROGRAMS\${APPNAME}"
  CreateShortcut "$SMPROGRAMS\${APPNAME}\Max.lnk" "wscript.exe" '"$INSTDIR\start_max.vbs"' "$INSTDIR"
  CreateShortcut "$SMPROGRAMS\${APPNAME}\Uninstall Max.lnk" "$INSTDIR\Uninstall ${APPNAME}.exe" "" "$INSTDIR"
SectionEnd

; ---------- descriptions ----------

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_CORE} "Max himself: files, Python packages, ears, wake word, voice and brain. Required."
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_INTEG} "Starts Max silently at boot, restarts him if he crashes, nightly 9pm check-in."
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_DESK} "Desktop shortcut that wakes Max."
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_MENU} "Start Menu shortcuts for Max and his uninstaller."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

; ---------- uninstaller ----------

Section "Uninstall"
  nsExec::ExecToLog 'cmd /c taskkill /F /IM pythonw.exe'
  Pop $0
  nsExec::ExecToLog 'cmd /c schtasks /Delete /F /TN "Max Watchdog"'
  Pop $0
  nsExec::ExecToLog 'cmd /c schtasks /Delete /F /TN "Max Nightly Check"'
  Pop $0
  Delete "$APPDATA\Microsoft\Windows\Start Menu\Programs\Startup\start_max.vbs"
  Delete "$DESKTOP\Max.lnk"
  RMDir /r "$SMPROGRAMS\${APPNAME}"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKCU "Software\${APPNAME}"
  DetailPrint "Max has been removed. He will remember nothing."
SectionEnd
