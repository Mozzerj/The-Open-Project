@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "TOP_PUSHED="
set "TOP_ROOT=%~dp0"
set "TOP_LOG=%~dp0Windows-Test.log"
set "VSCMD_START_DIR=%~dp0"
set "TOP_STAGE=initialising log"
> "%TOP_LOG%" echo The Open Project - Windows test - Yard 01 - launcher 2
if errorlevel 1 goto :unwritable
ver >> "%TOP_LOG%"
if exist "%~dp0.git" git -C "%~dp0." rev-parse HEAD >> "%TOP_LOG%" 2>nul

set "TOP_STAGE=locating MSVC"
echo [1/5] Locating the x64 C++ tools...
>> "%TOP_LOG%" echo [1/5] Locating MSVC
set "TOP_VS="
set "TOP_FINDER=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%TOP_FINDER%" goto :tools
for /f "usebackq delims=" %%I in (`"%TOP_FINDER%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "TOP_VS=%%I"
if not defined TOP_VS goto :tools
set "TOP_STAGE=initialising Visual Studio"
>> "%TOP_LOG%" echo Starting VsDevCmd for x64
call "%TOP_VS%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64 >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :compiler_error

:tools
rem Developer shells may change the working directory. Restore it before any build.
set "TOP_STAGE=restoring the project folder"
pushd "%TOP_ROOT%" || goto :failed
set "TOP_PUSHED=1"
where cl.exe >nul 2>&1
if errorlevel 1 goto :compiler_error
>> "%TOP_LOG%" echo MSVC found. Project directory restored.
set "TOP_STAGE=creating build directory"
if not exist "build\" mkdir "build" >> "%TOP_LOG%" 2>&1
if not exist "build\" goto :failed
set "TOP_FLAGS=/std:c++20 /EHsc /O2 /W4"

set "TOP_STAGE=building the yard test"
echo [2/5] Building and running the movement test...
>> "%TOP_LOG%" echo [2/5] Compiling tests\yard.cpp
cl.exe %TOP_FLAGS% tests\yard.cpp /Fobuild\yard_test.obj /Febuild\yard_test.exe >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
set "TOP_STAGE=running the yard test"
>> "%TOP_LOG%" echo Running the offscreen route and replay test
build\yard_test.exe >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed

set "TOP_STAGE=building the desktop window"
echo [3/5] Building Yard 01...
>> "%TOP_LOG%" echo [3/5] Compiling src\yard\windows.cpp
cl.exe %TOP_FLAGS% src\yard\windows.cpp /Fobuild\Yard.obj /Febuild\Yard.exe User32.lib Gdi32.lib >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed

set "TOP_STAGE=running the desktop window"
echo [4/5] WASD to move, visit 1, 2, 3 in order. R resets. Esc closes.
>> "%TOP_LOG%" echo [4/5] Opening Yard 01. Press Esc to return.
build\Yard.exe >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
findstr /B /C:"Yard ticks=" /C:"PASS headless" "%TOP_LOG%"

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
echo Yard passed. Additional tests skipped because Python was unavailable.
goto :finished

:regressions
set "TOP_STAGE=running additional regression tests"
echo Running the remaining tests. This can take a few minutes.
>> "%TOP_LOG%" echo Starting additional tests
%TOP_PY% -u tests\build.py --regressions-only >> "%TOP_LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
echo All automated checks passed.

:finished
>> "%TOP_LOG%" echo END Windows test
echo Finished. Please send Windows-Test.log and any visual or control issues.
popd
pause
exit /b 0

:compiler_error
>> "%TOP_LOG%" echo Check Desktop development with C++ and the Windows SDK in Visual Studio Installer.
:failed
>> "%TOP_LOG%" echo FAIL during %TOP_STAGE% - exit code %errorlevel%
type "%TOP_LOG%"
if defined TOP_PUSHED popd
echo Test failed during %TOP_STAGE%. Please send Windows-Test.log.
pause
exit /b 1

:unwritable
echo Cannot write the log. Extract the complete project to a writable folder.
pause
exit /b 1
