#!/bin/sh
g++ -o sample main.c \
  -static -static-libgcc -static-libstdc++ \
  -I../liblightgrep/include \
  ../bins/mingw/x64/liblightgrep.a \
  ../bins/mingw/x64/libicuuc.a \
  ../bins/mingw/x64/libicudata.a