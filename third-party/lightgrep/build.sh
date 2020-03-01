#!/bin/bash

LIGHTGREP=liblightgrep-1.4
LIGHTGREP_URL=https://github.com/jonstewart/liblightgrep/archive/v1.4.tar.gz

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
CWD=$(pwd)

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
    rm -rf lightgrep build $LIGHTGREP $LIGHTGREP.tar.gz
    exit 0
fi

download() {
    local url=$1
    local fn=${2:-${1##*/}}
    $WGET $fn $url
}

set -e
download $LIGHTGREP_URL $LIGHTGREP.tar.gz
tar -xzf $LIGHTGREP.tar.gz
rm $LIGHTGREP.tar.gz
mv $LIGHTGREP lightgrep

build_lightgrep() {
    mkdir build
    pushd build
    cmake -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_CXX_FLAGS="$CXXFLAGS" ..
    cmake --build .
    popd
}

build_lightgrep
