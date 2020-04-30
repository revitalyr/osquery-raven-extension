@echo off

set ICU=icu4c-67.1-data-bin-l.zip
set ICU_URL=https://github.com/unicode-org/icu/releases/download/release-67-1/%ICU%

set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
set mypath=%~dp0
set path=%mypath%\..\bin-utils;%path%

mkdir data
pushd data
wget %ICU_URL%
unzip %ICU% icudt*.dat
del /F %ICU%
popd

exit /b 0

:cleanup
rmdir /S /Q data
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
