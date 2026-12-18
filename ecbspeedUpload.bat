@echo off
setlocal enabledelayedexpansion

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "UTILS=%ROOT%\utils"
set "BIN=%ROOT%\binary"
set "PORT="
set "BAUD=921600"

echo.
echo ========================================
echo           FLASH - ecbspeed
echo ========================================
echo.
echo   [1] ESP32    ^(serial port, .zip build^)
echo   [2] Pico 2 W ^(BOOTSEL drive, .uf2 build^)
echo.

:choose_board
set "BOARD="
set /p "BOARD=Your choice (1/2): "
if "%BOARD%"=="1" goto choose_port
if "%BOARD%"=="2" goto pico_upload
echo Invalid choice, try again.
goto choose_board

rem --------------------------------------------------------------
rem  1) Serial port selection (WMIC & Registre)
rem --------------------------------------------------------------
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
rem  2) List build archives (.zip) & pick one in a strict loop
rem --------------------------------------------------------------
echo.
echo Looking for build archives in %BIN%...
set "ZIP_COUNT=0"
for /f "delims=" %%Z in ('dir /b "%BIN%\*.zip" 2^>nul') do (
    set /a ZIP_COUNT+=1
    set "ZIP_!ZIP_COUNT!=%%Z"
)

if !ZIP_COUNT! EQU 0 (
    echo.
    echo ERROR: no .zip build found in %BIN%
    echo Put a build archive there ^(containing ecbspeed.ino.bootloader.bin /
    echo .partitions.bin / .bin^), or fix the BIN variable at the top of the script.
    echo.
    pause
    exit /b 1
)

echo Available builds:
for /l %%i in (1,1,!ZIP_COUNT!) do echo   [%%i] !ZIP_%%i!
echo.

:choose_zip
set "ZIPCHOICE="
if !ZIP_COUNT! EQU 1 (
    set "ZIPCHOICE=1"
    echo Only one build found, using it: !ZIP_1!
) else (
    set /p "ZIPCHOICE=Choose a build ^(1-!ZIP_COUNT!^): "
)

if "!ZIPCHOICE!"=="" goto choose_zip

set "ISNUM=1"
for /f "delims=0123456789" %%c in ("!ZIPCHOICE!") do set "ISNUM=0"
if "!ISNUM!"=="0" (
    echo.
    echo Invalid entry. Please enter a number between 1 and !ZIP_COUNT!.
    goto choose_zip
)

if !ZIPCHOICE! LSS 1 (
    echo.
    echo Choice out of range. Please enter a number between 1 and !ZIP_COUNT!.
    goto choose_zip
)
if !ZIPCHOICE! GTR !ZIP_COUNT! (
    echo.
    echo Choice out of range. Please enter a number between 1 and !ZIP_COUNT!.
    goto choose_zip
)

call set "ZIPNAME=%%ZIP_!ZIPCHOICE!%%"
set "ZIPFILE=%BIN%\%ZIPNAME%"

rem --- Auto-detect the target from the archive name ---
set "CHIP="
set "BOOT_ADDR="
echo "%ZIPNAME%" | findstr /I "PICO" >nul
if not errorlevel 1 (
    echo.
    echo Detected target: ESP32 Pico ^(from file name^)
    echo A Pico is flashed with a .uf2 file: restart this script and choose 2.
    echo.
    pause
    exit /b 1
)
echo "%ZIPNAME%" | findstr /I "C6" >nul
if not errorlevel 1 (
    set "CHIP=esp32c6"
    set "BOOT_ADDR=0x0000"
)
if not defined CHIP (
    echo "%ZIPNAME%" | findstr /I "WROOM" >nul
    if not errorlevel 1 (
        set "CHIP=esp32"
        set "BOOT_ADDR=0x1000"
    )
)

if not defined CHIP (
    echo.
    echo Could not detect the target from the file name: %ZIPNAME%
    echo Expected to find "C6", "WROOM" or "PICO" somewhere in the name.
    echo Please pick the target manually:
    echo   [1] ESP32-C6
    echo   [2] ESP32 WROOM ^(classic^)
    echo.
    :manual_target
    set "CHOICE="
    set /p "CHOICE=Your choice ^(1/2^): "
    if "%CHOICE%"=="1" (
        set "CHIP=esp32c6"
        set "BOOT_ADDR=0x0000"
    ) else if "%CHOICE%"=="2" (
        set "CHIP=esp32"
        set "BOOT_ADDR=0x1000"
    ) else (
        echo Invalid choice, try again.
        goto manual_target
    )
) else (
    echo.
    echo Detected target: %CHIP% ^(from file name %ZIPNAME%^)
)

echo.
set "ERASE_CHOICE="
set /p "ERASE_CHOICE=Erase flash before writing? (y/n): "

rem --------------------------------------------------------------
rem  3) Extract the build archive via tar.exe
rem --------------------------------------------------------------
set "EXTRACT_DIR=%TEMP%\ecbspeed_flash"
if exist "%EXTRACT_DIR%" rmdir /s /q "%EXTRACT_DIR%" >nul 2>&1
mkdir "%EXTRACT_DIR%"

echo.
echo Extracting %ZIPNAME% ...
tar -xf "%ZIPFILE%" -C "%EXTRACT_DIR%"
if errorlevel 1 (
    echo.
    echo ERROR: could not extract %ZIPNAME%
    pause
    exit /b 1
)

set "F_BOOT="
set "F_PART="
set "F_APP="
for /f "delims=" %%f in ('dir /s /b "%EXTRACT_DIR%\*bootloader*.bin" 2^>nul') do set "F_BOOT=%%f"
for /f "delims=" %%f in ('dir /s /b "%EXTRACT_DIR%\*partitions*.bin" 2^>nul') do set "F_PART=%%f"
for /f "delims=" %%f in ('dir /s /b "%EXTRACT_DIR%\ecbspeed.ino.bin" 2^>nul') do set "F_APP=%%f"

