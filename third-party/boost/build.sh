#!/bin/bash

BOOST=boost_1_70_0
URL=https://nchc.dl.sourceforge.net/project/boost/boost/1.70.0/$BOOST.tar.bz2

BUILD_ARGS_GENERIC='architecture=x86'
WGET=

LIBRARIES='--with-chrono --with-context --with-coroutine --with-filesystem --with-regex --with-system --with-thread --with-locale --with-program_options'
BUILD_ARGS_STATIC='link=static'
BOOTSTRAP_FLAGS='--without-icu'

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
    WGET='wget'
    BOOTSTRAP_FLAGS+=' --with-toolset=cc'
    BUILDARGS_GENERIC+=' toolset=clang'
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -k -L -O'
    BUILD_ARGS_GENERIC+=' boost.locale.icu=off'
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

if [[ "$CMD" == "cleanup" ]]; then
    rm -rf boost $BOOST $BOOST.tar.bz2* lib/$OS
    exit 0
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

    CC=/usr/local/osquery/bin/clang CFLAGS="-I /usr/local/osquery/Cellar/linux-headers/4.4.152" ./bootstrap.sh $BOOTSTRAP_FLAGS
    ./bjam --disable-icu --user-config=user-config.jam boost.locale.icu=off $CROSS_BUILD_FLAGS $LIBRARIES $BUILD_ARGS $visibility $fpic address-model=$addressmodel stage $1
    popd

    mkdir -p lib/$OS/x$2
    mv $BOOST/stage/lib/lib* lib/$OS/x$2/
}

BUILD_ARGS="$BUILD_ARGS_STATIC $BUILD_ARGS_GENERIC"
echo Building static boost: $BUILD_ARGS

build_boost release 64 static_release

cp -r $BOOST/boost .
rm -rf $BOOST $BOOST.tar.bz2*
