@echo off
rem Developers use this for native diagnostics and Build-Game.bat uses its portable branch.
rem It locates MSVC and the SDK, builds Jolt and shaders, then runs or packages the client.
setlocal EnableExtensions DisableDelayedExpansion
set "TOP_PUSHED="
set "TOP_ROOT=%~dp0"
set "TOP_SCENE="
if /i "%~1"=="benchmark" set "TOP_SCENE=benchmark"
if /i "%~1"=="island" set "TOP_SCENE=island"
set "TOP_LOG=%~dp0Windows-Test.log"
set "TOP_STAGE=initialising log"
> "%TOP_LOG%" echo The Open Project - Windows test - Ridge 01 - launcher 35
if errorlevel 1 goto :unwritable
ver >> "%TOP_LOG%"
if exist "%~dp0.git" git -C "%~dp0." rev-parse HEAD >> "%TOP_LOG%" 2>nul

set "TOP_STAGE=locating MSVC"
echo [1/5] Locating the x64 C++ tools...
>> "%TOP_LOG%" echo [1/5] Locating MSVC
rem Prefer an existing x64 developer environment when one is already open.
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" if defined INCLUDE if defined LIB goto :tools
set "TOP_VS="
set "TOP_FINDER=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%TOP_FINDER%" goto :tools
for /f "usebackq delims=" %%I in (`"%TOP_FINDER%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "TOP_VS=%%I"
if not defined TOP_VS goto :tools
>> "%TOP_LOG%" echo Visual Studio installation found. Checking the x64 toolset.
set "TOP_VERSION="
if exist "%TOP_VS%\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt" set /p "TOP_VERSION=" < "%TOP_VS%\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt"
set "TOP_VC=%TOP_VS%\VC\Tools\MSVC\%TOP_VERSION%"
if exist "%TOP_VC%\bin\Hostx64\x64\cl.exe" goto :sdk
set "TOP_VC="
for /f "delims=" %%I in ('dir /b /ad /o-n "%TOP_VS%\VC\Tools\MSVC\14.*" 2^>nul') do if not defined TOP_VC if exist "%TOP_VS%\VC\Tools\MSVC\%%I\bin\Hostx64\x64\cl.exe" set "TOP_VC=%TOP_VS%\VC\Tools\MSVC\%%I"
if not defined TOP_VC goto :compiler_error

:sdk
>> "%TOP_LOG%" echo Found x64 compiler. Checking C++ headers and libraries.
if not exist "%TOP_VC%\include\vector" goto :compiler_error
if not exist "%TOP_VC%\lib\x64\libcmt.lib" goto :compiler_error
set "TOP_STAGE=locating the Windows SDK"
>> "%TOP_LOG%" echo Locating Windows SDK and Universal CRT
set "TOP_KITS=%ProgramFiles(x86)%\Windows Kits\10"
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots" /v KitsRoot10 2^>nul') do if /i "%%A"=="REG_SZ" set "TOP_KITS=%%B"
if "%TOP_KITS:~-1%"=="\" set "TOP_KITS=%TOP_KITS:~0,-1%"
set "TOP_SDK="
for /f "delims=" %%I in ('dir /b /ad /o-n "%TOP_KITS%\Include\10.*" 2^>nul') do if not defined TOP_SDK (
    if exist "%TOP_KITS%\Include\%%I\um\Windows.h" if exist "%TOP_KITS%\Include\%%I\ucrt\stdio.h" if exist "%TOP_KITS%\Lib\%%I\um\x64\User32.lib" if exist "%TOP_KITS%\Lib\%%I\ucrt\x64\ucrt.lib" set "TOP_SDK=%%I"
)
if not defined TOP_SDK goto :compiler_error
>> "%TOP_LOG%" echo Windows SDK %TOP_SDK% found. Setting local build paths.
set "TOP_HEADERS=%TOP_KITS%\Include\%TOP_SDK%"
set "TOP_LIBS=%TOP_KITS%\Lib\%TOP_SDK%"
set "INCLUDE=%TOP_VC%\include;%TOP_HEADERS%\ucrt;%TOP_HEADERS%\shared;%TOP_HEADERS%\um;%TOP_HEADERS%\winrt"
set "LIB=%TOP_VC%\lib\x64;%TOP_LIBS%\ucrt\x64;%TOP_LIBS%\um\x64"
set "PATH=%TOP_VC%\bin\Hostx64\x64;%TOP_KITS%\bin\%TOP_SDK%\x64;%PATH%"

:tools
set "TOP_STAGE=restoring the project folder"
pushd "%TOP_ROOT%" || goto :failed
set "TOP_PUSHED=1"
set "TOP_STAGE=checking cl.exe and link.exe"
where cl.exe >nul 2>&1
if errorlevel 1 goto :compiler_error
where link.exe >nul 2>&1
if errorlevel 1 goto :compiler_error
>> "%TOP_LOG%" echo MSVC found. Project directory restored.
set "TOP_STAGE=creating build directory"
if not exist "build\" mkdir "build" >> "%TOP_LOG%" 2>&1
if not exist "build\" goto :failed
set "TOP_RENDERER=Vulkan"
if /i "%~1"=="opengl" set "TOP_RENDERER=OpenGL"
if /i "%~2"=="opengl" set "TOP_RENDERER=OpenGL"
echo Renderer %TOP_RENDERER%
>> "%TOP_LOG%" echo Renderer %TOP_RENDERER%
set "TOP_GRAPHICS=OpenGL32.lib"
if "%TOP_RENDERER%"=="OpenGL" goto :physics
set "TOP_STAGE=checking Vulkan SDK"
if not exist "%VULKAN_SDK%\Include\vulkan\vulkan.hpp" goto :sdk_error
if not exist "%VULKAN_SDK%\Lib\vulkan-1.lib" goto :sdk_error
set "TOP_STAGE=compiling Vulkan shaders"
set "TOP_PY=py -3"
py -3 -c "import sys; sys.exit(sys.version_info < (3,10))" >nul 2>&1
if errorlevel 1 set "TOP_PY=python"
%TOP_PY% -c "import sys; sys.exit(sys.version_info < (3,10))" >nul 2>&1
if errorlevel 1 goto :python_error
%TOP_PY% tests\vulkan_shaders.py >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
set TOP_GRAPHICS=/DTOP_VULKAN /Ibuild /I"%VULKAN_SDK%\Include" /bigobj "%VULKAN_SDK%\Lib\vulkan-1.lib"

:physics
set "TOP_STAGE=vehicle physics"
echo Preparing vehicle physics. Allow several minutes on the first build.
call tests\build-jolt.bat >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
set "TOP_STAGE=embedded mission runtime"
call tests\build-quickjs.bat >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
set "TOP_FLAGS=build\mission_script.obj build\quickjs-ng-0.19.0\qjs.lib build\vehicle.obj build\jolt-5.3.0\Jolt.lib /std:c++20 /EHsc /O2 /W4"

set "TOP_SUBSYSTEM="
if /i "%~1"=="portable" (
    set "TOP_SUBSYSTEM=/link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup"
    set "TOP_FLAGS=%TOP_FLAGS% /DTOP_PLAYER"
    goto :network
)
set "TOP_STAGE=building the 3D test"
echo [2/5] Building and running the movement test...
>> "%TOP_LOG%" echo [2/5] Compiling tests\range.cpp
cl.exe %TOP_FLAGS% tests\range.cpp /Fobuild\range_test.obj /Febuild\range_test.exe >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
set "TOP_STAGE=running the 3D test"
>> "%TOP_LOG%" echo Running the terrain, collision and replay test
build\range_test.exe >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed

:network
if /i not "%~1"=="portable" goto :desktop
if not defined TOP_LAN_ROOT goto :desktop
set "TOP_STAGE=building the dedicated LAN server"
if not exist "%TOP_LAN_ROOT%\lib\GameNetworkingSockets.lib" goto :failed
set TOP_FLAGS=%TOP_FLAGS% /DTOP_NETWORK /I"%TOP_LAN_ROOT%\include\GameNetworkingSockets" /I"%TOP_LAN_ROOT%\include" "%TOP_LAN_ROOT%\lib\GameNetworkingSockets.lib"
cl.exe %TOP_FLAGS% src\range\server.cpp /Fobuild\Server.obj /Febuild\Server.exe >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed

:desktop
set "TOP_STAGE=building the desktop window"
echo [3/5] Building Ridge 01...
>> "%TOP_LOG%" echo [3/5] Compiling src\range\windows.cpp
cl.exe %TOP_FLAGS% src\range\windows.cpp /Fobuild\Ridge.obj /Febuild\Ridge.exe User32.lib Gdi32.lib %TOP_GRAPHICS% Psapi.lib XAudio2.lib Ole32.lib Shell32.lib %TOP_SUBSYSTEM% >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed

if /i "%~1"=="portable" (
    set "TOP_STAGE=packaging player and core content"
    echo [4/5] Preparing core maps and packaging game. The first terrain build may download Python wheels and take a few minutes.
    %TOP_PY% tools\package_game.py >> "%TOP_LOG%" 2>&1
    if errorlevel 1 goto :failed
    echo Player ready in build\Game. Open TheOpenProject.exe to play.
    popd
    exit /b 0
)
set "TOP_STAGE=running the desktop window"
if /i "%TOP_SCENE%"=="benchmark" if /i not "%~2"=="meridia" echo 1080p pacing and mobility tests. Brief tearing and a frozen view during offscreen timing are expected. Leave the window open. Esc cancels.
if not defined TOP_SCENE echo Shoot the yellow X on the right for a blast. The pale plates on the left are steel.
echo Alt+Enter switches fullscreen. F3 displays local telemetry. The launcher will package results after the checks.
if /i "%TOP_SCENE%"=="island" echo Koivu - Space to board the BTR. Follow the gravel track south. Stream to the east.
if /i not "%TOP_SCENE%"=="benchmark" if /i not "%TOP_SCENE%"=="island" echo Press 1. Compare shoulder and leg hits. Fire quickly at separate ground positions to check overlapping dust.
if /i not "%TOP_SCENE%"=="benchmark" if /i not "%TOP_SCENE%"=="island" echo F6 freezes soldiers. F7 removes or restores them and their collision.
if not defined TOP_SCENE echo F5 wounded guard left of spawn. Scroll at chest, Space drag or carry, X emergency release.
if not defined TOP_SCENE echo Door and cargo bay is past the stairs to the right. Tap Space or hold and move mouse.
if /i not "%TOP_SCENE%"=="benchmark" echo [4/5] WASD to move, Q/E to lean, Z to go prone. 1 rifle, 2 rangefinder. RMB aim, LMB fire, R reload, Space interact, V jump, I inventory, hold T for scores, F9 reset, M mute. Tab releases the cursor. Esc closes inventory or exits.
>> "%TOP_LOG%" echo [4/5] Opening Ridge 01 %TOP_SCENE%. Press Esc to return.
type nul > "build\test-start"
if errorlevel 1 goto :failed
if /i "%TOP_SCENE%"=="benchmark" (
    if /i "%TOP_RENDERER%"=="OpenGL" goto :failed
    if /i "%~2"=="meridia" (
        echo Preparing release assets for the 1080p Meridia benchmark. Leave the window open. Esc cancels.
        %TOP_PY% tools\package_game.py benchmark meridia >> "%TOP_LOG%" 2>&1
    ) else (
        %TOP_PY% tools\package_game.py benchmark >> "%TOP_LOG%" 2>&1
    )
) else (
    build\Ridge.exe %TOP_SCENE% >> "%TOP_LOG%" 2>&1
)
if not "%errorlevel%"=="0" goto :failed
findstr /B /C:"Vulkan " /C:"Benchmark " /C:"Survey turn" /C:"Lighting " /C:"Range ticks=" /C:"PASS headless" "%TOP_LOG%"

set "TOP_STAGE=checking optional Python tools"
echo [5/5] Checking for Python to run the remaining tests...
>> "%TOP_LOG%" echo [5/5] Checking Python 3.10 or newer
set "TOP_PY=py -3"
py -3 -c "import sys; print(sys.version); sys.exit(sys.version_info < (3,10))" >> "%TOP_LOG%" 2>&1
if "%errorlevel%"=="0" goto :regressions
set "TOP_PY=python"
python -c "import sys; print(sys.version); sys.exit(sys.version_info < (3,10))" >> "%TOP_LOG%" 2>&1
if "%errorlevel%"=="0" goto :regressions
>> "%TOP_LOG%" echo SKIP additional tests - Python 3.10 or newer unavailable
echo Ridge passed. Additional tests skipped because Python was unavailable.
set "TOP_PY="
goto :finished

:regressions
set "TOP_STAGE=running additional regression tests"
echo Running the remaining tests. This can take a few minutes.
>> "%TOP_LOG%" echo Starting additional tests
%TOP_PY% -u tests\build.py --regressions-only >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
echo All automated checks passed.

:finished
set "TOP_STAGE=validating and packaging results"
>> "%TOP_LOG%" echo END Windows test
if not defined TOP_PY goto :zip_without_python
%TOP_PY% tests\package_results.py %TOP_SCENE%
goto :zip_done

:zip_without_python
if /i "%TOP_SCENE%"=="benchmark" goto :failed
rem OpenGL can run without Python. Use the built-in Windows PowerShell archiver.
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $files='Windows-Test.log','Performance.csv','Frames.csv','Traction.csv'; $start=(Get-Item -LiteralPath 'build\test-start').LastWriteTimeUtc; foreach ($file in $files) { if ((Get-Item -LiteralPath $file).LastWriteTimeUtc -lt $start) { throw ('Stale result: '+$file) } }; $zip='Windows-Test-'+(Get-Date -Format yyyyMMdd-HHmmss-ffffff)+'.zip'; Compress-Archive -LiteralPath $files -DestinationPath $zip; Write-Host ('Send this ZIP: '+(Resolve-Path -LiteralPath $zip).Path)"

:zip_done
if errorlevel 1 if /i "%TOP_SCENE%"=="benchmark" goto :failed
if errorlevel 1 echo ZIP unavailable. The original logs are still in the project folder.
popd
pause
exit /b 0

:sdk_error
>> "%TOP_LOG%" echo Install the x64 Vulkan SDK from https://vulkan.lunarg.com/sdk/home and open a new terminal. For the reference build run .\Windows-Test.bat opengl
goto :show_error
:python_error
>> "%TOP_LOG%" echo Python 3.10 or newer is required to build the Vulkan shaders.
goto :show_error
:compiler_error
>> "%TOP_LOG%" echo Missing build component during %TOP_STAGE%. Check Desktop development with C++ and the Windows SDK in Visual Studio Installer.
goto :show_error
:failed
>> "%TOP_LOG%" echo FAIL during %TOP_STAGE% - exit code %errorlevel%
:show_error
type "%TOP_LOG%"
if defined TOP_PUSHED popd
echo Test failed during %TOP_STAGE%. Please send Windows-Test.log.
pause
exit /b 1

:unwritable
echo Cannot write the log. Extract the complete project to a writable folder.
pause
exit /b 1
