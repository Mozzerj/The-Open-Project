@echo off
rem Developers double-click this to build a distributable Windows player.
rem It calls Windows-Test.bat in portable mode so both builds use the same toolchain.
setlocal
pushd "%~dp0" || exit /b 1
call Windows-Test.bat portable
set "result=%errorlevel%"
if "%result%"=="0" start "" explorer.exe "%cd%\build\Game"
popd
exit /b %result%
