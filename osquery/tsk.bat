pushd deps\tsk
cmd /c build.bat
popd

mkdir osquery\third-party\tsk\src
xcopy /Y /S /E deps\tsk\src\* osquery\third-party\tsk\src

pushd osquery\third-party\tsk\src
patch -p1 < ..\..\..\..\patches\tsk-warnings.patch
popd

pushd osquery
patch -p1 < ..\patches\osquery_libtsk.patch
patch -p1 < ..\patches\boost.patch
patch -p1 < ..\patches\carver_using_libtsk.patch
patch -p1 < ..\patches\build.ps1.patch
patch -p1 < ..\patches\carver_tests.patch
popd