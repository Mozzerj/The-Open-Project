@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "LOG=Windows-Test.log"
> "%LOG%" echo The Open Project - Windows test - Yard 01
if errorlevel 1 goto :unwritable
ver >> "%LOG%"
if exist ".git" git rev-parse HEAD >> "%LOG%" 2>nul
echo Checking the C++ compiler and Python...
call :compiler >> "%LOG%" 2>&1
if not "%errorlevel%"=="0" goto :compiler_error
set "PY=py -3"
py -3 -c "import sys; print(sys.version); sys.exit(sys.version_info < (3,10))" >> "%LOG%" 2>&1
if "%errorlevel%"=="0" goto :build
set "PY=python"
python -c "import sys; print(sys.version); sys.exit(sys.version_info < (3,10))" >> "%LOG%" 2>&1
if not "%errorlevel%"=="0" goto :python_error

:build
echo Building and running tests. This can take a few minutes.
echo See Windows-Test.log in this folder for progress.
%PY% -u tests\build.py >> "%LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
if not exist "build\Yard.exe" goto :failed
echo Automated tests passed. Opening Yard 01...
echo WASD to move, visit points 1, 2, 3 in order. R resets. Esc closes.
"build\Yard.exe" >> "%LOG%" 2>&1
if not "%errorlevel%"=="0" goto :failed
echo.
type "%LOG%" | findstr /B /C:"Yard ticks=" /C:"PASS headless"
echo Finished. Please send Windows-Test.log and any visual or control issues.
popd
pause
exit /b 0

:compiler
set "VSROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :check_path
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT goto :check_path
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
:check_path
where cl.exe >nul 2>&1
if errorlevel 1 exit /b 1
cl.exe
exit /b 0

:compiler_error
echo Install Visual Studio 2022 or newer with Desktop development with C++ and a Windows SDK. >> "%LOG%"
goto :failed
:python_error
echo Install Python 3.10 or newer and enable the Python launcher or PATH. >> "%LOG%"
goto :failed
:unwritable
echo Cannot write the log. Extract the complete project to a writable folder.
popd
pause
exit /b 1
:failed
echo.
echo Test failed. Details follow.
type "%LOG%"
echo.
echo Please send Windows-Test.log from the project folder.
popd
pause
exit /b 1
