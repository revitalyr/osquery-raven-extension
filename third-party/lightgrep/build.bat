@echo off

set COMMIT=3eed03a5b6698a09f5d08e2b686d9d03d96fa4c2
set URL=https://github.com/strozfriedberg/liblightgrep.git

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

git clone -b master %URL% lightgrep
IF %ERRORLEVEL% neq 0 (exit -1)

pushd lightgrep
git checkout %COMMIT%

patch -p1 < ../vectorfamily.patch
IF %ERRORLEVEL% neq 0 (exit 1)

pushd src\lib
bison -o re_grammar.cpp re_grammar.ypp
IF %ERRORLEVEL% neq 0 (exit 1)
popd
popd

msbuild /p:Configuration=Debug,Platform=x64 /m lightgrep.sln
IF %ERRORLEVEL% neq 0 (exit 1)
msbuild /p:Configuration=Release,Platform=x64 /m lightgrep.sln
IF %ERRORLEVEL% neq 0 (exit 1)
msbuild /p:Configuration=MinSizeRel,Platform=x64 /m lightgrep.sln
IF %ERRORLEVEL% neq 0 (exit 1)
msbuild /p:Configuration=RelWithDebInfo,Platform=x64 /m lightgrep.sln
IF %ERRORLEVEL% neq 0 (exit 1)

exit /b 0

:cleanup
rmdir /S /Q lightgrep x64 x86
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
