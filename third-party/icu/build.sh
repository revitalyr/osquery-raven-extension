#!/bin/bash

ICU=icu4c-64_2-src.tgz
ICU_URL=http://download.icu-project.org/files/icu4c/64.2/$ICU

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
    CC="clang"
    CXX="clang++"
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -k -L -O'
    CC="$(whereis clang)"
    CXX="$(whereis clang++)"
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

if [[ "$CMD" == "cleanup" ]]; then
    rm -rf $ICU icu
    exit 0
fi

set -e
$WGET $ICU_URL
tar -xzf $ICU
rm $ICU

build_icu() {
    pushd icu/source
    rm -rf linux_build
    mkdir linux_build
    pushd linux_build
     CC="$CC" \
     CXX="$CXX" \
     CXXFLAGS="-fPIC -std=c++14 -stdlib=libc++" \
    ../configure --enable-static --disable-shared --with-data-packaging=static --disable-tests --disable-samples --disable-tools
    make -j4 || true
    mv stubdata/libicudata.a lib/
    popd
    popd
}

build_icu

