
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

CXXFLAGS="-fPIC -std=c++14 -stdlib=libc++ -I$CWD/../../../osquery/osquery_trunc/third-party/boost"

if [[ "$OS" == "Linux" ]]; then
    OS="lin"
    CXX="clang++"
else
    CXX="$(whereis clang++)"
fi

rm -rf build
mkdir build
pushd build
LDFLAGS="$LDFLAGS" cmake -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_CXX_FLAGS="$CXXFLAGS" ..
cmake --build .
popd
