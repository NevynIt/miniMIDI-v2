#!/bin/bash
# Host checks only. No probe, USB or audio access.
set -euo pipefail
cd "$(dirname "$0")/.."
export PYTHONDONTWRITEBYTECODE=1
bash r39/build.sh r81
bash r81/model.sh
python3 r81/trial.py
python3 r81/archive.py
python3 r81/test.py
node --check r81/view.js
