@echo off
rem Build and diagnostics share x64 MSVC, Vulkan and native libraries.
rem The caller owns the working directory, environment scope and error log.
set "TOP_STAGE=locating MSVC"
echo Locating the x64 C++ tools...
>> "%TOP_LOG%" echo Locating MSVC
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
set "TOP_STAGE=checking cl.exe and link.exe"
where cl.exe >nul 2>&1
if errorlevel 1 goto :compiler_error
where link.exe >nul 2>&1
if errorlevel 1 goto :compiler_error
>> "%TOP_LOG%" echo MSVC found.
if /i "%~1"=="compiler" exit /b 0
set "TOP_STAGE=creating build directory"
if not exist "build\" mkdir "build" >> "%TOP_LOG%" 2>&1
if not exist "build\" goto :failed
set "TOP_RENDERER=Vulkan"
if /i "%~1"=="opengl" set "TOP_RENDERER=OpenGL"
echo Renderer %TOP_RENDERER%
>> "%TOP_LOG%" echo Renderer %TOP_RENDERER%
set "TOP_GRAPHICS=OpenGL32.lib"
if "%TOP_RENDERER%"=="OpenGL" goto :physics
set "TOP_STAGE=checking Vulkan SDK"
if not exist "%VULKAN_SDK%\Include\vulkan\vulkan.hpp" (
    for /f "delims=" %%I in ('dir /b /ad /o-n "C:\VulkanSDK" 2^>nul') do if exist "C:\VulkanSDK\%%I\Include\vulkan\vulkan.hpp" (
        set "VULKAN_SDK=C:\VulkanSDK\%%I"
        goto :sdk_found
    )
    goto :sdk_error
)
:sdk_found
if not exist "%VULKAN_SDK%\Lib\vulkan-1.lib" goto :sdk_error
set "TOP_STAGE=compiling Vulkan shaders"
if defined TOP_PYTHON_EXE goto :checked_python
set "TOP_PY=py -3"
py -3 -c "import sys; sys.exit(sys.version_info < (3,10))" >nul 2>&1
if errorlevel 1 set "TOP_PY=python"
%TOP_PY% -c "import sys; sys.exit(sys.version_info < (3,10))" >nul 2>&1
if errorlevel 1 goto :python_error
goto :shaders
:checked_python
set TOP_PY="%TOP_PYTHON_EXE%"
:shaders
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
set "TOP_STAGE=model compiler"
cl.exe /nologo /c /std:c++20 /EHsc /O2 /bigobj src\content\model.cpp /Fobuild\model.obj >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
set "TOP_STAGE=navigation"
if not defined TOP_PY set "TOP_PY=python"
%TOP_PY% tests\build_navigation.py >> "%TOP_LOG%" 2>&1
if errorlevel 1 goto :failed
set "TOP_FLAGS=build\recast-1.6.0\navigation.lib build\model.obj build\mission_script.obj build\quickjs-ng-0.19.0\qjs.lib build\vehicle.obj build\jolt-5.3.0\Jolt.lib /std:c++20 /EHsc /O2 /W4"

exit /b 0

:sdk_error
>> "%TOP_LOG%" echo Install the x64 Vulkan SDK from https://vulkan.lunarg.com/sdk/home and open a new terminal.
exit /b 1
:python_error
>> "%TOP_LOG%" echo Python 3.10 or newer is required to build the Vulkan shaders.
exit /b 1
:compiler_error
>> "%TOP_LOG%" echo Missing build component during %TOP_STAGE%. Check Desktop development with C++ and the Windows SDK in Visual Studio Installer.
exit /b 1
:failed
exit /b 1
