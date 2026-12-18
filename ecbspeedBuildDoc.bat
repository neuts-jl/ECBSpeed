@echo off
setlocal EnableDelayedExpansion

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

set "DOC_DIR=%ROOT%\docs"
set "OUT_FILE=%DOC_DIR%\files.js"

if not exist "%DOC_DIR%" (
    echo ERROR: Folder "%DOC_DIR%" does not exist.
    pause
    exit /b 1
)

echo Building %OUT_FILE% ...

REM Write JS header with warning comment
> "%OUT_FILE%" echo // Not modified manually, created by ecbspeedBuildDoc.bat
>> "%OUT_FILE%" echo const MD_FILES = [

REM Loop over sorted .md files inside docs folder
for /f "delims=" %%F in ('dir /b /a-d /o:n "%DOC_DIR%\*.md" 2^>nul') do (
    >> "%OUT_FILE%" echo     '%%F',
)

REM Write JS array footer
>> "%OUT_FILE%" echo ];

echo.
echo ========================================
echo   Generated %OUT_FILE% successfully.
echo ========================================
echo.
type "%OUT_FILE%"
echo.
pause
exit /b 0