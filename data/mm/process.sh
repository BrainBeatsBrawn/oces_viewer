#!/bin/bash

mkdir -p data/mm/csv_output

rm data/mm/velox-head.gltf
rm data/mm/csv_output/*

# Generate gltf.
./build/src/csv2oces -f data/mm/input/velox-head_metadata.csv

mv data/mm/input/velox-head.gltf data/mm/

cp data/mm/velox-head.gltf data/mm/csv_output

./build/src/oces2csv -f data/mm/csv_output/velox-head.gltf
