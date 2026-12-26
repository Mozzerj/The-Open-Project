@echo off
rem One Windows distribution for solo, host, join and dedicated play.
rem Shared preparation builds native dependencies. Packaging stages public content.
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
if not exist build mkdir build
set "TOP_LOG=%CD%\build\Build.log"
> "%TOP_LOG%" echo The Open Project - Windows x64
if errorlevel 1 goto :failed
call tools\prepare-windows.bat
if errorlevel 1 goto :failed

set "TOP_STAGE=preparing GameNetworkingSockets"
set "TOP_LAN_ROOT=%CD%\build\lan\x64-windows"
if exist "%TOP_LAN_ROOT%\lib\GameNetworkingSockets.lib" if exist "%TOP_LAN_ROOT%\bin\GameNetworkingSockets.dll" goto :compile
set "VCPKG=vcpkg.exe"
if defined VCPKG_ROOT set "VCPKG=%VCPKG_ROOT%\vcpkg.exe"
echo Preparing networking dependencies. The first build may take several minutes.
"%VCPKG%" install gamenetworkingsockets:x64-windows --x-install-root="%CD%\build\lan" >> "%TOP_LOG%" 2>&1
if errorlevel 1 (
    >> "%TOP_LOG%" echo Check internet access and set VCPKG_ROOT to your standalone vcpkg folder.
    goto :failed
)

:compile
set TOP_FLAGS=%TOP_FLAGS% /DTOP_NETWORK /I"%TOP_LAN_ROOT%\include\GameNetworkingSockets" /I"%TOP_LAN_ROOT%\include" "%TOP_LAN_ROOT%\lib\GameNetworkingSockets.lib"
set "TOP_STAGE=building the dedicated server"
echo Building server...
cl.exe %TOP_FLAGS% src\range\server.cpp /Fobuild\Server.obj /Febuild\Server.exe >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
set "TOP_STAGE=building the game"
echo Building game...
cl.exe %TOP_FLAGS% /DTOP_PLAYER src\range\windows.cpp /Fobuild\TheOpenProject.obj /Febuild\TheOpenProject.exe User32.lib Gdi32.lib %TOP_GRAPHICS% Psapi.lib XAudio2.lib Ole32.lib Shell32.lib /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
set "TOP_STAGE=packaging the game and maps"
echo Preparing assets and maps...
%TOP_PY% tools\package_game.py >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
echo Ready. Open build\Game\TheOpenProject.exe to play.
start "" explorer.exe "%CD%\build\Game"
popd
exit /b 0

:failed
type "%TOP_LOG%"
echo Build failed during %TOP_STAGE%. See build\Build.log.
popd
pause
exit /b 1
