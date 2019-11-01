#!/bin/bash
pushd build_RelWithDebInfo/bin
cp -f ../../../osquery-3.3.2/osquery/build/linux/osquery/osqueryi .
PATH=`pwd`:$PATH
./lightgrep_wrapper_tests --gtest_output=xml:sysinfo.xml
popd
