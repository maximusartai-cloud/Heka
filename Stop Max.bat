@echo off
taskkill /F /IM pythonw.exe >nul 2>nul
taskkill /F /FI "WINDOWTITLE eq Max" /IM python.exe >nul 2>nul
echo Max stopped.
pause
