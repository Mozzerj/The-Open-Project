@echo off
rem Windows-Test and build.py use the pinned engine sources to build mission support offline.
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
cl.exe /nologo /c /std:c++20 /EHsc /O2 /DNDEBUG /I"%OUT%" src\range\mission_script.cpp /Fobuild\mission_script.obj
exit /b %errorlevel%
:failed
popd
exit /b 1
