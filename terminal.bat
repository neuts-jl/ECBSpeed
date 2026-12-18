@echo off
setlocal enabledelayedexpansion

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "UTILS=%ROOT%\utils"
set "PORT="

:choose_port
echo.
echo Looking for active serial ports...
set "PORT_COUNT=0"

for /f "tokens=*" %%P in ('wmic path Win32_SerialPort get DeviceID 2^>nul ^| findstr "COM"') do (
    for /f "tokens=1" %%A in ("%%P") do (
        set /a PORT_COUNT+=1
        set "PORT_!PORT_COUNT!=%%A"
    )
)

if !PORT_COUNT! EQU 0 (
    for /f "tokens=3" %%A in ('reg query "HKLM\HARDWARE\DEVICEMAP\SERIALCOMM" 2^>nul ^| findstr "COM"') do (
        set /a PORT_COUNT+=1
        set "PORT_!PORT_COUNT!=%%A"
    )
)

if !PORT_COUNT! GTR 0 (
    echo Active serial ports:
    for /l %%i in (1,1,!PORT_COUNT!) do echo   [%%i] !PORT_%%i!
    echo.
    echo Type the number of a port above, a port name directly ^(e.g. COM3^),
    echo or R to rescan.
) else (
    echo No active serial port detected. Make sure the board is plugged in
    echo and its driver installed.
    echo.
    echo Type a port name directly ^(e.g. COM3^), or R to rescan once the board
    echo is plugged in.
)
set "PORTINPUT="
set /p "PORTINPUT=Port: "

if /i "%PORTINPUT%"=="R" goto choose_port

if "%PORTINPUT%"==" " set "PORTINPUT="
if "%PORTINPUT%"=="" (
    echo.
    echo Please specify a port.
    goto choose_port
)

set "ISNUM=1"
for /f "delims=0123456789" %%c in ("%PORTINPUT%") do set "ISNUM=0"
if "!ISNUM!"=="1" (
    if !PORTINPUT! GEQ 1 if !PORTINPUT! LEQ !PORT_COUNT! (
        call set "PORT=%%PORT_%PORTINPUT%%%"
    ) else (
        echo.
        echo Number out of range, try again.
        goto choose_port
    )
) else (
    set "PORT=%PORTINPUT%"
)

echo Selected port: %PORT%

rem --------------------------------------------------------------
rem  Open PuTTY on the selected port
rem --------------------------------------------------------------
:OPEN
echo.
echo Opening terminal on %PORT% ...
start "" "%UTILS%\putty.exe" -serial %PORT% -sercfg 115200,8,n,1,N
rem start "" /max "%UTILS%\putty.exe" -serial %PORT% -sercfg 115200,8,n,1,N
