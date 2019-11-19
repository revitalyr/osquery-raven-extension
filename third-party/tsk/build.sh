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

if [[ -n "$FETCH_ONLY" ]]; then
    exit 0
fi

prebuild_32bit() {
    if [[ "$OS" == "mingw" ]] && ! [[ $CROSS_BUILD ]]; then
        export PATH=/mingw32/bin:$PATH
    fi
}

postbuild_32bit() {
    if [[ "$OS" == "mingw" ]] && ! [[ $CROSS_BUILD ]]; then
        export PATH=$PATH_BACKUP
    fi
}

if [[ $CROSS_BUILD ]]; then
    CXX64="x86_64-w64-mingw32-g++"
    CC64="x86_64-w64-mingw32-gcc"
    CXX86="i686-w64-mingw32-g++"
    CC86="i686-w64-mingw32-gcc"
    CFLAGS64="-I/usr/share/mingw-w64/include"
    CFLAGS86="-I/usr/i686-w64-mingw32/include"
    CPPFLAGS64="$CFLAGS64 -I$CWD/../disk_scanner/libregex"
    CPPFLAGS86="$CFLAGS86 -I$CWD/../disk_scanner/libregex"
    LDFLAGS64="-L$CWD/../disk_scanner/bulk_extractor_bins/$OS/x64 -lregex"
    LDFLAGS86="-L$CWD/../disk_scanner/bulk_extractor_bins/$OS/x86 -lregex"
    HOST64="--host=x86_64-w64-mingw32"
    HOST86="--host=i686-w64-mingw32"
else
    if [[ "$OS" == "mingw" ]]; then
        CFLAGS64="-fPIC"
        CFLAGS86="-m32"
        CPPFLAGS64="$CFLAGS64 -I$CWD/../disk_scanner/libregex"
        CPPFLAGS86="$CFLAGS86 -I$CWD/../disk_scanner/libregex"
        LDFLAGS64="-L$CWD/../disk_scanner/bulk_extractor_bins/$OS/x64 -lregex"
        LDFLAGS86="-m32 -L$CWD/../disk_scanner/bulk_extractor_bins/$OS/x86 -lregex"
    else
        CFLAGS64="-fPIC"
        CPPFLAGS64="$CFLAGS64"
        CFLAGS86="-m32"
        CPPFLAGS86="$CFLAGS86"
        LDFLAGS86="-m32"
    fi
fi

build_sleuthkit() {
    pushd src
    autoreconf -fi

    # x64 build
    if [[ "$ARCH" == "all" || "$ARCH" == "x64" ]]; then
        CXX="$CXX64" CC="$CC64" CFLAGS="$CFLAGS64" CPPFLAGS="$CPPFLAGS64" LDFLAGS="$LDFLAGS64" \
         ./configure --enable-static --disable-shared --without-afflib --without-libewf $HOST64
        cd tsk
        make -j4
        cd ..
        if [ ! -d ../../../bins/$OS/$1/x64 ]; then
            mkdir ../../../bins/$OS/$1/x64
        fi
        mv tsk/\.libs/libtsk.a ../../../bins/$OS/$1/x64
        make clean
    fi

    # x86 build
    if [[ "$ARCH" == "all" || "$ARCH" == "x86" ]] && [[ "$OS" != "mac" ]]; then
        prebuild_32bit
        CXX="$CXX86" CC="$CC86" CFLAGS="$CFLAGS86" CPPFLAGS="$CPPFLAGS86" LDFLAGS="$LDFLAGS86" ./configure --enable-static --disable-shared --without-afflib --without-libewf $HOST86
        cd tsk
        make -j4
        cd ..
        postbuild_32bit
        if [ ! -d ../../../bins/$OS/$1/x86 ]; then
            mkdir ../../../bins/$OS/$1/x86
        fi
        mv tsk/.libs/libtsk.a ../../../bins/$OS/$1/x86
    fi

    popd
}

PATH_BACKUP=$PATH

build_sleuthkit release
