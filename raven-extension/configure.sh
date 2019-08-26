#!/bin/bash
cmake \
    -DCMAKE_CXX_COMPILER="`pwd`/../../osquery-3.3.2/usr/local/osquery/bin/clang++" \
    -DCMAKE_CXX_FLAGS="-I`pwd`/../../osquery-3.3.2/usr/local/osquery/Cellar/linux-headers/4.4.152/include" \
    ..
