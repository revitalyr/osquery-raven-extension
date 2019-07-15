#!/bin/bash

URL=https://github.com/facebook/osquery.git
# 4.0.0
REV=2addb876023e670a732701408ebe4afd04956eda

WGET=
CWD=$(pwd)

if [[ -z $OS ]] || [[ "$OS" =~ "Windows" ]]; then
    OS=`uname`
fi

if [[ "$OS" == "Linux" ]]; then
    OS="linux"
    WGET='wget -q -O'
elif [[ "$OS" == "Darwin" ]]; then
    OS="macos"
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
    cp -rf ../tools/*       tools
    cp -rf ../mode/*        mode
    cp -rf ../osquery/*     osquery
    cp -rf ../specs/*       specs
    cp -rf ../third-party/* third-party
    pushd third-party/boost
    ./build.sh cleanup
    ./build.sh
    popd
    pushd third-party/tsk
    ./build.sh
    popd
    buck build @mode/$OS-x86_64/release //osquery:osqueryd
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
    exit -1
fi

if [ "$CMD" == "build" ]; then
    build_osquery
    exit -1
fi

if [ "$CMD" == "cleanup" ]; then
    cleanup
    exit -1
fi

