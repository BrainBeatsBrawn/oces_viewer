#!/bin/bash

mkdir -p data/mm/csv_output

rm data/mm/cvelox1.gltf
rm data/mm/csv_output/*

# Generate gltf.
./build/src/csv2oces -f data/mm/input/cvelox1_metadata.csv

mv data/mm/input/cvelox1.gltf data/mm/

cp data/mm/cvelox1.gltf data/mm/csv_output

./build/src/oces2csv -f data/mm/csv_output/cvelox1.gltf
