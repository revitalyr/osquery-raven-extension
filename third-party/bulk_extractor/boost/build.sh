#!/bin/bash

BOOST=boost_1_72_0
URL=https://nchc.dl.sourceforge.net/project/boost/boost/1.72.0/$BOOST.tar.bz2

BUILD_ARGS_GENERIC='architecture=x86'
WGET=

LIBRARIES='--with-system --with-filesystem --with-thread --with-date_time --with-regex --with-serialization --with-locale --with-chrono --with-log --with-program_options'
BUILD_ARGS_STATIC='link=static'

if [[ -z $OS ]] || [[ "$OS" =~ "Windows" ]]; then
    OS=`uname`
fi

usage() {
    echo "Usage:"
    echo "------"
    echo "./build.sh build [all | x64]"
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

if [[ "$ARCH" != "all" ]] && [[ "$ARCH" != "x64" ]]; then
    usage
    exit -1
fi

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    WGET='wget'
    BUILD_ARGS_GENERIC+=' define=BOOST_REGEX_RECURSIVE'

    CXX="$(whereis clang++)"
    CXXFLAGS="-fPIC -std=c++14 -stdlib=libc++ -lc++abi -lpthread -lunwind -ldl"
	BOOTSTRAP+=' --with-toolset=clang'

    OSQUERY_TOOLCHAIN_SYSROOT=${OSQUERY_TOOLCHAIN_SYSROOT-/usr/local/osquery-toolchain}
    if [[ -e "$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++" ]]; then
		CXX="$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++"
		CXXFLAGS+=" --sysroot=${OSQUERY_TOOLCHAIN_SYSROOT}"
	fi
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
    WGET='curl -s -k -L -O'
    BUILD_ARGS_GENERIC+=' boost.locale.icu=off cxxstd=14'
elif [[ "$OS" =~ "MINGW" ]]; then
    OS="mingw"
    WGET='wget -q'
    BUILD_ARGS_GENERIC+=' --layout=system define=BOOST_USE_WINDOWS_H define=BOOST_USE_WINAPI_VERSION=0x0501 define=NTDDI_VERSION=NTDDI_WINXP define=_WIN32_WINNT=0x0501'
    if [[ `uname` = "Linux" ]]; then
        CROSS_BUILD=1
        BUILD_ARGS_GENERIC+=' define=BOOST_LOG_WITHOUT_EVENT_LOG threadapi=win32'
    else
        BUILD_ARGS_GENERIC+=' define=__MINGW_USE_VC2005_COMPAT'
    fi
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

set -e
$WGET $URL
tar -xjf $BOOST.tar.bz2 $BOOST/boost $BOOST/libs $BOOST/tools $BOOST/bootstrap.sh $BOOST/boost-build.jam $BOOST/boostcpp.jam $BOOST/Jamroot

build_boost() {
    pushd $BOOST
    local PATH_BACKUP
    local addressmodel=64
    local fpic=""
    if [[ $2 -eq 64 ]] && ! [[ $CROSS_BUILD ]]; then
        fpic="cxxflags=-fPIC"
    fi
    local confdir=$1
    if [[ ! -z $3 ]]; then
        confdir=$3
    fi
    if [[ "$OS" == "mac" ]] && [[ "$confdir" =~ "static" ]]; then
        visibility="cxxflags=-fvisibility=hidden"
    fi

	if [[ "$OS" == "lin" ]]; then
        echo "using clang : : /usr/local/osquery-toolchain/usr/bin/clang++ : ;" > user-config.jam
        CROSS_BUILD_FLAGS="--user-config=user-config.jam toolset=clang"
	fi
    if [[ $CROSS_BUILD ]]; then
        echo "using gcc : : x86_64-w64-mingw32-g++ : <cxxflags>-I/usr/share/mingw-w64/include <cxxflags>-Wno-unknown-pragmas <cxxflags>-Wno-pedantic ;" > user-config.jam
        CROSS_BUILD_FLAGS="--user-config=user-config.jam toolset=gcc target-os=windows"
    fi

    CXX=$CXX CXXFLAGS=$CXXFLAGS ./bootstrap.sh --without-icu
    ./b2 --disable-icu boost.locale.icu=off $CROSS_BUILD_FLAGS $LIBRARIES $BUILD_ARGS $visibility $fpic address-model=$addressmodel stage $1
    if [[ $CROSS_BUILD ]]; then
        rm user-config.jam
    fi
    popd

    mkdir -p stage/lib/$OS/$confdir/x$2
    mv $BOOST/stage/lib/lib* stage/lib/$OS/$confdir/x$2/
}

BUILD_ARGS="$BUILD_ARGS_STATIC $BUILD_ARGS_GENERIC"
echo Building static boost: $BUILD_ARGS

if [[ "$ARCH" == "all" || "$ARCH" == "x64" ]]; then
    build_boost release 64 static_release
fi

cp -r $BOOST/boost .

if [[ "$OS" == "mingw" ]]; then
    cp user.hpp boost/config/user.hpp
fi

if [[ "$OS" == "lin" ]]; then
    echo "#define BOOST_REGEX_RECURSIVE" > boost/regex/user.hpp
fi

rm -rf $BOOST $BOOST.tar.bz2*
