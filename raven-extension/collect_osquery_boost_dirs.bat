@echo off
Setlocal EnableDelayedExpansion
set back=%cd%
set DIRS=

FOR /D %%i in ("%1%\*") DO (
    cd "%%i"
    if exist "include" (
        set dir=%%i
        set dir=!dir:\=/!
        echo | set /p=!dir!/include;
    )
)

rem manually add special subdir
set dir=%1%\numeric\conversion\include;
set dir=!dir:\=/!
echo | set /p=!dir!

cd %back%
