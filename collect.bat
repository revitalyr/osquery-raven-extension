set mypath=%~dp0
set PATH=%mypath%\bin-utils;%PATH%

rmdir /S /Q build
mkdir build

copy /Y osquery\osquery_trunc\buck-out\release\gen\osquery\osqueryd.exe build\
copy /Y raven-extension\build\bin\Release\lightgrep_mem_extension.exe build\

copy /Y raven-extension\build\bin\Release\mlgrep.exe build\
upx -q -9 build\mlgrep.exe
