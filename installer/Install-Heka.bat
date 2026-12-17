@echo off
title Heka Installer
echo.
echo   HEKA - one-click installer
echo   This window does all the work. You will not be asked to type,
echo   open anything else, or install developer tools.
echo.
if exist "%~dp0Heka-Setup.ps1" (
    powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Heka-Setup.ps1"
    goto :done
)
echo   This file is on its own, so it will fetch Heka from GitHub first...
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $z=Join-Path $env:TEMP 'heka_repo.zip'; Invoke-WebRequest -Uri 'https://codeload.github.com/maximusartai-cloud/Heka/zip/refs/heads/main' -OutFile $z; $d=Join-Path $env:TEMP 'heka_src'; if (Test-Path $d) { Remove-Item $d -Recurse -Force }; Expand-Archive $z -DestinationPath $d -Force; $s=(Get-ChildItem $d -Directory | Select-Object -First 1).FullName; & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $s 'installer\Heka-Setup.ps1')"
:done
echo.
pause
