@echo off
setlocal EnableDelayedExpansion

set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
git clone https://github.com/facebook/osquery.git -b experimental osquery_trunc

pushd osquery_trunc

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

pushd tools
if defined VS160COMNTOOLS (
   set "VS_INSTALL_LOCATION=%VS160COMNTOOLS%\..\..\"
)
rem else use vswhere
powershell.exe -NoProfile -ExecutionPolicy Bypass .\generate_buck_config.ps1
popd

buck build @mode/windows-x86_64/release //osquery:osqueryd
if %ERRORLEVEL% neq 0 (exit 1)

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
