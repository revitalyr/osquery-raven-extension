#!/bin/bash

BOOST=boost_1_72_0
URL=https://nchc.dl.sourceforge.net/project/boost/boost/1.72.0/$BOOST.tar.bz2

BUILD_ARGS_GENERIC='architecture=x86'
WGET=

LIBRARIES='--with-chrono --with-context --with-coroutine --with-filesystem --with-regex --with-system --with-thread --with-locale --with-program_options --with-iostreams --with-exception --layout=system'
BUILD_ARGS_STATIC='link=static'

BOOTSTRAP='./bootstrap.sh --without-icu'

if [[ -z $OS ]] || [[ "$OS" =~ "Windows" ]]; then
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

if [[ "$OS" == "Linux" || "$OS" == "Darwin" ]]; then
    BUILD_ARGS_STATIC+=' toolset=clang cxxflags="-stdlib=libc++"'
    BOOTSTRAP+=' --with-toolset=clang'
fi

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    WGET='wget'
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -k -L -O'
    BUILD_ARGS_GENERIC+=' boost.locale.icu=off cxxstd=14'
elif [[ "$OS" =~ "MINGW" ]] || [[ "$OS" =~ "MSYS" ]]; then
    OS="mingw"
    WGET='wget -q'
    if [[ `uname` = "Linux" ]]; then
        CROSS_BUILD=1
        BUILD_ARGS_GENERIC+=' define=BOOST_LOG_WITHOUT_EVENT_LOG threadapi=win32'
    fi
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

if [ "$CMD" == "cleanup" ]; then
    rm -rf boost
    rm -rf lib/$OS
    echo "cleaned."
    exit 0
fi

if [[ "$CMD" != "build" ]]; then
    usage
    exit -1
fi

set -e

if ( [[ -d lib/$OS ]] ); then
    echo "Already builded. Cleanup to rebuild from scratch."
    exit 0
fi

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

    sh $BOOTSTRAP
    ./b2 $LIBRARIES $BUILD_ARGS $visibility $fpic address-model=$addressmodel stage $1
    popd

    mkdir -p lib/$OS/x$2
    mv $BOOST/stage/lib/lib* lib/$OS/x$2
}

BUILD_ARGS="$BUILD_ARGS_STATIC $BUILD_ARGS_GENERIC"
echo Building boost: $BUILD_ARGS

#build_boost debug 64 static_debug
build_boost release 64 static_release

cp -f BUCK.nix BUCK
if [[ "$OS" == "mac" ]]; then
    sed -i '' 's/lin/mac/g' BUCK
fi

mv $BOOST/boost .

rm -rf $BOOST $BOOST.tar.bz2*
