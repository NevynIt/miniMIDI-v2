#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/build"
source r119/flags.sh
g++ -std=c++20 -O2 "${flags[@]}" -I../../r104 ../sim.cpp "${live[@]}" -o rehearse
stdbuf -oL ./rehearse
g++ -std=c++20 -DHOST -O2 "${flags[@]}" -I../../r104 ../sim.cpp ../host.cpp "${live[@]}" -o alpha-sim
