@echo off
rem Developers build the networked portable game with a private vcpkg install.
rem Build-Game stages the server, client, runtime dependencies and licences together.
setlocal
pushd "%~dp0" || exit /b 1
set "VCPKG=vcpkg.exe"
if defined VCPKG_ROOT set "VCPKG=%VCPKG_ROOT%\vcpkg.exe"
set "TOP_LAN_ROOT=%CD%\build\lan\x64-windows"
if exist "%TOP_LAN_ROOT%\lib\GameNetworkingSockets.lib" goto :build
"%VCPKG%" install gamenetworkingsockets:x64-windows --x-install-root="%CD%\build\lan"
if errorlevel 1 (
    echo Install standalone vcpkg and set VCPKG_ROOT to its folder, then retry.
    popd
    exit /b 1
)
:build
call Build-Game.bat
set "result=%errorlevel%"
popd
exit /b %result%
