#!/bin/sh
cd "$(dirname "$0")" && g++ -O2 -std=c++17 -Wall -Wextra -shared -fPIC -o test/libradiolim.so test/capi.cpp
