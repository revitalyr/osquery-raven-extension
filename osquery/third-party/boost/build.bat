@echo off

set CMD=%1
if "%CMD%"=="" set CMD=build

set OK=false
for %%c in ("build", "cleanup", "usage") do if "%CMD%" == %%c set OK=true

if not "%OK%" == "true" goto usage

goto %CMD%

:build
set BOOST=boost_1_70_0
set URL=https://nchc.dl.sourceforge.net/project/boost/boost/1.70.0/%BOOST%.tar.gz

set mypath=%~dp0
set path=%mypath%\..\..\..\..\bin-utils;C:\Program Files\Git\cmd;%path%

if exist %BOOST% goto build_boost

powershell -Command "Invoke-WebRequest %URL% -OutFile boost.tar.gz"
if not exist boost.tar.gz (exit 1)
gzip -d boost.tar.gz
tar -xf boost.tar

:build_boost
if defined VS160COMNTOOLS (
call "%VS160COMNTOOLS%..\..\VC\Auxiliary\Build\vcvarsall.bat" x64)
if not defined VCINSTALLDIR (
  echo Error: No Visual Studio C++ environment found.
  echo Please run this script from a Visual Studio Command Prompt
  exit 1
)

rmdir /S /Q %TEMP%\%BOOST%
move %BOOST% %TEMP%
pushd %TEMP%\%BOOST%

if NOT exist b2.exe call bootstrap
if %ERRORLEVEL% neq 0 (exit 1)

set LIBRARIES=--with-chrono --with-context --with-coroutine --with-filesystem --with-regex --with-system --with-thread --with-locale --with-iostreams
set SETTINGS=--layout=tagged --ignore-site-config boost.locale.icu=off threading=multi link=static runtime-link=static optimization=space variant=release define=BOOST_CONFIG_SUPPRESS_OUTDATED_MESSAGE
set USE_SETTINGS=%SETTINGS%
call :compile x64 release
move /Y boost %~dp0
mkdir %~dp0\lib\win\x64
move /Y stage\lib\*.* %~dp0\lib\win\x64\

popd

del /Q boost.tar
rmdir /S /Q %TEMP%\%BOOST%

exit /b 0

:cleanup
rmdir /S /Q boost lib
exit /b 0

:compile
setlocal
set ARCH=%1
set CONF=%2
set CONFDIR=%3
if [%CONFDIR%] == [] (set CONFDIR=%2)
if "x86"=="%ARCH%" (set BITNESS=32) else (set BITNESS=64)
call "%VS160COMNTOOLS%..\..\VC\Auxiliary\Build\vcvarsall.bat" %ARCH%
b2 %LIBRARIES% %USE_SETTINGS% address-model=%BITNESS% stage %CONF%
if %ERRORLEVEL% neq 0 (exit 1)
endlocal
exit /b 0

:usage
@echo Usage:
@echo ------
@echo "build.bat [build - by default | cleanup]"
@echo.
@echo Default is build.
