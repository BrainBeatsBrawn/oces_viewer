# GCC modules bug: "failed to read compiled module cluster N: Bad file data"

Reduced from the `oces_viewer` build in `bgcc/`, which failed in `oces_viewer.cpp` with:

    oces.eye: error: failed to read compiled module cluster 1124: Bad file data

The names (`sm::vec`, `angle`, `mplot::NavMesh::traverse_triangles`, `compute_fov_max`,
`cursorpos`, modules `sm.vec`, `mplot.visualmodel`, `oces.eye`) are those from the original code.

## Reproduce

    ./build.sh                      # uses /opt/gcc-master/bin/g++
    ./build.sh /opt/gcc-16.2/bin/g++

Output (the last step, compiling main.cpp, fails):

    In module imported at main.cpp:1:1:
    oces.eye: error: failed to read compiled module cluster 2: Bad file data
    oces.eye: note: compiled module file is 'gcm.cache/oces.eye.gcm'
    main.cpp:5:14: fatal error: failed to load pendings for 'sm::vec'

## Shape of the bug

* `sm.vec` exports a class template whose member function contains a lambda.
* Two separate modules (`mplot.visualmodel` and `oces.eye`) each implicitly instantiate
  that member function for the same specialisation (`sm::vec<float>::angle`).
* A TU imports both modules and then needs `sm::vec<float>`. Loading the pending
  specialisation from the second module's CMI fails with "Bad file data".
* Import order doesn't matter; swapping it just changes which module is named in the error.
* Optimisation and debug flags don't matter (-O0/-O3, -g).
* Without the lambda (e.g. an empty `angle()` body) the bug goes away.

## Compiler versions tested (-std=c++20 -fmodules-ts)

| Version                     | Result |
|-----------------------------|--------|
| 14.3.0                      | OK     |
| 15.2.0                      | OK     |
| 15.3.1                      | FAIL   |
| 16.0.1, 16.1.0, 16.2.1      | FAIL   |
| 17.0.0 20261204 (master)    | FAIL   |

So it is a regression that appeared between 15.2 and 15.3 (presumably a backported change).

## Clang accepts the same code

    ./build_clang.sh                # uses /usr/bin/clang++-20

clang 20.1.2 compiles all four files, including main.cpp, without errors. This shows the
code is valid C++20 modules code and the failure is a GCC bug.
