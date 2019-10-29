#!/bin/bash

VER=1.2.11
URL=http://archive.ubuntu.com/ubuntu/pool/main/z/zlib/zlib_$VER.dfsg.orig.tar.xz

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

CFLAGS="-fPIC"

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    WGET='wget -q -O'
    CC="/usr/local/osquery/bin/clang"
    CFLAGS=" -I/usr/local/osquery/Cellar/linux-headers/4.4.152/include"
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -k -L -o'
    CC="$(whereis clang)"
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

if [[ "$CMD" == "cleanup" ]]; then
    rm -rf zlib zlib-$VER zlib_$VER*
    exit 0
fi

download() {
    local url=$1
    local fn=${2:-${1##*/}}
    $WGET $fn $url
}

set -e
download $URL zlib.tar.xz
tar -xJf zlib.tar.xz
mv zlib-$VER zlib
rm -rf zlib.tar.xz

build() {
    pushd zlib
    CC="$CC" CFLAGS="$CFLAGS" \
        ./configure --static --64
    make -j4
    popd
}

build

