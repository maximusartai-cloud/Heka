@echo off
title Max Repair Tool
cd /d "%~dp0"
python fix_max.py
if errorlevel 9009 (
  echo.
  echo Python is not installed or not on PATH. Run setup_windows.bat first.
  pause
)
