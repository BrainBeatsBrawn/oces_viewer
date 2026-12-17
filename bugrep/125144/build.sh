#!/bin/bash

set -u
cd "$(dirname "$0")"
CXX=${1:-/opt/gcc-master/bin/g++}
rm -rf gcm.cache
set -x
$CXX -std=c++23 -fmodules-ts -Wall -c a.cc -o a.o
$CXX -std=c++23 -fmodules-ts -Wall -c b.cc -o b.o
$CXX -std=c++23 -fmodules-ts -Wall -c c.cc -o c.o
$CXX -std=c++23 -fmodules-ts -Wall -c d.cc -o d.o
