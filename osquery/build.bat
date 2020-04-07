@echo off
setlocal EnableDelayedExpansion

set URL=https://github.com/osquery/osquery.git
rem 4.2.0
set REV=4743cb94207023f76e2b4c3cd702f550d496d585

set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
set mypath=%~dp0
set path=%mypath%\..\bin-utils;C:\Program Files\Git\cmd;%path%

git clone %URL% -b master osquery_trunc

pushd osquery_trunc
git checkout %REV%
dos2unix ..\*.patch
patch -p1 < ..\issue6107.patch
patch -p1 < ..\tables.patch
patch -p1 < ..\rem_lexical_cast.patch

xcopy /Y /S ..\tools       tools
xcopy /Y /S ..\mode        mode
xcopy /Y /S ..\osquery     osquery
xcopy /Y /S ..\third-party third-party

pushd third-party\boost
cmd /c build.bat
if %ERRORLEVEL% neq 0 (exit 1)
popd

pushd third-party\tsk
cmd /c build.bat
if %ERRORLEVEL% neq 0 (exit 1)
popd

mkdir tools\buckconfigs\windows-x86_64\toolchain
powershell.exe -NoProfile -ExecutionPolicy Bypass tools\generate_buck_config.ps1 -VsInstall '%VS160COMNTOOLS%\..\..\' -VcToolsVersion '' -Python3Path 'C:\Python36\python.exe' -BuckConfigRoot .\tools\buckconfigs\
if %ERRORLEVEL% neq 0 (exit 1)

buck build @mode/windows-x86_64/release //osquery:osqueryd
if %ERRORLEVEL% neq 0 (exit 1)

rem collect libs and includes
pushd buck-out\release\gen
mkdir .lib
find osquery plugins specs third-party/sqlite third-party/tsk -iname *[.]lib -exec mv -i {} .lib ;
mkdir .include
xcopy /S /E /H "osquery\core\plugins\plugins#header-mode-symlink-tree-only,headers" .include
xcopy /S /E /H  "osquery/utils/system/system_utils#headers,windows-x86_64" .include
xcopy /S /E /H  "osquery/logger/logger#header-mode-symlink-tree-only,headers" .include
popd

popd

exit /b 0

:cleanup
rmdir /S /Q osquery_trunc
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
