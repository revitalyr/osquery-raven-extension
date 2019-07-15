#!/bin/bash
docker build . -t osquery_trunc
rm -rf build
mkdir build && chmod a+w build
docker run --rm=true -v ${PWD}/..:/osquery_trunc -v ${PWD}/build:/build osquery_trunc bash -c "bash << COMMANDS
    pushd osquery_trunc
    find /osquery_trunc/ -maxdepth 1 ! -name osquery_trunc -exec cp -rf {} . \;
    ./build.sh
    pushd osquery_trunc
    buck test --xml test.xml @mode/linux-x86_64/release //... | exit 0
    find buck-out -name results -exec sh -c 'dirname "{}" | xargs -I [] mkdir -p /build/[]; cp {} /build/{}' -- {} \;
    rm /build/buck-out/release/gen/osquery/database/tests/results
    sudo cp buck-out/release/gen/osquery/osqueryd /build/
    sudo objcopy --strip-debug /build/osqueryd
    sudo chown -R $(id -u):$(id -g) /build
    popd
    popd
COMMANDS"
