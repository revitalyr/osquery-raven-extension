@echo off
Setlocal EnableDelayedExpansion
set back=%cd%
set DIRS=

FOR /D %%i in ("%1%\*") DO (
    cd "%%i"
    if exist "include" (
        set dir=%%i
        set dir=!dir:\=/!
        set DIRS=!DIRS!;!dir!/include
    )
)

rem manually add special subdir
set DIRS=!DIRS!;%1%/numeric/conversion/include

cd %back%
echo %DIRS%