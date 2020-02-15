#!/bin/bash

URL=https://github.com/osquery/osquery.git
# 4.1.2
REV=551d548b478f416bbfadaa0a0450c05873d2a9f6

WGET=
CWD=$(pwd)

if [[ -z $OS ]] || [[ "$OS" =~ "Windows" ]]; then
    OS=`uname`
fi

if [[ "$OS" == "Linux" ]]; then
    OS="linux"
    WGET='wget -q -O'
    OSQUERY_HEADER_FOLDER="#header-mode-symlink-tree-only,headers"
elif [[ "$OS" == "Darwin" ]]; then
    OS="macosx"
    WGET='curl -s -0 -L -o'
    OSQUERY_HEADER_FOLDER="#header-mode-symlink-tree-with-header-map,headers"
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
    patch -p1 < ../issue6107.patch
    patch -p1 < ../tables.patch
    cp -rf ../tools/*       tools
    cp -rf ../mode/*        mode
    cp -rf ../osquery/*     osquery
#    cp -rf ../specs/*       specs
    cp -rf ../third-party/* third-party
    pushd third-party/boost
    ./build.sh cleanup
    ./build.sh
    popd
    pushd third-party/tsk
    ./build.sh
    popd
    if [[ "$OS" == "macosx" ]]; then
        buck build @mode/macos-x86_64/release //osquery:osqueryd
    else
        buck build @mode/linux-x86_64/release //osquery:osqueryd
    fi
    # collect libs and includes
    pushd buck-out/release/gen
    mkdir .lib
    find osquery/ plugins/ specs/ -iname '*.a' -exec mv -i {} .lib/ \;
    mv "./third-party/sqlite/sqlite#$OS-x86_64,static/libsqlite.a" .lib/
    mv "./third-party/tsk/tsk#$OS-x86_64,static/libtsk.a" .lib/
    mkdir .include
    cp -r "osquery/core/plugins/plugins$OSQUERY_HEADER_FOLDER/osquery" ./.include/
    cp -r "osquery/utils/system/system_utils#headers,$OS-x86_64/osquery" ./.include/
    cp -r "osquery/logger/logger$OSQUERY_HEADER_FOLDER/osquery" ./.include/
    popd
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
    exit 0
fi

if [ "$CMD" == "build" ]; then
    build_osquery
    exit 0
fi

if [ "$CMD" == "cleanup" ]; then
    cleanup
    exit 0
fi

