#!/bin/bash
pushd build_RelWithDebInfo/bin
OS=`uname -s`
if [ "$OS" == "Linux" ]; then
    OS=${OS,,}
fi
cp -f ../../../osquery/osquery_trunc/buck-out/release/gen/osquery/osqueryd osqueryi
PATH=`pwd`:$PATH
./lightgrep_wrapper_tests --gtest_output=xml:tests.xml
popd
