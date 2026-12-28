@echo off
rem setup-windows.ps1 supplies the checked SDK, Python and network library.
rem Keep compiler environment changes local to this child process.
setlocal EnableExtensions DisableDelayedExpansion
call tools\prepare-windows.bat
if errorlevel 1 goto :failed
set TOP_FLAGS=%TOP_FLAGS% /DTOP_NETWORK /I"%TOP_LAN_ROOT%\include\GameNetworkingSockets" /I"%TOP_LAN_ROOT%\include" "%TOP_LAN_ROOT%\lib\GameNetworkingSockets.lib"
set "TOP_STAGE=building the dedicated server"
echo Building server...
cl.exe %TOP_FLAGS% src\range\server.cpp /Fobuild\Server.obj /Febuild\Server.exe >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
set "TOP_STAGE=building the game"
echo Building game...
cl.exe %TOP_FLAGS% /DTOP_PLAYER /DTOP_SDL "%TOP_LAN_ROOT%\lib\SDL3.lib" src\range\windows.cpp /Fobuild\TheOpenProject.obj /Febuild\TheOpenProject.exe User32.lib Gdi32.lib %TOP_GRAPHICS% Psapi.lib XAudio2.lib Ole32.lib Windowscodecs.lib Shell32.lib /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
set "TOP_STAGE=packaging the game and maps"
echo Preparing assets and maps...
%TOP_PY% tools\package_game.py >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
exit /b 0

:failed
>> "%TOP_LOG%" echo Failed during %TOP_STAGE%.
exit /b 1
