#!/bin/bash
docker build . -t osquery
rm -rf build ../osquery ../usr
mkdir build && chmod a+w build
docker run --rm=true -v ${PWD}/..:/osquery -v ${PWD}/build:/build osquery bash -c "bash << COMMANDS
    set -x
    cp -r /osquery/* osquery
    cd osquery && ./build.sh
    sudo cp osquery/build/bionic/osquery/osqueryd /build/
    sudo objcopy --strip-debug /build/osqueryd
    sudo chown -R $(id -u):$(id -g) /build
    sudo mkdir -p /osquery/usr/local
    sudo cp -r /usr/local/osquery /osquery/usr/local
    sudo cp -r osquery /osquery
    sudo chown -R $(id -u):$(id -g) /osquery
COMMANDS"
