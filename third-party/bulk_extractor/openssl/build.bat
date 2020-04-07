@echo off

set CMD=%1
if "%CMD%"=="" (goto build)
if not "%CMD%"=="build" (
if not "%CMD%"=="cleanup" (goto usage))

if "%CMD%"=="build" (goto build)
if "%CMD%"=="cleanup" (goto cleanup)

:build
set OPENSSL=openssl-1.0.2u
set URL=https://www.openssl.org/source/old/1.0.2/%OPENSSL%.tar.gz

@set path=..\..\..\bin-utils;C:\Perl64\bin;%path%

for %%X in (Perl.exe) do (set FOUND=%%~$PATH:X)
if not defined FOUND (
   goto PERL_NOTFOUND
)
perl -v | findstr ActiveState
if errorlevel 1 (
   echo Wrong PERL.EXE found, please install ActiveState Perl
   echo and correct PATH environment variable.
   goto PERL_NOTFOUND
)

goto PERL_OK

:PERL_NOTFOUND
echo =========================================================
echo ! You will need ActiveState Perl. You can download it   !
echo ! from http://www.activestate.com/ActivePerl.           !
echo =========================================================
exit 1

:PERL_OK

wget --no-check-certificate %URL%
IF %ERRORLEVEL% neq 0 (exit -1)
gzip -d %OPENSSL%.tar.gz
IF %ERRORLEVEL% neq 0 (exit -1)
tar -xf %OPENSSL%.tar
IF %ERRORLEVEL% neq 0 (exit -1)

if defined VS160COMNTOOLS (
call "%VS160COMNTOOLS%..\..\VC\Auxiliary\Build\vcvarsall.bat" x64)
if not defined VCINSTALLDIR (
  echo Error: No Visual Studio 2019 C++ environment found.
  echo Please run this script from a Visual Studio Command Prompt
  exit 1
)

pushd %OPENSSL%

rem WIN64 static release
perl Configure no-shared VC-WIN64A
call ms\do_win64a
IF %ERRORLEVEL% neq 0 (exit 1)
nmake clean
nmake -f ms\nt.mak
IF %ERRORLEVEL% neq 0 (exit 1)
mkdir ..\lib\win\StaticRelease\x64
move /Y out32\*.lib ..\lib\win\StaticRelease\x64\

mkdir ..\include\openssl
copy /Y inc32\openssl ..\include\openssl
IF %ERRORLEVEL% neq 0 (exit 1)

popd

del /Q %OPENSSL%.tar
rmdir /S /Q %OPENSSL%

exit /b 0

:cleanup
rmdir /S /Q lib include
exit /b 0

:usage
echo Usage:
echo ------
echo "build.bat [build - by default | cleanup]"
echo.
echo Default is build.
