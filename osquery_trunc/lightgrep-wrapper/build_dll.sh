#!/bin/bash

RESULT=./x64/Debug/liblightgrep-wrapper.dll
BOOST_ROOT=/c/Projects/osquery/osquery_trunc/third-party/boost
rm $RESULT
g++ -c LightGrep.cpp -I../third-party/liblightgrep/liblightgrep/include -I$BOOST_ROOT -DBOOST_ERROR_CODE_HEADER_ONLY
g++ -shared -o $RESULT LightGrep.o \
			-llightgrep -licuuc  \
			-L../third-party/liblightgrep/bins/mingw/x64 \
			-L../osquery_trunc/third-party/lib/MinGW/x64
