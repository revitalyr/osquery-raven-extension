#!/bin/bash
pushd build_RelWithDebInfo/bin
cp -f ../lightgrep-wrapper/liblightgrep_wrapper.so .
cp -f ../../../osquery-3.3.2/osquery/build/`uname -s`/osquery/osqueryi .
PATH=`pwd`:$PATH
./lightgrep_wrapper_tests --gtest_output=xml:sysinfo.xml
popd
