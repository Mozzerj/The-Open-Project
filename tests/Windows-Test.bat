@echo off
rem Developer checks use a separate diagnostic executable and leave the game untouched.
rem It locates MSVC and the SDK, then runs the checks and collects results.
setlocal EnableExtensions DisableDelayedExpansion
set "TOP_PUSHED="
set "TOP_ROOT=%~dp0..\"
set "TOP_SCENE=preview"
set "TOP_ROUTE="
if /i "%~1"=="rescue" (
    set "TOP_SCENE=benchmark"
    set "TOP_ROUTE=rescue"
)
if /i "%~1"=="benchmark" set "TOP_SCENE=benchmark"
set "TOP_LOG=%~dp0..\Windows-Test.log"
set "TOP_STAGE=initialising log"
> "%TOP_LOG%" echo The Open Project - Windows test - Ridge 01 - launcher 38
if errorlevel 1 goto :unwritable
ver >> "%TOP_LOG%"
if exist "%~dp0..\.git" git -C "%~dp0..\." rev-parse HEAD >> "%TOP_LOG%" 2>nul

pushd "%TOP_ROOT%" || goto :failed
set "TOP_PUSHED=1"
set "TOP_TEST_API=Vulkan"
if /i "%~1"=="opengl" set "TOP_TEST_API=opengl"
if /i "%~2"=="opengl" set "TOP_TEST_API=opengl"
call tools\prepare-windows.bat %TOP_TEST_API%
if errorlevel 1 goto :failed
set "TOP_STAGE=building the 3D test"
echo [2/5] Building and running the movement test...
>> "%TOP_LOG%" echo [2/5] Compiling tests\range.cpp
cl.exe %TOP_FLAGS% tests\range.cpp /Fobuild\range_test.obj /Febuild\range_test.exe >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
set "TOP_STAGE=running the 3D test"
>> "%TOP_LOG%" echo Running the terrain, collision and replay test
build\range_test.exe >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed

:desktop
set "TOP_STAGE=building the desktop window"
echo [3/5] Building Ridge 01...
>> "%TOP_LOG%" echo [3/5] Compiling src\range\windows.cpp
cl.exe %TOP_FLAGS% src\range\windows.cpp /Fobuild\Ridge.obj /Febuild\Ridge.exe User32.lib Gdi32.lib %TOP_GRAPHICS% Psapi.lib XAudio2.lib Ole32.lib Shell32.lib >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed

set "TOP_STAGE=staging and running Meridia"
if not defined TOP_PY (
    set "TOP_PY=py -3"
    py -3 -c "import sys; sys.exit(sys.version_info < (3,10))" >nul 2>&1
    if errorlevel 1 set "TOP_PY=python"
)
if /i "%TOP_SCENE%"=="benchmark" if /i "%TOP_RENDERER%"=="OpenGL" goto :failed
if defined TOP_ROUTE echo [4/5] Meridia Rescue Flight 1080p. Leave the window open. Esc cancels.
if not defined TOP_ROUTE if /i "%TOP_SCENE%"=="benchmark" echo [4/5] Meridia 1080p benchmark with optics and two drives. Leave the window open. Esc cancels.
if /i "%TOP_SCENE%"=="preview" echo [4/5] Meridia preview. Alt+Enter switches fullscreen. F3 displays telemetry. Esc exits.
>> "%TOP_LOG%" echo [4/5] Opening Meridia %TOP_SCENE% %TOP_ROUTE%.
type nul > "build\test-start"
if errorlevel 1 goto :failed
if not defined TOP_ROUTE set "TOP_ROUTE=%TOP_SCENE%"
%TOP_PY% tools\package_game.py %TOP_ROUTE% >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
findstr /B /C:"Vulkan " /C:"Benchmark " /C:"Survey turn" /C:"Lighting " /C:"Range ticks=" /C:"PASS headless" "%TOP_LOG%"

if /i "%TOP_ROUTE%"=="rescue" goto :finished
set "TOP_STAGE=running additional regression tests"
echo [5/5] Running the remaining tests. This can take a few minutes.
>> "%TOP_LOG%" echo Starting additional tests
%TOP_PY% -u tests\build.py --regressions-only >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
echo All automated checks passed.

:finished
set "TOP_STAGE=validating and packaging results"
>> "%TOP_LOG%" echo END Windows test
%TOP_PY% tests\package_results.py %TOP_SCENE%
if errorlevel 1 if /i "%TOP_SCENE%"=="benchmark" goto :failed
if errorlevel 1 echo ZIP unavailable. The original logs are still in the project folder.
popd
pause
exit /b 0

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
