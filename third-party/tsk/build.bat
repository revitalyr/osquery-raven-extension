@echo off

set CMD=%1
if "%CMD%"=="" set CMD=build

set OK=false
for %%c in ("build", "cleanup", "usage") do if "%CMD%" == %%c set OK=true

if not "%OK%" == "true" goto usage

goto %CMD%

:build
set SLEUTHKIT=sleuthkit-4.5.0
set URL=https://codeload.github.com/sleuthkit/sleuthkit/tar.gz/%SLEUTHKIT%

@set path=..\bin-utils;%path%

if defined VS160COMNTOOLS (
call "%VS160COMNTOOLS%..\..\VC\Auxiliary\Build\vcvarsall.bat" x64)
if not defined VCINSTALLDIR (
  echo Error: No Visual Studio C++ environment found.
  echo Please run this script from a Visual Studio Command Prompt
  exit 1
)

if exist src rmdir /S /Q src

wget --no-check-certificate -O %SLEUTHKIT%.tar.gz %URL%
IF %ERRORLEVEL% neq 0 (exit /b 1)
if not exist %SLEUTHKIT%.tar.gz (exit /b 1)

gzip -d %SLEUTHKIT%.tar.gz
tar -xf %SLEUTHKIT%.tar sleuthkit-%SLEUTHKIT%/tsk
mkdir src
move sleuthkit-%SLEUTHKIT%\tsk src\
rmdir /S /Q sleuthkit-%SLEUTHKIT%
del /Q %SLEUTHKIT%.tar

patch -p1 < exfat_times.patch
patch -p1 < c4703.patch
copy tsk_incs.h src\tsk\

if defined FETCH_ONLY (
  exit /b 0
)

rem msbuild /p:Configuration=Debug,Platform=x64 /m libtsk.vcxproj
rem IF %ERRORLEVEL% neq 0 (exit 1)
rem echo. && echo. && echo.

msbuild /p:Configuration=Release,Platform=x64 /m libtsk.vcxproj
IF %ERRORLEVEL% neq 0 (exit 1)
echo. && echo. && echo.

exit 0

:cleanup
rmdir /S /Q src x64
exit /b 0

:usage
@echo Usage:
@echo ------
@echo "build.bat [build - by default | cleanup]"
@echo.
@echo Default is build.
