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

set -e

for d in gtest lightgrep bulk_extractor/be_api bulk_extractor; do
    pushd $d
    ./build.sh $CMD
    popd
done

