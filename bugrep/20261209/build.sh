#!/bin/bash
# Reproducer for a GCC C++20 modules bug: reading a CMI fails with
#   oces.eye: error: failed to read compiled module cluster N: Bad file data
# Usage: ./build.sh [path/to/g++]   (default: /opt/gcc-master/bin/g++)
set -u
cd "$(dirname "$0")"
CXX=${1:-/opt/gcc-master/bin/g++}
rm -rf gcm.cache
set -x
$CXX -std=c++20 -fmodules -x c++ -c vec.cppm         -o vec.o         || exit 1
$CXX -std=c++20 -fmodules -x c++ -c VisualModel.cppm -o VisualModel.o || exit 1
$CXX -std=c++20 -fmodules -x c++ -c eye.cppm         -o eye.o         || exit 1
$CXX -std=c++20 -fmodules -c main.cpp         -o main.o
