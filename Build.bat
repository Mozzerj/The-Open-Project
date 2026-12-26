@echo off
rem One Windows distribution for solo, host, join and dedicated play.
rem Shared preparation builds native dependencies. Packaging stages public content.
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
if not exist build mkdir build
set "TOP_LOG=%CD%\build\Build.log"
> "%TOP_LOG%" echo The Open Project - Windows x64
if errorlevel 1 goto :failed
echo Checking Windows build dependencies...
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\setup-windows.ps1
if errorlevel 1 goto :failed
echo Ready. Open build\Game\TheOpenProject.exe to play.
start "" explorer.exe "%CD%\build\Game"
popd
exit /b 0

:failed
type "%TOP_LOG%"
echo Build failed. See build\Build.log.
popd
pause
exit /b 1
