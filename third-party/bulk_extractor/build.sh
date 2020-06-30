#!/bin/bash

ICONV=libiconv-1.15
ICONV_URL=https://ftp.gnu.org/pub/gnu/libiconv/$ICONV.tar.gz

BULK_EXTRACTOR=bulk_extractor-1.5.5
BULK_EXTRACTOR_URL=http://downloads.digitalcorpora.org/downloads/bulk_extractor/$BULK_EXTRACTOR.tar.gz

CWD=$(pwd)
WGET='wget -O'
ICU_CPPFLAGS=
BE_LDFLAGS=
EXT=
SED="sed -i"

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
    export CXXFLAGS="-fPIC -std=c++14 -stdlib=libc++"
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
    rm -rf libiconv libtre/libtre libtre/include bulk_extractor
    rm -rf $OS/x64
    echo "All bulk_extractror dependencies successfully cleaned."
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

PATH_BACKUP=$PATH
mkdir -p $OS/x64

if (! [[ -d libtre/libtre ]] ||! [[ -d libtre/include ]] ); then
    pushd libtre
    bash -c ./build.sh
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

    ./configure --enable-static --disable-shared
    make -j4
    mv lib/.libs/libiconv.a ../$OS/x64/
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
    # remove expat dependencies (restarting will be disabled)
    $SED -e '289,291d' ./configure.ac
    sh bootstrap.sh
     lightgrep_CFLAGS="-I$CWD/../lightgrep/lightgrep/include" \
     lightgrep_LIBS="$CWD/../lightgrep/build/liblightgrep.a" \
     CPPFLAGS="$CFLAGS64 -I$CWD/../../osquery/osquery_trunc/build/openssl/openssl-prefix/src/openssl/include -I$CWD/libtre/include -fPIC" \
     LIBS="$CWD/../../osquery/osquery_trunc/build/openssl/openssl-prefix/src/openssl/libssl.a \
           $CWD/../../osquery/osquery_trunc/build/openssl/openssl-prefix/src/openssl/libcrypto.a \
           $CWD/../../osquery/osquery_trunc/build/libs/src/icu/libthirdparty_icu.a \
           $CWD/../lightgrep/build/liblightgrep.a \
           -L$CWD/$OS/x64 \
           $CWD/$OS/x64/libtre.a \
           $CWD/$OS/x64/libiconv.a \
           $BE_LDFLAGS" \
    ./configure --disable-afflib --disable-libewf --disable-BEViewer --enable-lightgrep --disable-hashdb $HOST64 $BE_CONF_EXTRA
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
