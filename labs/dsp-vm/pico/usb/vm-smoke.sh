#!/bin/sh
set -eu
mkdir -p build
make native
python3 host/export.py artifacts/six.json
python3 host/deploy.py --ram artifacts/vm/prism-pico-ram.uf2
trap 'python3 host/deploy.py --ram --reset' EXIT
python3 host/engine.py --events artifacts/vm/prism.json --lane 3 --expect 1 2 3 --seconds 12 --out build/prism
python3 vm-lab/pico/usb/check.py build/prism
python3 host/deploy.py --ram --reset
trap - EXIT
