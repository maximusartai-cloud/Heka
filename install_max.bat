@echo off
setlocal
cd /d "%~dp0"
echo ==================================================
echo    THE MAX SYRINGE
echo    Turning this laptop into Max, start to finish.
echo ==================================================
echo.
where python >nul 2>nul
if errorlevel 1 (
    echo [1/7] Python is missing. Install it with:
    echo     winget install -e --id Python.Python.3.11
    echo Then run this file again.
    pause
    exit /b 1
)
echo [1/7] Python found.
where ollama >nul 2>nul
if errorlevel 1 (
    echo [2/7] Ollama is missing. Install it with:
    echo     winget install -e --id Ollama.Ollama
    echo Then run this file again.
    pause
    exit /b 1
)
echo [2/7] Ollama found.
if not exist .venv (
    echo [3/7] Creating Max's private environment...
    python -m venv .venv
    if errorlevel 1 goto fail
) else (
    echo [3/7] Environment already exists.
)
echo [4/7] Installing Max's organs...
".venv\Scripts\python.exe" -m pip install --upgrade pip
".venv\Scripts\pip.exe" install -r requirements.txt
if errorlevel 1 goto fail
echo [5/7] Growing Max's ears, wake word and voice...
".venv\Scripts\python.exe" download_models.py
if errorlevel 1 goto fail
echo [6/7] Growing Max's brain...
ollama pull llama3.2:3b
if errorlevel 1 goto fail
echo [7/7] Wiring him into the machine: autostart, watchdog, nightly care...
call register_autostart.bat
echo.
echo ==================================================
echo    Injection complete. This laptop is now Max.
echo ==================================================
set /p "ANS=Wake him up now? [Y/n] "
if /i "%ANS%"=="n" goto done
start "Max" cmd /c start_max.bat
:done
pause
exit /b 0
:fail
echo.
echo The injection hit a problem. Read the message above, then see README.md.
pause
exit /b 1
