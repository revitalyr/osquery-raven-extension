#!/bin/bash

GTEST=googletest-release-1.8.1
GTEST_URL=https://codeload.github.com/google/googletest/tar.gz/release-1.8.1

if [[ -z $OS ]]; then
    OS=`uname`
fi

usage() {
    echo "Usage:"
    echo "------"
    echo "./build.sh build | cleanup"
    echo
    echo "Default is \"build\"."
}

if [[ $# -gt 1 ]]; then
    usage
    exit -1
fi

CMD=${1-build}

if [ "$CMD" != "build" ] && [ "$CMD" != "cleanup" ]; then
    usage
    exit -1
fi

CXX="$(whereis clang++)"
CXXFLAGS="-fPIC -std=c++14 -stdlib=libc++"

OSQUERY_TOOLCHAIN_SYSROOT=${OSQUERY_TOOLCHAIN_SYSROOT-/usr/local/osquery-toolchain}
if [[ -e "$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++" ]]; then
  CXX="$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++"
  CXXFLAGS+=" --sysroot=${OSQUERY_TOOLCHAIN_SYSROOT}"
fi

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    WGET='wget -q -O'
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -k -L -o'
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

if [[ "$CMD" == "cleanup" ]]; then
    rm -rf $GTEST.tar.gz $GTEST googletest
    exit 0
fi

download() {
    local url=$1
    local fn=${2:-${1##*/}}
    $WGET $fn $url
}

set -e
download $GTEST_URL $GTEST.tar.gz
tar -xzf $GTEST.tar.gz
mv $GTEST googletest
rm -rf $GTEST.tar.gz

build_gtest() {
    pushd googletest
    mkdir build
    pushd build
    cmake -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_CXX_FLAGS="$CXXFLAGS" ..
    cmake --build . --target gtest
    popd
    popd
}

build_gtest

