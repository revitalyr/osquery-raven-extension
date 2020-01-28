#!/bin/bash
BUILD=${1-Release}
echo "Configuring $BUILD"

# add
# -DADDRESS_SANITIZER=1 \
# to compile with address sanitizer option.

if [[ -n "$OSQUERY_TOOLCHAIN_SYSROOT" ]]; then
	CMAKE_CXX_COMPILER="${OSQUERY_TOOLCHAIN_SYSROOT}/usr/bin/clang++"
	CMAKE_FLAGS=-DCMAKE_SYSROOT="${OSQUERY_TOOLCHAIN_SYSROOT}"
else
	CMAKE_CXX_COMPILER="/usr/local/osquery/bin/clang++"
	CMAKE_FLAGS=-DCMAKE_CXX_FLAGS='-I/usr/local/osquery/Cellar/linux-headers/4.4.152/include'
fi

cmake \
    -DCMAKE_CXX_COMPILER="$CMAKE_CXX_COMPILER" \
    $CMAKE_FLAGS \
    -DCMAKE_BUILD_TYPE=$BUILD \
    $* \
    ..
