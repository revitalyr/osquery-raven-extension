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

CXXFLAGS="-fPIC -std=c++14 -stdlib=libc++ -I$CWD/../../osquery/osquery_trunc/third-party/boost"

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    WGET='wget -q -O'
    CXX="clang++"
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -k -L -o'
    CXX="$(whereis clang++)"
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

if [[ "$CMD" == "cleanup" ]]; then
    rm -rf lightgrep $LIGHTGREP $LIGHTGREP.tar.gz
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

export PATH="/usr/local/opt/bison/bin:$PATH"

build_lightgrep() {
    pushd lightgrep
    sh bootstrap.sh
     CXX="$CXX" \
     CXXFLAGS="$CXXFLAGS" \
     ICU_CFLAGS="-I$CWD/../icu/icu/source/common" \
     ICU_LIBS="$CWD/../icu/icu/source/linux_build/lib/libicuuc.a $CWD/../icu/icu/source/linux_build/lib/libicudata.a" \
    ./configure --enable-static --disable-shared \
        --with-boost-libdir=$CWD/../../osquery/osquery_trunc/third-party/boost/lib/lin/x64 && \
    make src/lib/liblightgrep.la
    popd
}

build_lightgrep

