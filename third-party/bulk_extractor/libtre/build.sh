#!/bin/bash

# master
COMMIT=7365bba77910775047c2b349a6533e0da5e5bd80
URL=https://github.com/GerHobbelt/libtre.git

git clone $URL libtre
pushd libtre
git checkout $COMMIT
autoreconf -vif
CC=/usr/local/osquery-toolchain/usr/bin/clang CFLAGS=-fPIC ./configure --enable-static --disable-shared
cd lib && make && mv .libs/libtre.a ../../../lin/x64/libtre.a
popd

mkdir -p include/tre
cp libtre/lib/*.h include/tre/
