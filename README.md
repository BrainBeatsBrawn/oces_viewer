# oces_viewer

![Windows 25 build test](https://github.com/BrainBeatsBrawn/oces_viewer/actions/workflows/windows-cmakevstudio-2025.yml/badge.svg)
![Mac OS homebrew clang build test](https://github.com/BrainBeatsBrawn/oces_viewer/actions/workflows/mac-cmakeninja-clang.yml/badge.svg)
![Ubuntu clang 20 build test](https://github.com/BrainBeatsBrawn/oces_viewer/actions/workflows/ubuntu-cmakeninja-clang20.yml/badge.svg)
![Ubuntu clang 22 build test](https://github.com/BrainBeatsBrawn/oces_viewer/actions/workflows/ubuntu-cmakeninja-clang22.yml/badge.svg)
![Ubuntu gcc 15 build test](https://github.com/BrainBeatsBrawn/oces_viewer/actions/workflows/ubuntu-cmakeninja-gcc15.yml/badge.svg)

This repository provides a (draft) library module `oces::reader` and a couple of programs for reading Open Compound Eye Standard (OCES) files.
Open Compound Eye Standard was created by Blayze Millward during his PhD work with Mike Mangan at The University of Sheffield.
This reader does not yet provide a full implementation of the [draft standard](https://github.com/BrainBeatsBrawn/open-compound-eye-standard), which is described in Blayze's [thesis](https://etheses.whiterose.ac.uk/id/eprint/37113/).

* **oces2cray** Opens an OCES file and outputs the ommatidia data in libcompound-ray's CSV 'eye file format' to stdout
* **oces_viewer** Opens an OCES file and visualizes the eye and head.

![Screenshot of Velox head and eyes](https://github.com/BrainBeatsBrawn/oces_viewer/blob/main/images/oces_montage.png?raw=true)


## Getting the code

Clone this repo from github with submodules.

```bash
git clone git@github.com:BrainBeatsBrawn/oces_viewer
cd oces_viewer
git submodule init
git submodule update
```

The submodules are: [BrainBeatsBrawn/craysim](https://github.com/BrainBeatsBrawn/craysim), [sebsjames/mathplot](https://github.com/sebsjames/mathplot), [sebsjames/maths](https://github.com/sebsjames/maths), [args](https://github.com/Taywee/args) and [tinygltf](https://github.com/sebsjames/tinygltf).


## Build tools

To compile oces_viewer, you need:

* clang-20 or higher.
* cmake version 3.28.5 or higher. Either `apt install cmake` on Ubuntu 25+ or download and build cmake from the cmake.org download page (it's an easy, reliable compile).
* ninja (`apt install ninja-build`)


## Build

Do a cmake build

```bash
cd oces_viewer
mkdir build
pushd build
CXX=clang++-20 cmake .. -GNinja
ninja
popd
```

## Run the program

To see command line options:
```bash
./build/oces_viewer -h
```

To view the velox-head data:
```bash
./build/oces_viewer -f data/velox-head.gltf -r 0.0002 -c -0.00054,-0.00009,-0.00002 -x1,0,0 -o0.2 -s -y
```

Some parts of the visualization can be toggled with key presses.
Try 'v' to see the field of view, 'f' for the horizonal and vertical fields of view and 'i' to toggle the head. 'h' will give you a list on stdout.