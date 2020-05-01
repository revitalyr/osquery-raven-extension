#!/bin/bash

docker build -f Dockerfile -t osquery .
rm -rf build ../osquery_trunc
mkdir build && chmod a+w build

LAST_COMMIT=`git log -n 1 --format=%h ..`

if [ -z "${GIT_BRANCH}" ]; then
    BRANCH_NAME=`git symbolic-ref --short HEAD`
else
    BRANCH_NAME=`echo ${GIT_BRANCH} | cut -d / -f 2`
fi

BRANCH_NAME=`echo $BRANCH_NAME | awk '{print tolower($0)}'`

# remove old containers (more than 10 days)
# builded from other branch
rm_old_images_except() {
    BRANCH=$1
    IMAGES=`docker images --format='{{.Repository}}:{{.Tag}} {{.CreatedSince}}' 'osquery-build-*' | grep -v osquery-build-$BRANCH`
    if [[ ! -z $IMAGES ]]; then
        while read -r l; do
            IMAGE=`echo $l | cut -d' ' -f1`
            AGO=$(date -d "$(echo $l | cut -d' ' -f2- | sed -e "s/^About an //")" +%s)
            if [[ ! -z $AGO ]]; then
                NOW=$(date -d "now" +%s)
                DAYS=$((($NOW - $AGO) / 86400))
                if [[ "$DAYS" -gt 10 ]]; then
                    echo $IMAGE was created $DAYS ago and will be removed.
                    docker rmi $IMAGE
                fi
            fi
        done <<< "$IMAGES"
    fi
}

# remove old images builded from other branches
rm_old_images_except ${BRANCH_NAME}

# build osquery if necessary
OSQUERY_BUILD=$(docker images -q osquery-build-${BRANCH_NAME}:${LAST_COMMIT} 2> /dev/null)
if [ -z "${OSQUERY_BUILD}" ]; then
    # rm all old images
    docker images | grep osquery-build-${BRANCH_NAME} | tr -s ' ' | cut -d ' ' -f 2 | xargs -I {} docker rmi osquery-build-${BRANCH_NAME}:{}
    # make new one
    rm -f osquery.tar
    tar -cvf osquery.tar ../build.sh ../patches ../osquery ../libraries
    docker build --force-rm=true -f Dockerfile.osquery-build -t osquery-build-${BRANCH_NAME}:${LAST_COMMIT} .
    rm -f osquery.tar
fi

docker run --privileged --rm=true -v ${PWD}/../..:/osquery -v ${PWD}/build:/build osquery-build-${BRANCH_NAME}:${LAST_COMMIT} bash -c "bash << COMMANDS
    set -ex
    curl -o - -J -L https://github.com/upx/upx/releases/download/v3.96/upx-3.96-amd64_linux.tar.xz | unxz -d -c | tar xvf - upx-3.96-amd64_linux/upx && sudo mv upx-3.96-amd64_linux/upx /usr/local/bin/ && rm -rf upx-3.96-amd64_linux*
    cp -r /osquery/* .
    pushd osquery
      sudo cp osquery_trunc/build/osquery/osqueryd /build/
      sudo objcopy --strip-debug /build/osqueryd
    popd
    pushd third-party
    ./build_all.sh cleanup
    ./build_all.sh
    popd
    pushd raven-extension
      rm -rf build
      mkdir build
      pushd build
        ../configure.sh
        cmake --build .
        cp -f bin/lightgrep_mem_extension /build/
        strip --strip-debug /build/lightgrep_mem_extension
        cp -f bin/mlgrep /build/
        strip --strip-debug /build/mlgrep
        upx -9 /build/mlgrep
      popd
      rm -rf build_RelWithDebInfo
      mkdir build_RelWithDebInfo
      pushd build_RelWithDebInfo
        ../configure.sh RelWithDebInfo
        cmake --build .
        cp -f bin/lightgrep_mem_extension /build/lightgrep_mem_extension.wdbgs
        cp -f bin/mlgrep /build/mlgrep.wdbgs
      popd
      rm -rf build_Debug
      mkdir build_Debug
      pushd build_Debug
        ../configure.sh Debug
        cmake --build .
      popd
      sudo ./tests.sh
      mkdir /build/tests
      cp -f build_Debug/bin/*.xml /build/tests/
      sudo chown -R $(id -u):$(id -g) /build
    popd
COMMANDS"
