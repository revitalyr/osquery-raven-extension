
rmdir /S /Q build
mkdir build

copy /Y osquery-3.3.2\osquery\build\windows10\osquery\Release\osqueryd.exe build\
copy /Y raven-extension\x64\Release\raven-extension.exe build\
copy /Y third-party\icu\icu\bin64\*.dll build\
