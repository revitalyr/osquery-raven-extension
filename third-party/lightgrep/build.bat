@echo off

set LIGHTGREP=strozfriedberg-liblightgrep-3eed03a
set LIGHTGREP_URL=https://codeload.github.com/strozfriedberg/liblightgrep/legacy.tar.gz/master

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

wget -O %LIGHTGREP%.tar.gz %LIGHTGREP_URL%
gzip -d -c %LIGHTGREP%.tar.gz | tar -x
move %LIGHTGREP% lightgrep
del /F /Q %LIGHTGREP%.tar.gz
del /F /Q pax_global_header

pushd lightgrep\src\lib
bison -o re_grammar.cpp re_grammar.ypp
IF %ERRORLEVEL% neq 0 (exit 1)
popd

msbuild /p:Configuration=Debug,Platform=x64 /m lightgrep.sln
IF %ERRORLEVEL% neq 0 (exit 1)
msbuild /p:Configuration=Release,Platform=x64 /m lightgrep.sln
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
