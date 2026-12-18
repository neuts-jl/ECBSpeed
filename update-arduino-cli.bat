@echo off
setlocal

set UTILS=F:\c\Applications\2026\ecbspeed\utils

echo.
echo ========================================
echo   Mise a jour de arduino-cli
echo ========================================
echo.

if not exist "%UTILS%" mkdir "%UTILS%"

echo Telechargement de la derniere version...
powershell -Command "iwr -useb https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | bash" 2>nul || (
    powershell -Command "[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; $script = Invoke-WebRequest -Uri 'https://raw.githubusercontent.com/arduino/arduino-cli/master/install.ps1' -UseBasicParsing; Invoke-Expression $script.Content"
)

if exist "bin\arduino-cli.exe" (
    move /Y "bin\arduino-cli.exe" "%UTILS%\arduino-cli.exe" >nul
    rmdir /S /Q "bin"
    echo.
    echo Mise a jour reussie dans %UTILS% !
) else (
    echo.
    echo Utilisation du telechargement direct de la derniere release GitHub...
    powershell -Command "[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; $json = Invoke-RestMethod -Uri 'https://api.github.com/repos/arduino/arduino-cli/releases/latest'; $asset = $json.assets | Where-Object { $_.name -like '*Windows_64bit.zip' }; Invoke-WebRequest -Uri $asset.browser_download_url -OutFile '%UTILS%\cli.zip'; Expand-Archive -Path '%UTILS%\cli.zip' -DestinationPath '%UTILS%' -Force; Remove-Item '%UTILS%\cli.zip'"
)

echo.
echo Version installee :
"%UTILS%\arduino-cli.exe" version

echo.
echo ========================================
pause   