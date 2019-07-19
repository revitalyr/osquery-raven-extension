pushd x64\Debug
@set PATH=..\..\..\third-party\icu\icu\bin64\;%PATH%
lightgrep-wrapper-msvc.exe --gtest_output=xml:sysinfo.xml
popd