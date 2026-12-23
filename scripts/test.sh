#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
bash -n scripts/build.sh
python3 tests/config.py
