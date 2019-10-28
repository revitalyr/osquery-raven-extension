#!/bin/bash
docker build . -t osquery
rm -rf build ../osquery
mkdir build && chmod a+w build
docker run --rm=true -v ${PWD}/../..:/osquery -v ${PWD}/build:/build osquery bash -c "bash << COMMANDS
    set -ex
    (wget https://github.com/Kitware/CMake/releases/download/v3.15.3/cmake-3.15.3.tar.gz && tar -xzvf cmake-3.15.3.tar.gz && pushd cmake-3.15.3 && ./configure && sudo make install && popd && rm -rf cmake-3.15.3*)
    cp -r /osquery/* osquery
    pushd osquery/osquery-3.3.2
      ./build.sh
      sudo cp osquery/build/linux/osquery/osqueryd /build/
      sudo objcopy --strip-debug /build/osqueryd
    popd
    pushd osquery/third-party
    ./build_all.sh cleanup
    ./build_all.sh
    popd
    pushd osquery/raven-extension
      rm -rf build
      mkdir build
      pushd build
        ../configure.sh
        cmake --build . -v
        cp -f bin/lightgrep_mem_extension /build/
        strip --strip-debug /build/lightgrep_mem_extension
        cp -f bin/lightgrep_mem_extension /build/lightgrep_mem_extension.dbg
        strip --only-keep-debug /build/lightgrep_mem_extension.dbg
      popd
      rm -rf build_RelWithDebInfo
      mkdir build_RelWithDebInfo
      pushd build_RelWithDebInfo
        ../configure.sh RelWithDebInfo
        cmake --build . -v
      popd
      ./tests.sh
      mkdir /build/tests
      cp -f build_RelWithDebInfo/bin/sysinfo.xml /build/tests/
      sudo chown -R $(id -u):$(id -g) /build
    popd
COMMANDS"
