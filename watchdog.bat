@echo off
tasklist /FI "IMAGENAME eq pythonw.exe" 2>nul | find /I "pythonw.exe" >nul
if errorlevel 1 wscript.exe "%~dp0start_max.vbs"
