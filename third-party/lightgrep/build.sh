#!/bin/bash

COMMIT=3eed03a5b6698a09f5d08e2b686d9d03d96fa4c2
URL=https://github.com/strozfriedberg/liblightgrep.git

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

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

if [[ "$CMD" == "cleanup" ]]; then
    rm -rf lightgrep build $LIGHTGREP $LIGHTGREP.tar.gz
    exit 0
fi

if [[ "$OS" == "lin" ]]; then
    OSQUERY_TOOLCHAIN_SYSROOT=${OSQUERY_TOOLCHAIN_SYSROOT-/usr/local/osquery-toolchain}
    if [[ -e "$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++" ]]; then
        CXX="$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++"
        CXXFLAGS+=" --sysroot=${OSQUERY_TOOLCHAIN_SYSROOT}"
    fi
    BISON_EXECUTABLE="/usr/bin/bison"
elif [[ "$OS" == "mac" ]]; then
    # We need to use Bison from homebrew because the ones provided by
    # Xcode are not compatible
    bison_executable_path="/usr/local/opt/bison/bin/bison"

    if [[ -e "${bison_executable_path}" ]]; then
        BISON_EXECUTABLE="${bison_executable_path}"
    fi

    if [[ -z BISON_EXECUTABLE ]]; then
        echo "Bison required from homebrew; you can install them with: brew install bison"
    fi
fi

set -e
git clone -b master ${URL} lightgrep

pushd lightgrep
git checkout ${COMMIT}
patch -p1 < ../vectorfamily.patch
popd

build_lightgrep() {
    mkdir build
    pushd build
    cmake -DBISON_EXECUTABLE="${BISON_EXECUTABLE}" -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_CXX_FLAGS="$CXXFLAGS" ..
    cmake --build .
    popd
}

build_lightgrep
