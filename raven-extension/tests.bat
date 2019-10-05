pushd build\bin\RelWithDebInfo
copy /Y ..\..\..\..\osquery-3.3.2\osquery\build\windows10\osquery\RelWithDebInfo\osqueryi.exe .
set PATH=%cd%;%PATH%
lightgrep_wrapper_tests.exe --gtest_output=xml:sysinfo.xml
popd