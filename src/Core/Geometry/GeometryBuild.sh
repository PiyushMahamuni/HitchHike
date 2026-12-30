#!/bin/bash
set -e
cd  "$(dirname "$0")" || exit
rm -rf build/ install/ log/
mkdir build
cd build || exit
clear 
echo "Running Geometry Build..."
cmake .. 
make -j"$(nproc)"
sudo make install
