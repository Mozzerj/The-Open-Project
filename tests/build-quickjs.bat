@echo off
rem Build the mission and simulation adapter against pinned QuickJS and Wasmtime SDKs.
rem Only the core interpreter is linked. Mission authors need no tools or runtime installation.
setlocal
set "OUT=build\quickjs-ng-0.19.0"
if exist "%OUT%\qjs.lib" goto :adapter
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; Expand-Archive -LiteralPath 'third_party\quickjs-ng-0.19.0.zip' -DestinationPath '%OUT%' -Force" || exit /b 1
pushd "%OUT%" || exit /b 1
cl.exe /nologo /c /std:c11 /experimental:c11atomics /O2 /DNDEBUG /bigobj /D_GNU_SOURCE /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0601 dtoa.c libregexp.c libunicode.c quickjs.c || goto :failed
lib.exe /nologo /OUT:qjs.lib dtoa.obj libregexp.obj libunicode.obj quickjs.obj || goto :failed
popd
:adapter
if not defined TOP_PY set "TOP_PY=python"
%TOP_PY% tools\wasmtime_sdk.py || exit /b 1
cl.exe /DTOP_WASMTIME /I"build\wasmtime-v52.0.1-x86_64-windows-c-api\include" /nologo /c /std:c++20 /EHsc /O2 /DNDEBUG /I"%OUT%" src\range\mission_script.cpp /Fobuild\mission_script.obj
exit /b %errorlevel%
:failed
popd
exit /b 1
