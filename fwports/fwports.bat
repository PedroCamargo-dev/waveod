@echo off
rem fwports (experimental): the window, or the command line with arguments (docs/fwports.md).
rem   fwports.bat                       the window
rem   fwports.bat list FIRMWARE.bin     (and the other commands of python -m fwports)
rem Python: FWPORTS_PYTHON if set, else the py launcher, python on the PATH, or the newest X:\Python\Python3NN\python.exe (3.10 and up).
setlocal enabledelayedexpansion
set "HERE=%~dp0"
set "PYTHONPATH=%HERE%;%PYTHONPATH%"

set "PY=%FWPORTS_PYTHON%"
if not defined PY (
    where py >nul 2>nul && set "PY=py -3"
)
if not defined PY (
    where python >nul 2>nul && set "PY=python"
)
if not defined PY (
    for %%v in (314 313 312 311 310) do (
        for %%d in (C D E F) do (
            if not defined PY if exist "%%d:\Python\Python%%v\python.exe" set "PY=%%d:\Python\Python%%v\python.exe"
        )
    )
)
if not defined PY (
    echo Python not found: install Python 3, or set FWPORTS_PYTHON to its python.exe
    pause
    exit /b 1
)

if "%~1"=="" if not exist "%HERE%fwports\web\index.html" (
    echo Building fwports' page ^(once^)...
    pushd "%HERE%ui"
    if not exist node_modules call npm install
    call npm run build
    popd
)

if "%~1"=="" (
    start "" /b !PY! -m fwports
) else (
    !PY! -m fwports %*
)
