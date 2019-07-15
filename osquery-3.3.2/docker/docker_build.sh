#!/bin/bash
docker build . -t osquery
rm -rf build
mkdir build && chmod a+w build
docker run --rm=true -v ${PWD}/..:/osquery -v ${PWD}/build:/build osquery bash -c "bash << COMMANDS
    cp -r /osquery/* osquery
    cd osquery && ./build.sh
    pushd osquery/build/bionic && ctest -T test --no-compress-output --output-on-failure --no-compress-output --test-output-size-passed 1048576 --test-output-size-failed 1048576 && cp -r Testing /build && popd
    sudo cp osquery/build/bionic/osquery/osqueryd /build/
    sudo objcopy --strip-debug /build/osqueryd
    sudo chown -R $(id -u):$(id -g) /build
COMMANDS"
