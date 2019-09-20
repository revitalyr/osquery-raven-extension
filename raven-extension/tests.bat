pushd build\lightgrep-wrapper\tests\RelWithDebInfo
copy /Y ..\..\RelWithDebInfo\lightgrep_wrapper.dll .
copy /Y ..\..\..\raven-extension\RelWithDebInfo\lightgrep_mem_extension.exe .
copy /Y ..\..\..\memkeeper\RelWithDebInfo\memkeeper.exe .
copy /Y ..\..\..\..\..\osquery-3.3.2\osquery\build\windows10\osquery\RelWithDebInfo\osqueryi.exe .
set PATH=%~dp0;%PATH%
lightgrep_wrapper_tests.exe --gtest_output=xml:sysinfo.xml
popd