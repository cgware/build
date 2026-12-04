@echo off
setlocal
powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0test-windows.ps1" %*
exit /b %errorlevel%
