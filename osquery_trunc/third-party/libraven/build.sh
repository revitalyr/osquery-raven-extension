#!/bin/sh

set -e

g++ -c -DBUILDING_RAVEN_DLL -I../liblightgrep/liblightgrep/include -o raven.o raven.cpp

rm -rf lib/mingw
mkdir -p lib/mingw/x64

g++ -shared -o lib/mingw/x64/libraven.dll raven.o -Wl,--out-implib,lib/mingw/x64/libraven.a \
  -static -static-libgcc -static-libstdc++ \
  ../liblightgrep/bins/mingw/x64/liblightgrep.a \
  ../liblightgrep/bins/mingw/x64/libicuuc.a \
  ../liblightgrep/bins/mingw/x64/libicudata.a

rm -f raven.o