#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-r86/r68
apc=baf530e65e5ced8980ce451dff2138fc20febbae
git show "$apc":labs/apc-emulator/r68/picker.hpp >build-r86/r68/picker.hpp
git show "$apc":labs/apc-emulator/web/map/replay.json >build-r86/r68/replay.json
bash r69/prepare.sh
