@echo off

set CMD=%1
if "%CMD%"=="" set CMD=build

set OK=false
for %%c in ("build", "cleanup") do if "%CMD%" == %%c set OK=true

if not "%OK%" == "true" goto usage

goto %CMD%

:build
setlocal enableDelayedExpansion
for %%x in (icu gtest lightgrep tsk bulk_extractor\be_api bulk_extractor) do (
	pushd %%x
	if exist build_all.bat (
		cmd /c build_all.bat
	) else (
		cmd /c build.bat
	)
	if !ERRORLEVEL! neq 0 (
		echo Error occured while building "%%x"
		exit 1
	)
	popd
)
exit /b 0

:cleanup
for %%x in (icu gtest lightgrep tsk bulk_extractor\be_api bulk_extractor) do (
	pushd %%x
	if exist build_all.bat (
		cmd /c build_all.bat cleanup
	) else (
		cmd /c build.bat cleanup
	)
	popd
)
exit /b 0

:usage
@echo Usage:
@echo ------
@echo "build.bat [build - by default | cleanup]"
@echo.
@echo Default is build.
