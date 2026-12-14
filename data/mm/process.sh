#!/bin/bash

mkdir -p data/mm/csv_out

rm data/mm/velox-head.gltf
rm data/mm/csv_out/*

# Generate gltf.
./build/csv2oces data/mm/csv/velox-head_metadata.csv

mv data/mm/csv/velox-head.gltf data/mm/

cp data/mm/velox-head.gltf data/mm/csv_out

./build/oces2csv data/mm/csv_out/velox-head.gltf
