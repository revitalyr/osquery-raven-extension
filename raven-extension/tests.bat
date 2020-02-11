pushd build\bin\RelWithDebInfo
copy /Y ..\..\..\..\osquery\osquery_trunc\buck-out\release\gen\osquery\osqueryd.exe osqueryi.exe
set PATH=%cd%;%PATH%
lightgrep_wrapper_tests.exe --gtest_output=xml:tests.xml
popd
