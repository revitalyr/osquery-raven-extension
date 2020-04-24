#!/bin/bash

ICU=icu4c-58_2-src.tgz
ICU_URL=https://netix.dl.sourceforge.net/project/icu/ICU4C/58.2/$ICU

LIGHTGREP=liblightgrep-1.4
LIGHTGREP_URL=https://github.com/jonstewart/liblightgrep/archive/v1.4.tar.gz

ICONV=libiconv-1.15
ICONV_URL=https://ftp.gnu.org/pub/gnu/libiconv/$ICONV.tar.gz

REGEX=libregex
REGEX_URL=https://git.code.sf.net/p/mingw/regex

BULK_EXTRACTOR=bulk_extractor-1.5.5
BULK_EXTRACTOR_URL=http://downloads.digitalcorpora.org/downloads/bulk_extractor/$BULK_EXTRACTOR.tar.gz

CWD=$(pwd)
WGET='wget -O'
ICU_CPPFLAGS=
ICUDATA="libicudata.a"
ICUUC="libicuuc.a"
BE_CPPFLAGS=
BE_LDFLAGS=
EXT=
SED="sed"

export CC="$(whereis clang)"
export CXX="$(whereis clang++)"

if [[ -z $OS ]] || [[ "$OS" =~ "Windows" ]]; then
    OS=`uname`
fi

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    BE_LDFLAGS="-ldl -lpthread"
    EXT="so"

    export CFLAGS="-fPIC"
    export CXXFLAGS="-fPIC -std=c++14"
    export LDFLAGS="-ldl -lunwind -lc++abi"
    OSQUERY_TOOLCHAIN_SYSROOT=${OSQUERY_TOOLCHAIN_SYSROOT-/usr/local/osquery-toolchain}
    if [[ -e "$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++" ]]; then
	    CXX="$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++"
	    CXXFLAGS+=" --sysroot=${OSQUERY_TOOLCHAIN_SYSROOT}"
	    LDFLAGS+=" --sysroot=${OSQUERY_TOOLCHAIN_SYSROOT}"
	fi
    if [[ -e "$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang" ]]; then
	    CC="$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang"
	    CFLAGS+=" --sysroot=${OSQUERY_TOOLCHAIN_SYSROOT}"
	fi
elif [[ "$OS" == "Darwin" ]]; then 
    OS="mac"
    WGET='curl -k -L -o'
    EXT="dylib"
    SED='sed -i ""'
elif [[ "$OS" =~ "MINGW" ]]; then
    OS="mingw"
    if [[ `uname -s` == "Linux" ]]; then
        CROSS_BUILD=1
    fi
    if [[ -x "PWD" ]]; then
        CWD=$(PWD)
    fi
    export CC=""
    export CXX=""
    ICU_CPPFLAGS="-DU_PLATFORM_USES_ONLY_WIN32_API=1 -D__MINGW_USE_VC2005_COMPAT"
    BE_CPPFLAGS="-D_UNICODE -DUNICODE -D__MINGW_USE_VC2005_COMPAT"
    BE_LDFLAGS="-static -lgdi32 -lws2_32 -lpsapi"
    EXT="dll"
    BE_REGEX64="$CWD/$OS/x64/libregex.a"
    if [[ $CROSS_BUILD ]]; then
        BE_CPPFLAGS+=" -DLIBICONV_PLUG -I$CWD/libiconv/include -I$CWD/libregex -DHAVE_REGCOMP"
        BE_CONF_EXTRA="--disable-hashdb"
    fi
else
    echo "Can't detect OS. uname reported $OS."
    exit 1
fi

set -e

usage() {
    echo "Usage:"
    echo "------"
    echo "./be_deps.sh build | cleanup"
    echo
    echo "Default is \"build all\"."
}

