@echo off

set ICU=icu4c-64_2-src.tgz
set ICU_URL=https://nchc.dl.sourceforge.net/project/icu/ICU4C/64.2/%ICU%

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
set path=%mypath%\..\..\bin-utils;C:\Program Files\Git\cmd;%path%

wget %ICU_URL%
gzip -d -c %ICU% | tar -x
del /F /Q %ICU%

patch -p0 < static.patch

pushd icu\source\allinone
msbuild /p:Configuration=Release,Platform=x64 /m /target:common,i18n allinone.sln
msbuild /p:Configuration=Debug,Platform=x64 /m /target:common,i18n allinone.sln
IF %ERRORLEVEL% neq 0 (exit 1)
popd

exit /b 0

:cleanup
rmdir /S /Q icu
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
