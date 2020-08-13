#!/bin/bash

URL=https://github.com/osquery/osquery.git
# 4.4.0
REV=4734cd44f4749db4f00d9f9ec3093e3bf191f69c

WGET=
CWD=$(pwd)

if [[ -z $OS ]] || [[ "$OS" =~ "Windows" ]]; then
    OS=`uname`
fi

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    WGET='wget -q -O'
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -0 -L -o'
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

set -e

usage() {
    echo "Usage:"
    echo "------"
    echo "./build.sh build | cleanup"
    echo
    echo "Default is \"build\"."
}

build_osquery() {
    rm -rf osquery_trunc
    git clone $URL -b master osquery_trunc
    pushd osquery_trunc
    git checkout $REV
    patch -p1 < ../patches/tables.patch
    patch -p1 < ../patches/extend-and-build-boost-icu-tsk.patch
    #patch -p1 < ../patches/set_flag.patch
    mkdir build
    pushd build
    if [[ "$OS" == "lin" ]]; then
        cmake -DOSQUERY_TOOLCHAIN_SYSROOT=/usr/local/osquery-toolchain ..
    else
        cmake -DCMAKE_OSX_DEPLOYMENT_TARGET=10.11 ..
    fi
    cmake --build . -j4
    popd
    popd
}

cleanup() {
    rm -rf osquery_trunc
}

if [ $# -gt 1 ]; then
    usage
    exit -1
fi

CMD=${1-build}

if [ "$CMD" != "build" ] && [ "$CMD" != "cleanup" ]; then
    usage
    exit 0
fi

if [ "$CMD" == "build" ]; then
    build_osquery
    exit 0
fi

if [ "$CMD" == "cleanup" ]; then
    cleanup
    exit 0
fi

