#!/bin/bash

BOOST=boost_1_68_0
URL=https://nchc.dl.sourceforge.net/project/boost/boost/1.68.0/$BOOST.tar.bz2

BUILD_ARGS_GENERIC='architecture=x86'
WGET=

LIBRARIES='--with-system --with-filesystem --with-thread --with-date_time --with-regex --with-serialization --with-locale --with-chrono --with-log --with-program_options'
BUILD_ARGS_DYNAMIC='runtime-link=shared link=shared'
BUILD_ARGS_STATIC='link=static'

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
    OS="lin"
    WGET='wget'
    BUILD_ARGS_GENERIC+=' define=BOOST_REGEX_RECURSIVE'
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
    if [[ $2 -eq 86 ]]; then
        addressmodel=32
        if [[ `uname` =~ "MINGW" ]]; then
            PATH_BACKUP=$PATH
            export PATH=/mingw32/bin:$PATH
        fi
    fi
    local confdir=$1
    if [[ ! -z $3 ]]; then
        confdir=$3
    fi
    if [[ "$OS" == "mac" ]] && [[ "$confdir" =~ "static" ]]; then
        visibility="cxxflags=-fvisibility=hidden"
    fi

    if [[ $CROSS_BUILD ]]; then
        if [[ $2 -eq 64 ]]; then
            echo "using gcc : : x86_64-w64-mingw32-g++ : <cxxflags>-I/usr/share/mingw-w64/include <cxxflags>-Wno-unknown-pragmas <cxxflags>-Wno-pedantic ;" > user-config.jam
        else
            echo "using gcc : : i686-w64-mingw32-g++ : <cxxflags>-I/usr/i686-w64-mingw32/include <cxxflags>-Wno-unknown-pragmas <cxxflags>-Wno-pedantic ;" > user-config.jam
        fi
        CROSS_BUILD_FLAGS="--user-config=user-config.jam toolset=gcc target-os=windows"
    fi

    ./bootstrap.sh --without-icu
    ./bjam --disable-icu boost.locale.icu=off $CROSS_BUILD_FLAGS $LIBRARIES $BUILD_ARGS $visibility $fpic address-model=$addressmodel stage $1
    if [[ $2 -eq 86 ]] && [[ `uname` =~ "MINGW" ]]; then
        export PATH=$PATH_BACKUP
    fi
    if [[ $CROSS_BUILD ]]; then
        rm user-config.jam
    fi
    popd

    mkdir -p stage/lib/$OS/$confdir/x$2
    mv $BOOST/stage/lib/lib* stage/lib/$OS/$confdir/x$2/

    if [[ "$OS" == "mac" ]] && ! [[ "$confdir" =~ "static" ]]; then
        for f in libboost_locale.dylib libboost_log.dylib libboost_log_setup.dylib libboost_regex.dylib; do
            install_name_tool -change ../lib/libicudata.56.1.dylib @rpath/libicudata.56.dylib stage/lib/$OS/$confdir/x$2/$f
        done
    fi
}

if [[ $CROSS_BUILD ]]; then
    echo "Can't build dynamic boost using mingw (under Windows or Linux) " \
        "until this ticked will be fixed: " \
        "https://svn.boost.org/trac10/ticket/12205"
fi

if [[ "$OS" != "mingw" ]] && ! [[ $CROSS_BUILD ]]; then

    BUILD_ARGS="$BUILD_ARGS_DYNAMIC $BUILD_ARGS_GENERIC"
    echo Building dynamic boost: $BUILD_ARGS

    if [[ "$OS" != "mac" ]]; then
        if [[ "$ARCH" == "all" || "$ARCH" == "x64" ]]; then
            build_boost debug 64
            build_boost release 64
        fi

        if [[ "$ARCH" == "all" || "$ARCH" == "x86" ]]; then
            build_boost debug 86
            build_boost release 86
        fi
    fi
fi

BUILD_ARGS="$BUILD_ARGS_STATIC $BUILD_ARGS_GENERIC"
echo Building static boost: $BUILD_ARGS

if [[ "$ARCH" == "all" || "$ARCH" == "x64" ]]; then
    build_boost debug 64 static_debug
    build_boost release 64 static_release
fi

if [[ "$OS" != "mac" ]]; then
    if [[ "$ARCH" == "all" || "$ARCH" == "x86" ]]; then
        build_boost debug 86 static_debug
        build_boost release 86 static_release
    fi
fi

cp -r $BOOST/boost .

if [[ "$OS" == "mingw" ]]; then
    cp user.hpp boost/config/user.hpp
fi

if [[ "$OS" == "lin" ]]; then
    echo "#define BOOST_REGEX_RECURSIVE" > boost/regex/user.hpp
fi

rm -rf $BOOST $BOOST.tar.bz2*
