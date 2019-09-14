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

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    WGET='wget -q -O'
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -k -L -O'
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
    cmake -DCMAKE_CXX_COMPILER="/usr/local/osquery/bin/clang++" -DCMAKE_C_COMPILER="/usr/local/osquery/bin/clang" -DCMAKE_CXX_FLAGS="-fPIC -I/usr/local/osquery/Cellar/linux-headers/4.4.152/include -I/usr/local/osquery/Cellar/libcpp/6.0.0_201/include/c++/v1 -I/usr/local/osquery/Cellar/gcc/5.4.0_202/include/c++/5.4.0/x86_64-unknown-linux-gnu -std=c++14 -stdlib=libc++ -L/usr/local/osquery/lib"  -DCMAKE_CFLAGS="-I/usr/local/osquery/Cellar/linux-headers/4.4.152/include -fPIC" ..
    cmake --build . --target gtest
    popd
    popd
}

build_gtest

