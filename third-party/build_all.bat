@echo off

set CMD=%1
if "%CMD%"=="" set CMD=build

set OK=false
for %%c in ("build", "cleanup") do if "%CMD%" == %%c set OK=true

if not "%OK%" == "true" goto usage

goto %CMD%

:build
setlocal enableDelayedExpansion
rem own boost disabled while using osquery v3.3.2 (using choco boost)
for %%x in (icu gtest lightgrep) do (
	pushd %%x
	cmd /c build.bat
	if !ERRORLEVEL! neq 0 (
		echo Error occured while building "%%x"
		exit 1
	)
	popd
)
exit /b 0

:cleanup
rem own boost disabled while using osquery v3.3.2 (using choco boost)
for %%x in (icu gtest lightgrep) do (
	pushd %%x
	cmd /c build.bat cleanup
	popd
)
exit /b 0

:usage
@echo Usage:
@echo ------
@echo "build.bat [build - by default | cleanup]"
@echo.
@echo Default is build.
