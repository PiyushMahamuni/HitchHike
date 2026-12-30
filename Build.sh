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

cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE="$BUILD_TYPE" -DBUILD_TESTING="$BUILD_TESTING" || {
    echo "Workspace configuration failed; no package builds were attempted." >&2
    exit 1
}
# Let independent packages finish even if another package fails.
case "$(sed -n 's/^CMAKE_GENERATOR:INTERNAL=//p' build/cmake/CMakeCache.txt)" in
    *Makefiles) keep_going=(-- -k) ;;
    Ninja*)     keep_going=(-- -k 0) ;;
    *) echo "Package reporting requires Makefiles or Ninja." >&2; exit 1 ;;
esac
rm -f build/cmake/report-*.built
status=0
cmake --build build/cmake --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}" "${keep_going[@]}" 2>&1 | tee build.log || status=$?

built=()
failed=()
blocked=()
while read -r package dependencies; do
    if [[ -f "build/cmake/report-$package.built" ]]; then
        built+=("$package")
        continue
    fi
    for dependency in $dependencies; do
        if [[ ! -f "build/cmake/report-$dependency.built" ]]; then
            blocked+=("$package")
            continue 2
        fi
    done
    failed+=("$package")
done < build/cmake/packages.tsv
{
    echo "Built (${#built[@]}): ${built[*]:-none}"
    echo "Failed (${#failed[@]}): ${failed[*]:-none}"
    echo "Blocked by dependencies (${#blocked[@]}): ${blocked[*]:-none}"
} | tee -a build.log
if (( status != 0 )); then exit "$status"; fi

if [ "$TEST" = true ]; then
    ctest --test-dir build/cmake --output-on-failure --no-tests=error | tee test.log
fi
