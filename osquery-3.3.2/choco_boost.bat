@echo off

net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Administrative permissions required.
  exit /b 1
)

if exist C:\ProgramData\chocolatey\lib\boost-msvc14\local\lib\libboost_locale-mt-s-x64.lib (
	echo Done.
	exit 0
)

choco list -l boost-msvc14 | findstr "boost-msvc14 1.70.0-r1"
if %errorlevel% == 0 (
	choco uninstall boost-msvc14
)

set CURDIR=%~dp0

if not exist osquery\build\chocolatey\boost-msvc14\boost_1_70_0\osquery-choco\boost-msvc14.1.70.0-r1.nupkg (
    mkdir C:\temp
	mklink /D C:\temp\osquery %CURDIR%osquery
    pushd C:\temp\osquery
	powershell "& "".\tools\provision\chocolatey\boost-msvc14.ps1"""
	popd
    rmdir /Q C:\temp\osquery
)

pushd osquery\build\chocolatey\boost-msvc14\boost_1_70_0\osquery-choco
choco install -s . .\boost-msvc14.1.70.0-r1.nupkg
popd
