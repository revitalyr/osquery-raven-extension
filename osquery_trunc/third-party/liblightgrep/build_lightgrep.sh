#!/bin/bash

#ICU=icu4c-58_2-src.tgz
ICU=icu4c-64_2-src.tgz
#ICU_URL=http://download.icu-project.org/files/icu4c/58.2/$ICU
ICU_URL=http://download.icu-project.org/files/icu4c/64.2/$ICU

LIGHTGREP=liblightgrep-1.4
LIGHTGREP_URL=https://github.com/jonstewart/liblightgrep/archive/v1.4.tar.gz
#LIGHTGREP=strozfriedberg-liblightgrep-3eed03a
#LIGHTGREP_URL=https://codeload.github.com/strozfriedberg/liblightgrep/legacy.tar.gz/master

CWD=$(pwd)
WGET='wget -q -O'
ICU_CPPFLAGS=
ICUDATA="libicudata.a"
ICUUC="libicuuc.a"
BE_CPPFLAGS=
BE_LDFLAGS=
EXT=
CC="g++"
SED="sed"

if [[ -z $OS ]] || [[ "$OS" =~ "Windows" ]]; then
    OS=`uname`
fi

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    BE_LDFLAGS="-ldl"
    EXT="so"
elif [[ "$OS" == "Darwin" ]]; then 
    OS="mac"
    WGET='curl -k -L -o'
    EXT="dylib"
    SED='sed -i ""'
elif [[ "$OS" =~ "MINGW" ]] || [[ "$OS" =~ "MSYS" ]]; then
    OS="mingw"
    if [[ `uname -s` == "Linux" ]]; then
        CROSS_BUILD=1
    fi
    if [[ -x "PWD" ]]; then
        CWD=$(PWD)
    fi
    ICU_CPPFLAGS="-DU_PLATFORM_USES_ONLY_WIN32_API=1 -D__MINGW_USE_VC2005_COMPAT"
    EXT="dll"
    PATH=../../../bin-utils:$PATH
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

set -e

usage() {
    echo "Usage:"
    echo "------"
    echo "./build_lightgrep.sh build | cleanup"
    echo
    echo "Default is \"build\"."
}

if [ $# -gt 1 ]; then
    usage
    exit -1
fi

CMD=${1-build}

if [ "$CMD" == "cleanup" ]; then
    rm -rf icu liblightgrep
    rm -rf bins/$OS
    echo "cleaned."
    exit 0
fi

if [ "$CMD" != "build" ]; then
    usage
    exit -1
fi

download() {
    local url=$1
    local fn=${2:-${1##*/}}
    $WGET $fn $url
}

if [[ $CROSS_BUILD ]]; then
    CC64=x86_64-w64-mingw32-gcc
    CXX64=x86_64-w64-mingw32-g++
    CFLAGS64="-I/usr/share/mingw-w64/include"
    HOST64="--host=x86_64-w64-mingw32"
fi

PATH_BACKUP=$PATH
mkdir -p bins/$OS/x64

if (! [[ -d boost/lib/$OS/x64 ]] ); then
    pushd ../boost
    env -u OS "`where sh`" ./build.sh
    popd
fi

# download & compile icu
if (! [[ -f bins/$OS/x64/$ICUUC ]] ||
    ! [[ -f bins/$OS/x64/$ICUDATA ]] ); then

    rm -rf $ICU icu
    download $ICU_URL
    gzip -dc $ICU | tar -xf -
    rm $ICU
    pushd icu/source

    if (! [[ -f bins/$OS/x64/$ICUUC ]] ||
        ! [[ -f bins/$OS/x64/$ICUDATA ]] ); then

        if [[ $CROSS_BUILD ]]; then
            mkdir linux_build
            pushd linux_build
            ../configure --enable-static --disable-shared --with-data-packaging=static
            make -j4
            popd
            mkdir mingw_build
            pushd mingw_build
            LDFLAGS="-static" CFLAGS="$CFLAGS64" CXXFLAGS="$CFLAGS64 -std=gnu++03" ../configure --enable-static --disable-shared --with-data-packaging=static --with-cross-build=$CWD/icu/source/linux_build --host=x86_64-w64-mingw32 --disable-tools --disable-tests --disable-samples --disable-extras
            set +e
            make -j4
            set -e
            mv lib/*icuuc.a ../../../bins/$OS/x64/$ICUUC
            mv lib/*icud*.a ../../../bins/$OS/x64/$ICUDATA
            popd
            rm -rf linux_build mingw_build
        else
            mkdir icu_build64
            pushd icu_build64
            CPPFLAGS="-fPIC $ICU_CPPFLAGS" ../configure --enable-static --disable-shared --with-data-packaging=static --disable-tests --disable-samples
            make -j4
            mv lib/*icuuc.a ../../../bins/$OS/x64/$ICUUC
            mv lib/*icud*.a ../../../bins/$OS/x64/$ICUDATA
            popd
        fi
    fi

    popd
fi

# download & compile lightgrep
if (! [[ -f bins/$OS/x64/liblightgrep.a ]]); then

    rm -rf $LIGHTGREP.tar.gz liblightgrep
    download $LIGHTGREP_URL $LIGHTGREP.tar.gz
    gzip -dc $LIGHTGREP.tar.gz | tar -xf -
    rm $LIGHTGREP.tar.gz
    mv $LIGHTGREP liblightgrep
    pushd liblightgrep
    sh bootstrap.sh

     ICU_CFLAGS="-I$CWD/icu/source/common" \
     ICU_LIBS="$CWD/bins/$OS/x64/$ICUUC $CWD/bins/$OS/x64/$ICUDATA" \
     CPPFLAGS="-fPIC -I$CWD/../boost $CFLAGS64" \
    ./configure --enable-static --disable-shared $HOST64 \
      --with-boost-libdir=$CWD/../boost/lib/$OS/x64 && \
    make src/lib/liblightgrep.la
    mv src/lib/.libs/liblightgrepint.a ../bins/$OS/x64/liblightgrep.a
    make clean
    popd
fi

pushd sample
./build.sh
popd

echo "======================================"
echo "= liblightgrep successfully builded. ="
echo "======================================"
exit 0
