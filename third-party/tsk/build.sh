#!/bin/bash

SLEUTHKIT=sleuthkit-4.5.0
URL=https://codeload.github.com/sleuthkit/sleuthkit/tar.gz/$SLEUTHKIT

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
    echo "./build.sh build [all | x64] or cleanup"
    echo
    echo "Default is \"build all\"."
}

if [ $# -gt 2 ]; then
    usage
    exit -1
fi

CMD=${1-build}
ARCH=${2-all}

if [ "$CMD" != "build" ] && [ "$CMD" != "cleanup" ]; then
    usage
    exit -1
fi

if [ "$ARCH" != "all" ] && [ "$ARCH" != "x64" ]; then
    usage
    exit -1
fi

if [[ "$CMD" == "cleanup" ]]; then
    rm -rf src
    exit 0
fi

if [ -d src ]; then
    rm -rf src *.tar.gz
fi

$WGET $SLEUTHKIT.tar.gz $URL
tar -xzf $SLEUTHKIT.tar.gz
rm -f $SLEUTHKIT.tar.gz
mv sleuthkit-$SLEUTHKIT src

patch -p1 < exfat_times.patch
patch -p1 < c4703.patch
cp tsk_incs.h src/tsk/

if [[ -n "$FETCH_ONLY" ]]; then
    exit 0
fi

CFLAGS64="-fPIC"
CPPFLAGS64="$CFLAGS64"
CFLAGS86="-m32"
CPPFLAGS86="$CFLAGS86"
LDFLAGS86="-m32"

build_sleuthkit() {
    pushd src
    autoreconf -fi

    # x64 build
    if [[ "$ARCH" == "all" || "$ARCH" == "x64" ]]; then
        CXX="$CXX64" CC="$CC64" CFLAGS="$CFLAGS64" CPPFLAGS="$CPPFLAGS64" LDFLAGS="$LDFLAGS64" \
         ./configure --enable-static --disable-shared --without-afflib --without-libewf $HOST64
        pushd tsk
        make -j4
        popd
    fi

    popd
}

PATH_BACKUP=$PATH

build_sleuthkit release
