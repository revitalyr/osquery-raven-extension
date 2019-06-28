@echo off

set mypath=%~dp0
set path=%mypath%\..\..\..\..\bin-utils;C:\Program Files\Git\cmd;%path%

git clone https://github.com/sleuthkit/sleuthkit.git sleuthkit
pushd sleuthkit
rem 4.6.6
git checkout 83edeb5394d1d3159b9e6c145f24f1047fb6aec9 
patch -p1 < ..\tsk_os.h.patch
move /Y tsk ..
popd
rmdir /S /Q sleuthkit


