@echo off

set NAME=zlib-1.2.11
set EXT=tar.gz
set URL=http://www.zlib.net/%NAME%.%EXT%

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
set path=%mypath%\..\..\bin-utils;%path%

wget %URL%
gzip -d -c %NAME%.%EXT% | tar -x
patch zlib-1.2.11\\contrib\\vstudio\\vc14\\zlibstat.vcxproj zlibstat-vcxproj.patch
del /F /Q %NAME%.%EXT%
move %NAME% zlib

pushd zlib\contrib\masmx64
cmd /c bld_ml64.bat
IF %ERRORLEVEL% neq 0 (exit 1)
popd

pushd zlib\contrib\vstudio\vc14
msbuild /p:Configuration=Release,Platform=x64 /m zlibstat.vcxproj
IF %ERRORLEVEL% neq 0 (exit 1)
popd

exit /b 0

:cleanup
rmdir /S /Q zlib
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
