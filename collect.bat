
rmdir /S /Q build
mkdir build

copy /Y osquery-3.3.2\osquery\build\windows10\osquery\Release\osqueryi.exe build\
copy /Y raven-extension\build\raven-extension\Release\lightgrep_mem_extension.exe build\