if [ $# -gt 2 ]; then
    usage
    exit -1
fi

CMD=${1-build}

if [ "$CMD" == "cleanup" ]; then
    rm -rf icu liblightgrep libiconv libregex bulk_extractor boost/boost boost/stage openssl/include openssl/lib
    rm -rf $OS/x64
    echo "All bulk_extractror dependencies successfully cleaned."
    exit 0
fi

if [ "$CMD" != "build" ]; then
    usage
    exit -1
fi

if (! [[ -d boost/boost ]] ||! [[ -d boost/stage ]] ); then
    pushd boost
    bash -c ./build.sh build x64
    popd
fi

if (! [[ -d openssl/include ]] || ! [[ -d openssl/lib ]] ); then
    pushd openssl
    bash -c ./build.sh build x64
    popd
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
mkdir -p $OS/x64

# download & compile icu
if (! [[ -f $OS/x64/$ICUUC ]] ||
    ! [[ -f $OS/x64/$ICUDATA ]] ); then

    rm -rf $ICU icu
    download $ICU_URL
    tar -xzf $ICU
    rm $ICU
    pushd icu/source

    if [[ "$OS" != "mac" ]]; then
        sed 's/xlocale/locale/' -i ./i18n/digitlst.cpp
    fi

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
        mv lib/*icuuc.a ../../../$OS/x64/$ICUUC
        mv lib/*icud*.a ../../../$OS/x64/$ICUDATA
        popd
        rm -rf linux_build mingw_build
    else
        mkdir icu_build64
        pushd icu_build64
        ../configure --enable-static --disable-shared --with-data-packaging=static --disable-tests --disable-samples
        make -j4
        mv lib/*icuuc.a ../../../$OS/x64/$ICUUC
        mv lib/*icud*.a ../../../$OS/x64/$ICUDATA
        popd
    fi

    popd
fi

# download & compile lightgrep
if (! [[ -f $OS/x64/liblightgrep.a ]]); then

    rm -rf $LIGHTGREP.tar.gz liblightgrep
    download $LIGHTGREP_URL $LIGHTGREP.tar.gz
    tar -xzf $LIGHTGREP.tar.gz
    rm $LIGHTGREP.tar.gz
    mv $LIGHTGREP liblightgrep
    pushd liblightgrep


    if [[ "$OS" == "mac" ]]; then
        # Apple ships old Flex & Bison, so Homebrew versions should be used.
        export CMAKE_INCLUDE_PATH="/usr/local/opt/flex/include"
        export CMAKE_LIBRARY_PATH="/usr/local/opt/flex/lib;/usr/local/opt/bison/lib"
        export PATH="/usr/local/opt/flex/bin:/usr/local/opt/bison/bin:$PATH"
    fi

    sh bootstrap.sh
     ICU_CFLAGS="-I$CWD/icu/source/common" \
     ICU_LIBS="$CWD/$OS/x64/$ICUUC $CWD/$OS/x64/$ICUDATA" \
     CPPFLAGS+=" -fPIC -I$CWD/boost $CFLAGS64" \
    ./configure --enable-static --disable-shared $HOST64 \
     --with-boost-libdir=$CWD/boost/stage/lib/$OS/static_release/x64 && \
    make src/lib/liblightgrep.la
    mv src/lib/.libs/liblightgrepint.a ../$OS/x64/liblightgrep.a
    make clean

    popd
fi

# download & compile iconv
if (! [[ -f "$OS/x64/libiconv.a" ]]); then

    rm -rf $ICONV.tar.gz libiconv
    download $ICONV_URL
    tar -xzf $ICONV.tar.gz
    rm $ICONV.tar.gz
    mv $ICONV libiconv
    pushd libiconv

    if [[ $CROSS_BUILD ]]; then
        CFLAGS="$CFLAGS64" CXXFLAGS="$CFLAGS64" ./configure --enable-static --disable-shared --host=x86_64-w64-mingw32
    else
        ./configure --enable-static --disable-shared
    fi
    make -j4
    mv lib/.libs/libiconv.a ../$OS/x64/
    make clean

    popd
fi

# download & compile libregex
if ([[ "$OS" == "mingw" ]] &&
    ! [[ -f "$OS/x64/libregex.a" ]]); then

    rm -rf $REGEX
    git clone $REGEX_URL $REGEX
    pushd $REGEX

    if [[ $CROSS_BUILD ]]; then
        CFLAGS="$CFLAGS64" ./configure --enable-static --disable-shared --host=x86_64-w64-mingw32
    else
        CC=$CC64 CPPFLAGS="-fPIC" ./configure --enable-static --disable-shared
    fi
    make
    rm libregex.a
    find . -iname '*.o' -print0 | xargs -0 ar cru libregex.a
    mv libregex.a ../$OS/x64/
    make clean

    popd
fi

# download & apply patches & compile bulk_extractor
if (! [[ -f "$OS/x64/libbulkextractor.a" ]]); then

    rm -rf $BULK_EXTRACTOR.tar.gz bulk_extractor
    download $BULK_EXTRACTOR_URL
    tar -xzf $BULK_EXTRACTOR.tar.gz
    rm $BULK_EXTRACTOR.tar.gz
    mv $BULK_EXTRACTOR bulk_extractor
    pushd bulk_extractor
    for f in ../bulk_extractor_patches/*; do
        patch -p1 < $f
    done
    cp src/dfxml/src/hash_t.h plugins/dfxml/src/hash_t.h
    if [[ "$OS" == "mac" ]]; then
        # remove expat dependencies (restarting will be disabled)
        $SED -e '289,291d' ./configure.ac
    fi
    sh bootstrap.sh

     lightgrep_CFLAGS="-I$CWD/liblightgrep/include" \
     lightgrep_LIBS="$CWD/$OS/x64/liblightgrep.a" \
     CPPFLAGS="$CFLAGS64 -I$CWD/openssl/include -fPIC $BE_CPPFLAGS" \
     PKG_CONFIG_LIBDIR="." \
     LIBS="$CWD/openssl/lib/$OS/release/x64/libssl.a \
           $CWD/openssl/lib/$OS/release/x64/libcrypto.a \
           $CWD/$OS/x64/liblightgrep.a \
           $CWD/$OS/x64/libiconv.a \
           $CWD/$OS/x64/$ICUUC \
           $CWD/$OS/x64/$ICUDATA \
           $BE_REGEX64 \
           $BE_LDFLAGS" \
    ./configure --disable-afflib --disable-libewf --disable-BEViewer --enable-lightgrep $HOST64 $BE_CONF_EXTRA
    sed -e "s/-lssl -lcrypto//g" -i Makefile src/Makefile
    set +e
    make -j4
    set -e
    make -j4 lib
    pushd src
    rm -f libbulkextractor.a
    find . -iname '*.o' -print0 | xargs -0 ar cru libbulkextractor.a
    mv libbulkextractor.a  ../../$OS/x64/
    if [[ "$OS" == "mac" ]]; then
        install_name_tool -id libbulkextractor64.dylib libbulkextractor.so
        strip -S libbulkextractor.so
    else
        strip --strip-debug libbulkextractor.so
    fi
    mv libbulkextractor.so ../../$OS/x64/libbulkextractor64.$EXT
    popd
    make clean

    popd #bulk_extractor
fi

echo "=========================================================="
echo "= All bulk_extractror dependencies successfully builded. ="
echo "=========================================================="
exit 0
