#!/bin/bash
docker build . -t osquery-tsk
rm -rf build
mkdir build && chmod a+w build
docker run --rm=true -v ${PWD}/..:/osquery -v ${PWD}/build:/build osquery-tsk bash -c "bash << COMMANDS
    cp -r /osquery/* osquery-tsk
    cd osquery-tsk && ./build.sh
    pushd osquery/build/bionic && ctest -T test --no-compress-output --output-on-failure --no-compress-output --test-output-size-passed 1048576 --test-output-size-failed 1048576 && cp -r Testing /build && popd
    sudo cp osquery/build/bionic/osquery/osqueryd /build/
    sudo objcopy --strip-debug /build/osqueryd
    sudo chown -R $(id -u):$(id -g) /build
COMMANDS"
