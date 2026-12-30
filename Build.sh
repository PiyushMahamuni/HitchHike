#!/bin/bash
set -e
set -o pipefail

CLEAN=false
TEST=false
BUILD_TYPE=""

for arg in "$@"; do
    case "$arg" in
        --clean) CLEAN=true ;;
        --test)  TEST=true ;;
        *)       BUILD_TYPE="$arg" ;;
    esac
done

if [ -z "$BUILD_TYPE" ]; then
    BUILD_TYPE="Release"
fi

if [ "$CLEAN" = true ]; then
    echo "Cleaning previous build..."
    rm -rf build/cmake
fi

if [ "$TEST" = true ]; then
    BUILD_TESTING="ON"
else
    BUILD_TESTING="OFF"
fi

cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE="$BUILD_TYPE" -DBUILD_TESTING="$BUILD_TESTING"
cmake --build build/cmake --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}" 2>&1 | tee build.log

if [ "$TEST" = true ]; then
    ctest --test-dir build/cmake --output-on-failure --no-tests=error | tee test.log
fi
