#!/bin/bash
set -eu
cd "$(dirname "$0")"
PYTHONPATH=/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools python3 -B build.py
