@echo off
title Max Voice Doctor
cd /d "%~dp0"
where pythonw >nul 2>nul && set PYW=pythonw
python check_voice.py
if errorlevel 9009 (
  echo.
  echo Python is not installed or not on PATH. Run setup_windows.bat first.
  pause
)
