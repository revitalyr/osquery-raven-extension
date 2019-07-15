@echo off

set GTEST=googletest-release-1.8.1
set GTEST_URL=https://codeload.github.com/google/googletest/tar.gz/release-1.8.1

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

wget -O %GTEST%.tar.gz %GTEST_URL%
gzip -d -c %GTEST%.tar.gz | tar -x
move %GTEST% googletest
del /F /Q %GTEST%.tar.gz
del /F /Q pax_global_header

mkdir googletest\googletest\msvc\2019
pushd googletest\googletest\msvc\2019
copy ..\2010\* .
copy /Y ..\..\..\..\gtest.vcxproj .
msbuild /p:Configuration=Debug,Platform=x64 /m /target:gtest gtest.sln
IF %ERRORLEVEL% neq 0 (exit 1)
msbuild /p:Configuration=Release,Platform=x64 /m /target:gtest gtest.sln
IF %ERRORLEVEL% neq 0 (exit 1)
popd


exit /b 0

:cleanup
rmdir /S /Q googletest
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
