
if [[ -z $OS ]]; then
    OS=`uname`
fi

usage() {
    echo "Usage:"
    echo "------"
    echo "./build.sh build | cleanup"
    echo
    echo "Default is \"build\"."
}

if [[ $# -gt 1 ]]; then
    usage
    exit -1
fi

CMD=${1-build}
CWD=$(pwd)

if [ "$CMD" != "build" ] && [ "$CMD" != "cleanup" ]; then
    usage
    exit -1
fi

if [[ "$CMD" == "cleanup" ]]; then
    rm -rf $GTEST.tar.gz $GTEST googletest
    exit 0
fi

set -e 

CXX="$(whereis clang++)"
CXXFLAGS="-fPIC -std=c++14 -stdlib=libc++"

BOOST_ROOT="$CWD/../../../osquery/osquery_trunc/libraries/cmake/source/boost/src/libs"
BOOST_INCLUDES=$(find $BOOST_ROOT -iname include)
for i in $BOOST_INCLUDES
do
    CXXFLAGS+=" -I$i"
done

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
elif [[ "$OS" == "Darwin" ]]; then
    OS="mac"
fi

if [[ "$OS" == "lin" ]]; then
    OSQUERY_TOOLCHAIN_SYSROOT=${OSQUERY_TOOLCHAIN_SYSROOT-/usr/local/osquery-toolchain}
    if [[ -e "$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++" ]]; then
        CXX="$OSQUERY_TOOLCHAIN_SYSROOT/usr/bin/clang++"
        CXXFLAGS+=" --sysroot=${OSQUERY_TOOLCHAIN_SYSROOT}"
    fi
fi

rm -rf build
mkdir build
pushd build
LDFLAGS="$LDFLAGS" cmake -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_CXX_FLAGS="$CXXFLAGS" ..
cmake --build .
popd
