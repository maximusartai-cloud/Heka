@echo off
title Max
cd /d "%~dp0"

where python >nul 2>nul
if errorlevel 1 (
  echo Python is missing. Install it with this command:
  echo     winget install -e --id Python.Python.3.11
  echo Then close this window and double-click Start Max.bat again.
  pause
  exit /b 1
)

where ollama >nul 2>nul
if errorlevel 1 (
  echo Ollama is missing. Install it with this command:
  echo     winget install -e --id Ollama.Ollama
  echo Then open the Ollama app once from the Start menu,
  echo close this window, and double-click Start Max.bat again.
  pause
  exit /b 1
)

if not exist .venv\Scripts\python.exe (
  echo First run: building Max's home... a few minutes, one time only.
  python -m venv .venv
  ".venv\Scripts\python.exe" -m pip install --upgrade pip
  ".venv\Scripts\pip.exe" install -r requirements.txt
  if errorlevel 1 goto fail
)

echo Checking his brain...
ollama pull llama3.2:1b
if errorlevel 1 goto fail

echo Checking his ears and voice...
".venv\Scripts\python.exe" download_models.py
if errorlevel 1 goto fail

echo Setting up silent autostart for next boot...
> "%~dp0start_max.vbs" echo Set WshShell = CreateObject("WScript.Shell")
>> "%~dp0start_max.vbs" echo WshShell.CurrentDirectory = "%~dp0"
>> "%~dp0start_max.vbs" echo WshShell.Run """%~dp0.venv\Scripts\pythonw.exe"" ""%~dp0main.py""", 0, False
copy /y "%~dp0start_max.vbs" "%APPDATA%\Microsoft\Windows\Start Menu\Programs\Startup\start_max.vbs" >nul

echo.
echo ======================================
echo   Max is waking up. Just say: Hey Max
echo   Keep this window open.
echo   To turn him off: Stop Max.bat
echo ======================================
".venv\Scripts\python.exe" main.py
pause
exit /b 0

:fail
echo Something failed to download. Check your internet, then double-click Start Max.bat again.
pause
exit /b 1
