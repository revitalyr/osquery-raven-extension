#!/bin/bash

git clone https://github.com/sleuthkit/sleuthkit.git sleuthkit
pushd sleuthkit
# 4.6.6
git checkout 83edeb5394d1d3159b9e6c145f24f1047fb6aec9
patch -p1 < ../tsk_os.h.patch
cp ../tsk_incs.h tsk/
mv tsk ..
popd
rm -rf sleuthkit
