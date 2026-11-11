@echo off
setlocal
set "CYDSIZE_LAUNCH_EXE=%~dp0CyDSize.exe"
if not exist "%CYDSIZE_LAUNCH_EXE%" set "CYDSIZE_LAUNCH_EXE=%~dp0build\native\bin\Release\CyDSize.exe"
powershell.exe -NoLogo -NoProfile -Command "try { Start-Process -FilePath $env:CYDSIZE_LAUNCH_EXE -ArgumentList '--lang','fr' -Verb RunAs -ErrorAction Stop } catch { Write-Host $_.Exception.Message; exit 1 }"
exit /b %errorlevel%
