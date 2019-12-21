#!/bin/bash

URL=https://github.com/facebook/osquery.git
# 3.3.2
COMMIT=5188ce5288abe0e323b8e8bd364f452134a62d00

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
elif [[ "$OS" =~ "MINGW" ]]; then
    OS="mingw"
    WGET='wget -q -O'
    if [[ `uname` = "Linux" ]]; then
        CROSS_BUILD=1
    fi
    if [[ -x "PWD" ]]; then
        CWD=$(PWD)
    fi
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

set -e

usage() {
    echo "Usage:"
    echo "------"
    echo "./build.sh build [all | x64 | x86]"
    echo
    echo "Default is \"build all\"."
}

if [ $# -gt 2 ]; then
    usage
    exit -1
fi

CMD=${1-build}
ARCH=${2-all}

if [ "$CMD" != "build" ]; then
    usage
    exit -1
fi

if [ "$ARCH" != "all" ] && [ "$ARCH" != "x64" ] && [ "$ARCH" != "x86" ]; then
    usage
    exit -1
fi

git clone -b master $URL osquery

add_tsk() {
    pushd ../deps/tsk
    ./build.sh
    popd
    mkdir -p third-party/tsk/src
    cp -rf ../deps/tsk/src/* third-party/tsk/src

    pushd third-party/tsk/src
    patch -p1 < ../../../../patches/tsk-warnings.patch
    popd

    patch -p1 < ../patches/VirtualTableContent.include.patch
    patch -p1 < ../patches/VirtualTableContent.patch
    patch -p1 < ../patches/osquery_libtsk.patch
    patch -p1 < ../patches/boost.patch
    patch -p1 < ../patches/carver_using_libtsk.patch
    patch -p1 < ../patches/carver_tests.patch
    patch -p1 < ../patches/impl_thrift.cpp.patch
}

build_osquery() {
    pushd osquery
    git checkout $COMMIT
    patch -p1 < ../patches/boost.patch
    make sysprep
    add_tsk
    make deps
    make
    popd
}

build_osquery