echo.
echo Files extracted from %ZIPNAME%:
echo ----------------------------------------
dir /s /b "%EXTRACT_DIR%\*.bin" 2>nul
echo ----------------------------------------
echo.

set "MISSING=0"
if not exist "%F_BOOT%" (
    echo   MISSING: bootloader .bin ^(expected a file matching *bootloader*.bin^)
    set "MISSING=1"
)
if not exist "%F_PART%" (
    echo   MISSING: partitions .bin ^(expected a file matching *partitions*.bin^)
    set "MISSING=1"
)
if not exist "%F_APP%" (
    echo   MISSING: ecbspeed.ino.bin
    set "MISSING=1"
)

if "%MISSING%"=="1" (
    echo.
    echo ERROR: at least one expected binary is missing inside %ZIPNAME%, see list above.
    echo.
    pause
    exit /b 1
)

echo      Target : %CHIP%
echo        Port : %PORT%
echo  Bootloader : %F_BOOT%  (@ %BOOT_ADDR%)
echo  Partitions : %F_PART%  (@ 0x8000)
echo  Firmware   : %F_APP%   (@ 0x10000)
echo Erase flash : %ERASE_CHOICE%
echo.

set "CONFIRM="
set /p "CONFIRM=Start flashing with these files? (y/n): "
if /i not "%CONFIRM%"=="y" (
    echo Cancelled.
    pause
    exit /b 0
)

if /i "%ERASE_CHOICE%"=="y" (
    echo.
    echo ========================================
    echo   Erasing flash %CHIP% / %PORT%
    echo ========================================
    echo.

    "%UTILS%\esptool.exe" --chip %CHIP% --port %PORT% erase_flash
    if errorlevel 1 (
        echo.
        echo ERROR while erasing.
        pause
        exit /b 1
    )
) else (
    echo.
    echo Skipping flash erase...
)

echo.
echo ========================================
echo   Writing flash %CHIP% / %PORT%
echo ========================================
echo.

"%UTILS%\esptool.exe" --chip %CHIP% --port %PORT% --baud %BAUD% write_flash ^
  %BOOT_ADDR% "%F_BOOT%" ^
  0x8000 "%F_PART%" ^
  0x10000 "%F_APP%"

if errorlevel 1 (
    echo.
    echo ERROR DURING UPLOAD.
    pause
    exit /b 1
)

echo.
echo ========================================
echo       FLASH OK on %PORT% (%CHIP%)
echo ========================================
echo.
pause
exit /b 0

rem --------------------------------------------------------------
rem  Pico 2 W: copy a .uf2 onto the BOOTSEL drive (no serial port,
rem  no esptool). The board reboots by itself after the copy.
rem --------------------------------------------------------------
:pico_upload
set "UF2_COUNT=0"
for /f "delims=" %%U in ('dir /b /o:n "%BIN%\*.uf2" 2^>nul') do (
    set /a UF2_COUNT+=1
    set "UF2_!UF2_COUNT!=%%U"
)
if !UF2_COUNT! EQU 0 (
    echo.
    echo ERROR: no .uf2 build found in %BIN%
    echo Run ecbspeedCompil.bat first ^(choice 3^).
    echo.
    pause
    exit /b 1
)

set "UF2NAME=!UF2_1!"
if !UF2_COUNT! EQU 1 goto pico_find

echo.
echo Available builds:
for /l %%i in (1,1,!UF2_COUNT!) do echo   [%%i] !UF2_%%i!
echo.
:pico_choose_uf2
set "UF2CHOICE="
set "UF2NAME="
set /p "UF2CHOICE=Choose a build (1-!UF2_COUNT!): "
if not defined UF2CHOICE goto pico_choose_uf2
call set "UF2NAME=%%UF2_!UF2CHOICE!%%"
if not defined UF2NAME goto pico_choose_uf2

:pico_find
rem The BOOTSEL drive is recognized by its INFO_UF2.TXT; RP2350 = Pico 2 / Pico 2 W
set "DRIVE="
for %%D in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do (
    if exist "%%D:\INFO_UF2.TXT" (
        findstr /C:"RP2350" "%%D:\INFO_UF2.TXT" >nul 2>&1
        if not errorlevel 1 set "DRIVE=%%D:"
    )
)
if defined DRIVE goto pico_confirm

echo.
echo No Pico 2 W in BOOTSEL mode found.
echo Unplug it, hold the BOOTSEL button, plug it back in, then release.
set "RETRY="
set /p "RETRY=Press Enter to search again, or Q to quit: "
if /i "%RETRY%"=="Q" goto pico_cancel
goto pico_find

:pico_confirm
echo.
echo    Target : Pico 2 W
echo     Drive : %DRIVE%
echo  Firmware : %BIN%\%UF2NAME%
for %%F in ("%BIN%\%UF2NAME%") do echo     Built : %%~tF
echo.
set "CONFIRM="
set /p "CONFIRM=Start copying this file? (y/n): "
if /i not "%CONFIRM%"=="y" goto pico_cancel

echo.
echo Copying %UF2NAME% to %DRIVE% ...
copy /b /y "%BIN%\%UF2NAME%" "%DRIVE%\" >nul
if errorlevel 1 (
    echo.
    echo ERROR DURING UPLOAD.
    pause
    exit /b 1
)
echo.
echo ========================================
echo   UF2 copied to %DRIVE% - the Pico reboots
echo ========================================
echo.
pause
exit /b 0

:pico_cancel
echo Cancelled.
pause
exit /b 0