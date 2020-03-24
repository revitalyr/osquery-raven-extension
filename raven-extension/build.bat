@echo off

set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
mkdir build
pushd build
cmake ..
IF %ERRORLEVEL% neq 0 (exit 1)
cmake --build . --config Debug
cmake --build . --config Release
cmake --build . --config RelWithDebInfo
IF %ERRORLEVEL% neq 0 (exit 1)
echo. && echo. && echo.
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
