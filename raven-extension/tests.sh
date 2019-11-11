#!/bin/bash
pushd build_RelWithDebInfo/bin
OS=`uname -s`
if [ "$OS" == "Linux" ]; then
    OS=${OS,,}
fi
cp -f ../../../osquery-3.3.2/osquery/build/${OS}/osquery/osqueryi .
PATH=`pwd`:$PATH
./lightgrep_wrapper_tests --gtest_output=xml:sysinfo.xml
popd
