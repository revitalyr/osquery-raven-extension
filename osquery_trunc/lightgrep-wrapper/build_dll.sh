#!/bin/bash

g++ -c LightGrep.cpp -I../third-party/liblightgrep/liblightgrep/include
g++ -shared -o ./x64/Debug/lightgrep-wrapper.dll LightGrep.o -llightgrep -licuuc -L../third-party/liblightgrep/bins/mingw/x64
