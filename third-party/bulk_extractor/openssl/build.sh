#!/bin/bash

OPENSSL=openssl-1.0.2m
#URL=https://www.openssl.org/source/old/1.1.0/$OPENSSL.tar.gz
URL=https://www.openssl.org/source/$OPENSSL.tar.gz

build_linux() {
    local config=$1
    local ext=$2
    local confname=release

    # x64 build
    if [[ "$ARCH" == "all" || "$ARCH" == "x64" ]]; then
        pushd $OPENSSL
        ./config $config -fPIC
        make clean
        make -s build_libs
        popd
        mkdir -p lib/lin/$confname/x64
        mv $OPENSSL/lib*.$ext* lib/lin/$confname/x64/
    fi

    # x86 build
    if [[ "$ARCH" == "all" || "$ARCH" == "x86" ]]; then
        pushd $OPENSSL
        setarch i386 ./config $config -m32
        make clean
        make -s build_libs
        popd
        mkdir -p lib/lin/$confname/x86
        mv $OPENSSL/lib*.$ext* lib/lin/$confname/x86/
    fi
}

build_macosx() {
    local config=$1
    local ext=$2
    local confname=release

    # x64 build
    if [[ "$ARCH" == "all" || "$ARCH" == "x64" ]]; then
        pushd $OPENSSL >/dev/null
        ./Configure $config no-asm -fPIC darwin64-x86_64-cc 2>&1 >/dev/null
        make clean
        make -s build_libs 2>&1 >/dev/null
        popd >/dev/null
        mkdir -p lib/mac/$confname/x64/
        mv $OPENSSL/lib*.$ext lib/mac/$confname/x64/
        pushd lib/mac/$confname/x64
        if [[ "$ext" == "dylib" ]]; then
            # fix dylibs
            install_name_tool -id @executable_path/libcrypto.dylib libcrypto.1.0.0.dylib
            mv libcrypto.1.0.0.dylib libcrypto.dylib
            install_name_tool -id @executable_path/libssl.dylib libssl.1.0.0.dylib
            mv libssl.1.0.0.dylib libssl.dylib
            install_name_tool -change /usr/local/ssl/lib/libcrypto.1.0.0.dylib @executable_path/libcrypto.dylib libssl.dylib
        fi
    fi
    popd
}

build_win() {
    local config=$1
    local ext=$2
    local confname=release

    # x64 build
    if [[ "$ARCH" == "all" || "$ARCH" == "x64" ]]; then
        local CC_DEF="gcc -D__MINGW_USE_VC2005_COMPAT"
        if [[ -z $CC64 ]]; then
            CC64=$CC_DEF
        fi
        local arch=64
        local mingwcmd=mingw64

        pushd $OPENSSL >/dev/null
        CC=$CC64 ./Configure $config $mingwcmd
        make clean
        make -s build_libs
        popd >/dev/null
        mkdir -p lib/mingw/$confname/x$arch
        mv $OPENSSL/lib*.$ext* lib/mingw/$confname/x$arch/
        if ls $OPENSSL/lib*.a 1>/dev/null 2>&1; then
            mv $OPENSSL/lib*.a lib/mingw/$confname/x$arch/
        fi
    fi

    # x86 build
    if [[ "$ARCH" == "all" || "$ARCH" == "x86" ]]; then
        if [[ -z $CC86 ]]; then
            CC86=$CC_DEF
        fi
        local PATH_BACKUP=$PATH
        if ! [[ $CROSS_BUILD ]]; then
            export PATH=/mingw32/bin:$PATH
            arch=86
            mingwcmd=mingw
        fi

        pushd $OPENSSL >/dev/null
        CC=$CC86 ./Configure $config $mingwcmd
        make clean
        make -s build_libs
        popd >/dev/null
        if ! [[ $CROSS_BUILD ]]; then
            export PATH=$PATH_BACKUP
        fi
        mkdir -p lib/mingw/$confname/x$arch
        mv $OPENSSL/lib*.$ext* lib/mingw/$confname/x$arch/
        if ls $OPENSSL/lib*.a 1>/dev/null 2>&1; then
            mv $OPENSSL/lib*.a lib/mingw/$confname/x$arch/
        fi
    fi
}

set -e

if [[ -z $OS ]] || [[ "$OS" =~ "Windows" ]]; then
    OS=`uname`
fi

usage() {
    echo "Usage:"
    echo "------"
    echo "./build.sh build [all | x64 | x86]"
    echo
    echo "Default is \"build all\"."
}

if [[ $# -gt 2 ]]; then
    usage
    exit -1
fi

CMD=${1-build}
ARCH=${2-all}

if [[ "$CMD" != "build" ]]; then
    usage
    exit -1
fi

if [[ "$ARCH" != "all" ]] && [[ "$ARCH" != "x64" ]] && [[ "$ARCH" != "x86" ]]; then
    usage
    exit -1
fi

if [[ "$OS" == "Linux" ]]; then
    wget -q $URL
    tar -xzf $OPENSSL.tar.gz
    build_linux no-shared a
    build_linux shared so
    cp -rL $OPENSSL/include .
elif [[ "$OS" == "Darwin" ]]; then
    curl -s -k -O $URL
    tar -xzf $OPENSSL.tar.gz
    build_macosx no-shared a
    build_macosx shared dylib
    cp -r $OPENSSL/include .
elif [[ "$OS" =~ "MINGW" ]]; then
    if [[ `uname` = "Linux" ]]; then
        #CROSS_BUILD=1
        CC64="x86_64-w64-mingw32-gcc -I/usr/share/mingw-w64/include"
        CC86="i686-w64-mingw32-gcc -I/usr/i686-w64-mingw32/include"
    fi
    wget -q $URL
    tar -xzf $OPENSSL.tar.gz
    build_win no-shared a
    cp -rL $OPENSSL/include .
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

rm -rf $OPENSSL $OPENSSL.tar.gz
