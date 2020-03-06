#!/bin/bash
BUILD=${1-Release}
echo "Configuring $BUILD"

CMAKE_CXX_COMPILER="clang++"

# add
# -DADDRESS_SANITIZER=1 \
# to compile with address sanitizer option.

OSQUERY_TOOLCHAIN_SYSROOT=${OSQUERY_TOOLCHAIN_SYSROOT-/usr/local/osquery-toolchain}

if [[ -e "$OSQUERY_TOOLCHAIN_SYSROOT" ]]; then
    echo "Using clang++ toolchain: $OSQUERY_TOOLCHAIN_SYSROOT"
	CMAKE_CXX_COMPILER="${OSQUERY_TOOLCHAIN_SYSROOT}/usr/bin/clang++"
    CMAKE_CXX_FLAGS="--sysroot=$OSQUERY_TOOLCHAIN_SYSROOT"
elif [ -d "/usr/local/osquery" ]; then
    echo "Using osquery clang++"
	CMAKE_CXX_COMPILER="/usr/local/osquery/bin/clang++"
	CMAKE_FLAGS=-DCMAKE_CXX_FLAGS='-I/usr/local/osquery/Cellar/linux-headers/4.4.152/include'
else
    echo "Using default system clang++"
fi

cmake \
    -DCMAKE_CXX_COMPILER="$CMAKE_CXX_COMPILER" \
    -DCMAKE_CXX_FLAGS="$CMAKE_CXX_FLAGS" \
    -DCMAKE_BUILD_TYPE=$BUILD \
    $* \
    ..
