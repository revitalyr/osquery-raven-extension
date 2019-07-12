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

@set path=..\..\..\bin-utils;%path%

if exist src exit 0

wget --no-check-certificate -O %SLEUTHKIT%.tar.gz %URL%
IF %ERRORLEVEL% neq 0 (exit /b 1)
if not exist %SLEUTHKIT%.tar.gz (exit /b 1)

gzip -d %SLEUTHKIT%.tar.gz
tar -xf %SLEUTHKIT%.tar sleuthkit-%SLEUTHKIT%/tsk
mkdir src
move sleuthkit-%SLEUTHKIT%\tsk src\
rmdir /S /Q sleuthkit-%SLEUTHKIT%
del /Q %SLEUTHKIT%.tar

dos2unix exfat_times.patch
patch -p1 < exfat_times.patch
copy tsk_incs.h src\tsk\

exit /b 0

:cleanup
rmdir /S /Q src
exit /b 0

:usage
@echo Usage:
@echo ------
@echo "build.bat [build - by default | cleanup]"
@echo.
@echo Default is build.
