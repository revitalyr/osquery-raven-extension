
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

if [ "$CMD" != "build" ] && [ "$CMD" != "cleanup" ]; then
    usage
    exit -1
fi

if [[ "$CMD" == "cleanup" ]]; then
    rm -rf $GTEST.tar.gz $GTEST googletest
    exit 0
fi

set -e 

CXXFLAGS="-fPIC -I/usr/local/osquery/include -std=c++14 -stdlib=libc++"

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    CXX="/usr/local/osquery/bin/clang++"
    CXXFLAGS+=" -I/usr/local/osquery/Cellar/linux-headers/4.4.152/include -I/usr/local/osquery/Cellar/libcpp/6.0.0_201/include/c++/v1 -I/usr/local/osquery/Cellar/gcc/5.4.0_202/include/c++/5.4.0/x86_64-unknown-linux-gnu"
    LDFLAGS="-L/usr/local/osquery/lib"
else
    CXX="$(whereis clang++)"
fi

rm -rf build
mkdir build
pushd build
LDFLAGS="$LDFLAGS" cmake -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_CXX_FLAGS="$CXXFLAGS" ..
cmake --build .
popd
