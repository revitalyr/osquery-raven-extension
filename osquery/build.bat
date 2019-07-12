@echo off
setlocal EnableDelayedExpansion

set URL=https://github.com/facebook/osquery.git
rem 4.0.0
set REV=2addb876023e670a732701408ebe4afd04956eda

set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
git clone %URL% -b master osquery_trunc

pushd osquery_trunc
git checkout %REV%

xcopy /Y /S ..\tools       tools
xcopy /Y /S ..\mode        mode
xcopy /Y /S ..\osquery     osquery
xcopy /Y /S ..\specs       specs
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
powershell.exe -NoProfile -ExecutionPolicy Bypass tools\generate_buck_config.ps1 -VsInstall '%VS160COMNTOOLS%\..\..\' -VcToolsVersion '14.21.27702' -Python3Path 'C:\Python36\python.exe' -BuckConfigRoot .\tools\buckconfigs\

buck build @mode/windows-x86_64/release //osquery:osqueryd
if %ERRORLEVEL% neq 0 (exit 1)

mkdir build
copy /Y buck-out\release\gen\osquery\osqueryd.exe build\
copy /Y third-party\liblightgrep\bins\mingw\x64\*.dll build\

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
