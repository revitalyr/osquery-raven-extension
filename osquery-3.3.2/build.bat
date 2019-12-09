@echo off
set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
set URL=https://github.com/facebook/osquery.git
rem 3.3.2
set COMMIT=5188ce5288abe0e323b8e8bd364f452134a62d00

set mypath=%~dp0
set path=%mypath%\..\bin-utils;C:\Program Files\Git\cmd;%path%

for %%X in (git.exe) do (set FOUND=%%~$PATH:X)
if not defined FOUND (
   echo ======================================================
   echo ! You will need Git for Windows. You can download it !
   echo ! from https://git-scm.com/download/win.             !
   echo ======================================================
   exit 1
)

net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Administrative permissions required.
  exit /b 1
)

if defined VS160COMNTOOLS (
call "%VS160COMNTOOLS%..\..\VC\Auxiliary\Build\vcvarsall.bat" x64)
if not defined VCINSTALLDIR (
  echo Error: No Visual Studio C++ environment found.
  echo Please run this script from a Visual Studio Command Prompt
  exit 1
)

git clone -b master %URL% osquery
IF %ERRORLEVEL% neq 0 (exit -1)

pushd osquery
git checkout %COMMIT%
dos2unix ..\patches\*.patch
patch -p1 < ..\patches\VirtualTableContent.include.patch
patch -p1 < ..\patches\VirtualTableContent.patch
patch -p1 < ..\patches\provision.ps1.patch
patch -p1 < ..\patches\osquery_utils.ps1.patch
patch -p1 < ..\patches\flags_boost.patch
patch -p1 < ..\patches\regexp.patch
patch -p1 < ..\patches\impl_thrift.cpp.patch
set SKIP_TESTS_RUN=1
cmd /c tools\make-win64-dev-env.bat
IF %ERRORLEVEL% neq 0 (exit -1)
popd

cmd /c tsk.bat
IF %ERRORLEVEL% neq 0 (exit -1)

cmd /c choco_boost.bat
IF %ERRORLEVEL% neq 0 (exit -1)

mkdir osquery\build\windows10
pushd osquery\build\windows10
cmake ../../ -G "Visual Studio 16 2019" -A x64 -T v142
msbuild /p:Configuration=Release,Platform=x64 /m /target:libosquery,shell OSQUERY.sln
msbuild /p:Configuration=RelWithDebInfo,Platform=x64 /m /target:libosquery,shell OSQUERY.sln
popd

exit /b 0

:cleanup
rmdir /S /Q osquery
pushd deps\tsk
cmd /c build.bat cleanup
popd
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
