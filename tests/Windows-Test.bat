@echo off
rem Developer checks use a separate diagnostic executable and leave the game untouched.
rem It locates MSVC and the SDK, then runs the checks and collects results.
setlocal EnableExtensions DisableDelayedExpansion
set "TOP_PUSHED="
set "TOP_ROOT=%~dp0..\"
set "TOP_SCENE="
if /i "%~1"=="benchmark" set "TOP_SCENE=benchmark"
if /i "%~1"=="island" set "TOP_SCENE=island"
set "TOP_LOG=%~dp0..\Windows-Test.log"
set "TOP_STAGE=initialising log"
> "%TOP_LOG%" echo The Open Project - Windows test - Ridge 01 - launcher 35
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
