@echo off
chcp 65001 >nul
cd /d "%~dp0"
set "PS=powershell.exe"
where pwsh.exe >nul 2>nul && set "PS=pwsh.exe"
%PS% -NoProfile -ExecutionPolicy Bypass -File "%~dp0构建.ps1" %*
set EXITCODE=%ERRORLEVEL%
echo.
if not "%EXITCODE%"=="0" echo 构建失败，exit code %EXITCODE%
pause
exit /b %EXITCODE%
