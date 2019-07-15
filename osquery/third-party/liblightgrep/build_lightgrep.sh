#!/bin/bash

ICU=icu4c-64_2-src.tgz
ICU_URL=http://download.icu-project.org/files/icu4c/64.2/$ICU

LIGHTGREP=strozfriedberg-liblightgrep-3eed03a
LIGHTGREP_URL=https://codeload.github.com/strozfriedberg/liblightgrep/legacy.tar.gz/master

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
elif [[ "$OS" =~ "MINGW" ]]; then
    OS="mingw"
    if [[ `uname -s` == "Linux" ]]; then
        CROSS_BUILD=1
    fi
    if [[ -x "PWD" ]]; then
        CWD=$(PWD)
    fi
    ICU_CPPFLAGS="-DU_PLATFORM_USES_ONLY_WIN32_API=1 -D__MINGW_USE_VC2005_COMPAT"
    EXT="dll"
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
    rm -rf icu liblightgrep lightgrep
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

# download & compile icu
if (! [[ -f bins/$OS/x64/libsicuuc.a ]] ); then

    rm -rf $ICU icu
    download $ICU_URL
    tar -xzf $ICU
    rm $ICU
    pushd icu/source

    if (! [[ -f bins/$OS/x64/libsicuuc.a ]] ); then
        if [[ $CROSS_BUILD ]]; then
	    if (! [[ -d linux_build ]]); then
	            rm -rf linux_build
	            mkdir linux_build
	            pushd linux_build
	            ../configure --enable-static --disable-shared --with-data-packaging=static
	            make -j4
	            popd
	    fi
	    rm -rf mingw_build
            mkdir mingw_build
            pushd mingw_build
            LDFLAGS="-static" CFLAGS="-DUCHAR_TYPE=uint16_t -DU_DISABLE_RENAMING $CFLAGS64" CXXFLAGS="-DUCHAR_TYPE=uint16_t -DU_DISABLE_RENAMING $CFLAGS64" ../configure --enable-static --disable-shared --with-data-packaging=static --with-cross-build=$CWD/icu/source/linux_build --host=x86_64-w64-mingw32 --disable-tools --disable-tests --disable-samples --disable-extras
            set +e
            make # -j4
            set -e
            mv lib/*.a ../../../bins/$OS/x64/
	    mv stubdata/libsicudt.a ../../../bins/$OS/x64/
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
if (! [[ -f bins/$OS/x64/liblightgrep.dll ]]); then

    rm -rf $LIGHTGREP.tar.gz liblightgrep
    download $LIGHTGREP_URL $LIGHTGREP.tar.gz
    tar -xzf $LIGHTGREP.tar.gz
    rm $LIGHTGREP.tar.gz
    mv $LIGHTGREP liblightgrep
    pushd liblightgrep
    sh bootstrap.sh

    set +e
    cp ../encodings.h include/lightgrep/ &&
     ICU_CFLAGS="-I$CWD/icu/source/common -DUCHAR_TYPE=uint16_t -DU_DISABLE_RENAMING" \
     ICU_LIBS="$CWD/bins/$OS/x64/libsicuuc.a $CWD/bins/$OS/x64/libsicudt.a" \
     LDFLAGS="$CWD/bins/$OS/x64/libsicuuc.a $CWD/bins/$OS/x64/libsicudt.a" \
     CPPFLAGS="-I$CWD/../boost -DUCHAR_TYPE=uint16_t -DU_DISABLE_RENAMING $CFLAGS64" \
    ./configure --enable-shared --disable-static $HOST64 && \
    make src/lib/liblightgrep.la
    set -e
    #manually build liblightgrep.dll
    x86_64-w64-mingw32-g++ -shared -nostdlib /usr/x86_64-w64-mingw32/sys-root/mingw/lib/../lib/dllcrt2.o /usr/lib/gcc/x86_64-w64-mingw32/7.2.0/crtbegin.o  src/lib/.libs/version.o  -Wl,--whole-archive src/lib/.libs/liblightgrepint.a -Wl,--no-whole-archive \
	-static -L/usr/x86_64-w64-mingw32/sys-root/mingw/lib -lstdc++ -L/usr/lib/gcc/x86_64-w64-mingw32/7.2.0 -L/usr/lib/gcc/x86_64-w64-mingw32/7.2.0/../../../../x86_64-w64-mingw32/lib/../lib -L/usr/x86_64-w64-mingw32/sys-root/mingw/lib/../lib -L/usr/lib/gcc/x86_64-w64-mingw32/7.2.0/../../../../x86_64-w64-mingw32/lib ../bins/mingw/x64/libsicuuc.a ../bins/mingw/x64/libsicudt.a \
	-lstdc++ -lmingw32 -lgcc_s -lgcc -lmoldname -lmingwex -lmsvcrt -lpthread -ladvapi32 -lshell32 -luser32 -lkernel32 \
	-lmingw32 -lmingwex -lmsvcrt /usr/lib/gcc/x86_64-w64-mingw32/7.2.0/crtend.o  -g -O3 -mthreads -Wl,--output-def -Wl,src/lib/.libs/liblightgrep.def   -mthreads -o src/lib/.libs/liblightgrep.dll -Wl,--enable-auto-image-base -Xlinker --out-implib -Xlinker src/lib/.libs/liblightgrep.dll.a
    mv src/lib/.libs/liblightgrep.dll ../bins/$OS/x64/
    rm -f ../bins/$OS/x64/*.a
    cp -r include/lightgrep ../
    rm lightgrep/encodings.h
    make clean
    popd
    rm -rf liblightgrep icu
    # copy liblightgrep.dll dependencies
    cp /usr/x86_64-w64-mingw32/sys-root/mingw/bin/libgcc_s_seh-1.dll bins/mingw/x64/
    # copy libgcc_s_seh-1.dll dependencies
    cp /usr/x86_64-w64-mingw32/sys-root/mingw/bin/libwinpthread-1.dll bins/mingw/x64/
fi

echo "======================================"
echo "= liblightgrep successfully builded. ="
echo "======================================"
exit 0
