@echo off

set NAME=bulk_extractor-1.5.5
set EXT=tar.gz
set URL=http://downloads.digitalcorpora.org/downloads/bulk_extractor/%NAME%.%EXT%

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
del /F /Q %NAME%.%EXT%
move %NAME% bulk_extractor

pushd bulk_extractor

wget https://github.com/lexxmark/winflexbison/releases/download/v2.5.22/win_flex_bison-2.5.22.zip
unzip win_flex_bison-2.5.22.zip -d win_flex
del /F win_flex_bison-2.5.22.zip

.\win_flex\win_flex.exe -R --wincompat -o src/scan_accts.cpp src/scan_accts.flex 
.\win_flex\win_flex.exe -R --wincompat -o src/scan_base16.cpp src/scan_base16.flex
.\win_flex\win_flex.exe -R --wincompat -o src/scan_email.cpp src/scan_email.flex
.\win_flex\win_flex.exe -R --wincompat -o src/scan_gps.cpp src/scan_gps.flex

copy /Y ..\config.h .

for /f %%f in ('dir /b ..\bulk_extractor_patches') do (
	patch -p1 < ..\bulk_extractor_patches\%%f
)

patch -p1 < ../be_wincompat.patch
IF %ERRORLEVEL% neq 0 (exit 1)

popd

msbuild /p:Configuration=Release,Platform=x64 /m bulk_extractor.vcxproj
IF %ERRORLEVEL% neq 0 (exit 1)

exit /b 0

:cleanup
rmdir /S /Q bulk_extractor x64
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
