#!/bin/bash
BUILD=${1-Release}
# add
# -DADDRESS_SANITIZER=1 \
# to compile with address sanitizer option.
cmake \
    -DCMAKE_CXX_COMPILER="/usr/local/osquery/bin/clang++" \
    -DCMAKE_CXX_FLAGS="-I/usr/local/osquery/Cellar/linux-headers/4.4.152/include" \
    -DCMAKE_BUILD_TYPE=$BUILD \
    ..
