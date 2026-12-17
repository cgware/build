@echo off
setlocal
pwsh.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0test-windows.ps1" %*
exit /b %errorlevel%
