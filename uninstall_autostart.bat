@echo off
del "%APPDATA%\Microsoft\Windows\Start Menu\Programs\Startup\start_max.vbs" >nul 2>nul
schtasks /Delete /F /TN "Max Watchdog" >nul 2>nul
schtasks /Delete /F /TN "Max Nightly Check" >nul 2>nul
echo Autostart removed. Max will no longer start at boot.
pause
