#!/bin/bash

set -e

usage() {
    echo "Usage:"
    echo "------"
    echo "./build_all.sh build | cleanup"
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

for d in boost icu lightgrep gtest zlib; do
    pushd $d
    ./build.sh cleanup
    ./build.sh
    popd
done
