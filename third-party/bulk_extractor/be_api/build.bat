@echo off

set CMD=%1
if "%CMD%"=="" set CMD=build

set OK=false
for %%c in ("build", "cleanup", "usage") do if "%CMD%" == %%c set OK=true

if not "%OK%" == "true" goto usage

goto %CMD%

:build
@set path=..\..\bin-utils;%path%

if defined VS160COMNTOOLS (
call "%VS160COMNTOOLS%..\..\VC\Auxiliary\Build\vcvarsall.bat" x64)
if not defined VCINSTALLDIR (
  echo Error: No Visual Studio C++ environment found.
  echo Please run this script from a Visual Studio Command Prompt
  exit 1
)

msbuild /p:Configuration=Release,Platform=x64 /m be_api.vcxproj
IF %ERRORLEVEL% neq 0 (exit 1)
echo. && echo. && echo.

exit 0

:cleanup
rmdir /S /Q x64
exit /b 0

:usage
@echo Usage:
@echo ------
@echo "build.bat [build - by default | cleanup]"
@echo.
@echo Default is build.
