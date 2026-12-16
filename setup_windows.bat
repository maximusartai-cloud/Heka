@echo off
setlocal
cd /d "%~dp0"
echo ============================================
echo   Max setup - one time, 10-20 minutes
echo ============================================
where python >nul 2>nul
if errorlevel 1 (
    echo Python was not found. Do Step 0 in README.md first, then run this again.
    pause
    exit /b 1
)
where ollama >nul 2>nul
if errorlevel 1 (
    echo Ollama was not found. Do Step 0 in README.md first, then run this again.
    pause
    exit /b 1
)
if not exist .venv (
    echo Creating a private Python environment for Max...
    python -m venv .venv
    if errorlevel 1 goto fail
)
echo Installing Max's Python packages...
".venv\Scripts\python.exe" -m pip install --upgrade pip
".venv\Scripts\pip.exe" install -r requirements.txt
if errorlevel 1 goto fail
echo Downloading Max's ears, wake word and voice...
".venv\Scripts\python.exe" download_models.py
if errorlevel 1 goto fail
echo Making sure the brain is available...
ollama pull llama3.2:1b
if errorlevel 1 goto fail
echo.
echo Setup complete!
echo   Test it:      double-click start_max.bat, then say "Hey Jarvis"
echo   Make it auto: double-click register_autostart.bat
pause
exit /b 0
:fail
echo.
echo Setup hit a problem. Read the message above, then see README.md - Troubleshooting.
pause
exit /b 1
