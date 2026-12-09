#!/bin/bash
# Compile the same reproducer sources with clang, to show they are valid C++20 modules code.
# Usage: ./build_clang.sh [path/to/clang++]   (default: /usr/bin/clang++-20)
set -eu
cd "$(dirname "$0")"
CXX=${1:-/usr/bin/clang++-20}
rm -rf pcm
mkdir -p pcm
set -x
# Precompile each module interface to a BMI (.pcm), in dependency order
$CXX -std=c++20 --precompile vec.cppm                                -o pcm/sm.vec.pcm
$CXX -std=c++20 --precompile -fprebuilt-module-path=pcm VisualModel.cppm -o pcm/mplot.visualmodel.pcm
$CXX -std=c++20 --precompile -fprebuilt-module-path=pcm eye.cppm         -o pcm/oces.eye.pcm
# Compile the BMIs to object files
$CXX -std=c++20 -c pcm/sm.vec.pcm                                -o vec.o
$CXX -std=c++20 -fprebuilt-module-path=pcm -c pcm/mplot.visualmodel.pcm -o VisualModel.o
$CXX -std=c++20 -fprebuilt-module-path=pcm -c pcm/oces.eye.pcm         -o eye.o
# Compile the importing TU (this is the step that fails with GCC)
$CXX -std=c++20 -fprebuilt-module-path=pcm -c main.cpp -o main.o
set +x
echo "clang: all four files compiled successfully"
