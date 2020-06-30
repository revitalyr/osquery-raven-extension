@echo off
setlocal EnableDelayedExpansion

set URL=https://github.com/osquery/osquery.git
rem 4.3.0
set REV=e5f9a8dd7a8ba8a69a3ab4f93b6842efa4788c33

set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
set mypath=%~dp0
set path=%mypath%\..\bin-utils;C:\Program Files\Git\cmd;%path%

git clone %URL% -b master osquery_trunc

pushd osquery_trunc
git checkout %REV%
dos2unix %mypath%\patches\*.patch
patch -p1 < %mypath%\patches\extend-and-build-boost-icu-tsk.patch
patch -p1 < %mypath%\patches\tables.patch
patch -p1 < %mypath%\patches\rem_lexical_cast.patch
patch -p1 < %mypath%\patches\build-tsk-windows.patch
patch -p1 < %mypath%\patches\thrift-squelch-output.patch

mkdir build
pushd build
cmake -G "Visual Studio 16 2019" -A x64 ..

rem patch tsk
pushd ..\libraries\cmake\source\sleuthkit
patch -p1 < %mypath%\patches\tsk_c4703.patch
patch -p1 < %mypath%\patches\tsk_exfat_times.patch
popd

cmake --build . --config Release -j10

rem collect libs
pushd osquery
mkdir .lib\Release
for /r . %%i in (*.lib) do (echo y | move %%~i .lib\Release)
popd

popd
popd

exit /b 0

:cleanup
rmdir /S /Q osquery_trunc
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
