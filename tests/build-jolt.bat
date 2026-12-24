@echo off
rem Windows-Test.bat and build.py call this to prepare the vehicle library.
rem PowerShell extracts bundled Jolt sources. MSVC builds them and the engine adapter.
setlocal
set "OUT=build\jolt-5.3.0"
if exist "%OUT%\Jolt.lib" goto :adapter
echo Building Jolt from bundled source. The first build takes longer.
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; Expand-Archive -LiteralPath 'third_party\Jolt-5.3.0.zip' -DestinationPath 'build\jolt-5.3.0' -Force" || exit /b 1
pushd "%OUT%" || exit /b 1
(for /r Jolt %%F in (*.cpp) do @echo "%%F") >sources.rsp
cl.exe /nologo /c /std:c++20 /EHsc /O2 /DNDEBUG /bigobj /MP4 /I. @sources.rsp || goto :failed
lib.exe /nologo /OUT:temp.lib *.obj || goto :failed
move /y temp.lib Jolt.lib >nul || goto :failed
popd
:adapter
cl.exe /nologo /c /std:c++20 /EHsc /O2 /DNDEBUG /I"%OUT%" src\range\vehicle.cpp /Fobuild\vehicle.obj
exit /b %errorlevel%
:failed
popd
exit /b 1
