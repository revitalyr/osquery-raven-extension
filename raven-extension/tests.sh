#!/bin/bash
pushd build/lightgrep-wrapper/tests
cp -f ../liblightgrep_wrapper.so .
cp -f ../../raven-extension/lightgrep_mem_extension .
cp -f ../../memkeeper/memkeeper .
cp -f ../../../../osquery-3.3.2/osquery/build/linux/osquery/osqueryi .
PATH=`pwd`:$PATH
./lightgrep_wrapper_tests --gtest_output=xml:sysinfo.xml
popd
