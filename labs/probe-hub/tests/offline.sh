#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Isrc tests/core.cpp src/core.cpp src/dap.cpp -o build/core-test
build/core-test
g++ -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Isrc -DHUB_SIDES tests/core.cpp src/core.cpp src/dap.cpp -o build/sides-test
build/sides-test
g++ -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Isrc -DHUB_BENCH tests/core.cpp src/core.cpp src/dap.cpp -o build/bench-test
build/bench-test
g++ -std=c++17 -Wall -Wextra -Werror -O2 -Isrc tests/yd.cpp -o build/yd-test
build/yd-test
g++ -std=c++17 -Wall -Wextra -Werror -O2 -Isrc -DHUB_PANEL tests/yd.cpp -o build/panel-test
build/panel-test
g++ -std=c++17 -Wall -Wextra -Werror -O2 -Isrc -DHUB_PANEL -DHUB_WORKBENCH tests/yd.cpp -o build/workbench-test
build/workbench-test
g++ -std=c++17 -Wall -Wextra -Werror -O2 -Isrc tests/console.cpp src/core.cpp -o build/console
g++ -std=c++17 -Wall -Wextra -Werror -O2 -Iexperiments tests/stamps.cpp -o build/stamps-test
build/stamps-test
PYTHONPATH=host python3 -m unittest discover -s tests -v
for elf in artifacts/zero/*.elf; do python3 tests/check_usb.py "$elf"; done
g++ -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -no-pie -Isrc -DSIM_TEST src/{core,dap,sim}.cpp -o build/session-test
build/session-test
g++ -std=c++17 -Wall -Wextra -Werror -O2 -Isrc tests/load.cpp src/core.cpp -o build/load-test
build/load-test
