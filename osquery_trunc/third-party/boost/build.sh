#!/bin/bash

BOOST=boost_1_70_0
URL=https://nchc.dl.sourceforge.net/project/boost/boost/1.70.0/$BOOST.tar.bz2

BUILD_ARGS_GENERIC='architecture=x86'
WGET=

LIBRARIES='--with-chrono --with-context --with-coroutine --with-filesystem --with-regex --with-system --with-thread --with-locale --layout=system'
BUILD_ARGS_STATIC='link=static toolset=clang cxxflags="-stdlib=libc++"'

if [[ -z $OS ]] || [[ "$OS" =~ "Windows" ]]; then
    OS=`uname`
fi

usage() {
    echo "Usage:"
    echo "------"
    echo "./build.sh build [all | x64 | x86]"
    echo
    echo "Default is \"build all\"."
}

if [[ $# -gt 2 ]]; then
    usage
    exit -1
fi

CMD=${1-build}
ARCH=${2-all}

if [[ "$CMD" != "build" ]]; then
    usage
    exit -1
fi

if [[ "$ARCH" != "all" ]] && [[ "$ARCH" != "x64" ]] && [[ "$ARCH" != "x86" ]]; then
    usage
    exit -1
fi

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    WGET='wget'
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -k -L -O'
    BUILD_ARGS_GENERIC+=' boost.locale.icu=off cxxstd=14'
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

set -e
$WGET $URL
tar -xjf $BOOST.tar.bz2

build_boost() {
    pushd $BOOST
    local PATH_BACKUP
    local addressmodel=64
    local fpic=""
    if [[ $2 -eq 64 ]]; then
        fpic="cxxflags=-fPIC"
    fi
    if [[ $2 -eq 86 ]]; then
        addressmodel=32
    fi
    local confdir=$1
    if [[ ! -z $3 ]]; then
        confdir=$3
    fi
    if [[ "$OS" == "mac" ]] && [[ "$confdir" =~ "static" ]]; then
        visibility="cxxflags=-fvisibility=hidden"
    fi

    ./bootstrap.sh --without-icu --with-toolset=clang
    ./bjam $LIBRARIES $BUILD_ARGS $visibility $fpic address-model=$addressmodel stage $1
    popd

    mkdir -p lib
    mv $BOOST/stage/lib/lib* lib/
    mv BUCK.nix BUCK
}

BUILD_ARGS="$BUILD_ARGS_STATIC $BUILD_ARGS_GENERIC"
echo Building boost: $BUILD_ARGS

if [[ "$ARCH" == "all" || "$ARCH" == "x64" ]]; then
#    build_boost debug 64 static_debug
    build_boost release 64 static_release
fi

cp -r $BOOST/boost .

rm -rf $BOOST $BOOST.tar.bz2*
