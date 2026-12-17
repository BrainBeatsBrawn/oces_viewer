#!/bin/bash

mkdir -p data/m/csv_output

rm data/m/cvelox1.gltf
rm data/m/csv_output/*

# Generate gltf.
./build/src/csv2oces -f data/m/input/cvelox1_metadata.csv

mv data/m/input/cvelox1.gltf data/m/

cp data/m/cvelox1.gltf data/m/csv_output

./build/src/oces2csv -f data/m/csv_output/cvelox1.gltf
