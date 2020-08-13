@echo off

rem master
set COMMIT=7365bba77910775047c2b349a6533e0da5e5bd80
set URL=https://github.com/GerHobbelt/libtre.git

set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
if defined VS160COMNTOOLS (
call "%VS160COMNTOOLS%..\..\VC\Auxiliary\Build\vcvarsall.bat" x64)
if not defined VCINSTALLDIR (
  echo Error: No Visual Studio 2019 C++ environment found.
  echo Please run this script from a Visual Studio Command Prompt
  exit 1
)

set mypath=%~dp0
set path=%mypath%\..\..\..\bin-utils;C:\Program Files\Git\cmd;%path%

git clone -b master %URL% libtre
IF %ERRORLEVEL% neq 0 (exit -1)

pushd libtre
git checkout %COMMIT%
popd

copy /Y config.h libtre\win32\
msbuild /p:Configuration=Release,Platform=x64 /m libtre_lib.vcxproj
IF %ERRORLEVEL% neq 0 (exit 1)

mkdir include\tre
copy libtre\lib\*.h include\tre

exit /b 0

:cleanup
rmdir /S /Q libtre x64 include
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
