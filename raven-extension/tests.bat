pushd build\bin\Debug
copy /Y ..\..\..\..\osquery\osquery_trunc\build\osquery\Release\osqueryd.exe osqueryi.exe
set PATH=%cd%;%PATH%
lightgrep_wrapper_tests.exe --gtest_output=xml:tests.xml
popd
