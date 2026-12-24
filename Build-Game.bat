@echo off
setlocal
pushd "%~dp0" || exit /b 1
call Windows-Test.bat portable
set "result=%errorlevel%"
if "%result%"=="0" start "" explorer.exe "%cd%\build\Game"
popd
exit /b %result%
