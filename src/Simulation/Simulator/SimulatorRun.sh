#!/bin/bash
set -e

workspace=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)
viewer="$workspace/build/cmake/install/lib/Simulator/abcd"
if [[ ! -x "$viewer" ]]; then
    echo "Simulator viewer is not installed. Run SimulatorBuild.sh first." >&2
    exit 1
fi
exec "$viewer" "$@"
