@echo off
rem waveod on the PC: builds the simulator, then opens the pedal's screen in a window (the mouse is the finger, the
rem keys are printed here). Close the window, change the code, press Enter: it builds and opens again.
rem
rem     waveod-sim.bat                      build and open
rem     waveod-sim.bat fonts                rasterize the fonts first, each time (tools\mkfonts.py: after changing
rem                                         its sizes; needs Node.js)
rem     waveod-sim.bat [fonts] COMMAND...   the simulator's commands before the window opens (src\host\main_host.c),
rem                                         e.g.  waveod-sim.bat theme:3 press:GLOBAL
rem
rem The original firmware the simulator reads its effects from: blobs\QME-200_FW_USB_V1.2.2.bin, or set WAVEOD_SIM_FW.
rem Another Python: set WAVEOD_PYTHON=C:\caminho\python.exe. The window's pictures (F12) go to out\sim.
setlocal
cd /d "%~dp0"

set "PY=%WAVEOD_PYTHON%"
if not defined PY (
    for /f "usebackq delims=" %%P in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0studio\find-python.ps1"`) do set "PY="%%P""
)
if not defined PY (
    echo Python 3.10 ou mais novo nao foi encontrado.
    echo Instale de python.org marcando "Add python.exe to PATH", ou defina WAVEOD_PYTHON.
    pause
    exit /b 1
)

set "FW=%WAVEOD_SIM_FW%"
if not defined FW set "FW=%~dp0blobs\QME-200_FW_USB_V1.2.2.bin"
if not exist "%FW%" (
    echo Firmware original nao encontrado: %FW%
    echo Coloque o arquivo la ou defina WAVEOD_SIM_FW.
    pause
    exit /b 1
)

rem the commands as they were typed (a comma would split one), less the word "fonts"
set "CMDS=%*"
set "FONTS="
if /i "%~1"=="fonts" (
    set "FONTS=1"
    set "CMDS=%CMDS:~5%"
)

:again
if defined FONTS (
    echo Gerando as fontes...
    %PY% tools\mkfonts.py
    if errorlevel 1 goto failed
)
echo Compilando o simulador...
%PY% tools\wvbuild.py host waveod-sim
if errorlevel 1 goto failed
if not exist out\sim mkdir out\sim
build\host\waveod-sim.exe --fw "%FW%" --out out\sim wait:3000 %CMDS% window
if errorlevel 1 goto failed
goto ask

:failed
echo.
echo Falhou: veja a mensagem acima.

:ask
echo.
set "KEY=x"
set /p "KEY=Enter = compilar e abrir de novo, S + Enter = sair: " || goto :eof
if /i "%KEY%"=="s" goto :eof
goto again
