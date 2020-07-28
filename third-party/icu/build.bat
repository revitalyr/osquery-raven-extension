@echo off

set ICU=icu4c-64_2-src.zip
set ICU_URL=https://github.com/unicode-org/icu/releases/download/release-64-2/%ICU%

set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
set mypath=%~dp0
set path=%mypath%\..\..\bin-utils;%path%

wget %ICU_URL%
unzip %ICU% icu/source/data/in/icudt*.dat
del /F %ICU%

exit /b 0

:cleanup
del /F icu*.zip
rmdir /S /Q icu
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
