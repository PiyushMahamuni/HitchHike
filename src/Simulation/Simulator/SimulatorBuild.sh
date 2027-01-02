#!/bin/bash
set -e
# Use the workspace build so Entities and Diagnostics are built first.
cd "$(dirname "${BASH_SOURCE[0]}")/../../.."
exec bash ./Build.sh "$@"
