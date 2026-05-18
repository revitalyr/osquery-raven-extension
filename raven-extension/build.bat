@echo off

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

mkdir build
pushd build

cmake ..
IF %ERRORLEVEL% neq 0 (exit 1)

msbuild /p:Configuration=Debug,Platform=x64 /m lightgrep_mem_extension.sln
IF %ERRORLEVEL% neq 0 (exit 1)

msbuild /p:Configuration=Release,Platform=x64 /m lightgrep_mem_extension.sln
IF %ERRORLEVEL% neq 0 (exit 1)

msbuild /p:Configuration=RelWithDebInfo,Platform=x64 /m lightgrep_mem_extension.sln
IF %ERRORLEVEL% neq 0 (exit 1)

exit /b 0

:cleanup
rmdir /S /Q build
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
