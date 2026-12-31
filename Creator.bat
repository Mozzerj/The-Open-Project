@echo off
rem Open the shared local editor with the same Python as the build where available.
setlocal
cd /d "%~dp0"
if defined TOP_PYTHON_EXE goto start
where py.exe >nul 2>nul
if not errorlevel 1 (
    set "TOP_PYTHON_EXE=py.exe"
) else (
    set "TOP_PYTHON_EXE=python.exe"
)
:start
"%TOP_PYTHON_EXE%" tools\world_creator.py
if errorlevel 1 (
    echo World projects require Python 3.10 or newer. Opening the offline file editor.
    if exist Creator.html (start "" Creator.html) else (start "" tools\Creator.html)
    pause
)
