#!/bin/bash

mkdir -p data/m/csv_output

rm data/m/velox-head.gltf
rm data/m/csv_output/*

# Generate gltf.
./build/src/csv2oces -f data/m/input/velox-head_metadata.csv

mv data/m/input/velox-head.gltf data/m/

cp data/m/velox-head.gltf data/m/csv_output

./build/src/oces2csv -f data/m/csv_output/velox-head.gltf
