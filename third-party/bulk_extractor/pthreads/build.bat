@echo off

set NAME=pthreads-w32-2-9-1-release
set EXT=tar.gz
set URL=ftp://sourceware.org/pub/pthreads-win32/%NAME%.%EXT%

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
set path=%mypath%\..\..\..\bin-utils;%path%

wget %URL%
gzip -d -c %NAME%.%EXT% | tar -x
del /F /Q %NAME%.%EXT%
move %NAME% pthreads
copy /Y config.h pthreads\
mkdir include
copy /Y pthreads\*.h include
del include\config.h

msbuild /p:Configuration=Release,Platform=x64 /m pthread.vcxproj
IF %ERRORLEVEL% neq 0 (exit 1)

exit /b 0

:cleanup
rmdir /S /Q pthreads x64 include
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
