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
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

set -e

usage() {
    echo "Usage:"
    echo "------"
    echo "./build.sh build [all | x64 | x86]"
    echo
    echo "Default is \"build all\"."
}

if [ $# -gt 2 ]; then
    usage
    exit -1
fi

CMD=${1-build}
ARCH=${2-all}

if [ "$CMD" != "build" ]; then
    usage
    exit -1
fi

if [ "$ARCH" != "all" ] && [ "$ARCH" != "x64" ] && [ "$ARCH" != "x86" ]; then
    usage
    exit -1
fi

if [ -d src ]; then
    rm -rf src
fi

$WGET $SLEUTHKIT.tar.gz $URL
tar -xzf $SLEUTHKIT.tar.gz
rm -f $SLEUTHKIT.tar.gz
mv sleuthkit-$SLEUTHKIT src

patch -p1 < exfat_times.patch
cp tsk_incs.h src/tsk/
