@echo off
setlocal

set UTILS=F:\c\Applications\2026\ecbspeed\utils
set URL=https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json

echo 1/4 - Initialisation du fichier de configuration...
"%UTILS%\arduino-cli.exe" config init --overwrite

echo 2/4 - Configuration de l'URL du depot Pico...
"%UTILS%\arduino-cli.exe" config set board_manager.additional_urls "%URL%"

if errorlevel 1 (
    echo.
    echo Erreur lors de la configuration de l'URL.
    pause
    exit /b 1
)

echo 3/4 - Mise a jour de l'index des cartes...
"%UTILS%\arduino-cli.exe" core update-index

if errorlevel 1 (
    echo.
    echo Erreur lors de la mise a jour de l'index.
    pause
    exit /b 1
)

echo 4/4 - Installation du coeur rp2040...
"%UTILS%\arduino-cli.exe" core install rp2040:rp2040

if errorlevel 1 (
    echo.
    echo Erreur lors de l'installation du coeur rp2040.
    pause
    exit /b 1
)

echo.
echo ========================================
echo Installation terminee avec succes !
echo ========================================
pause