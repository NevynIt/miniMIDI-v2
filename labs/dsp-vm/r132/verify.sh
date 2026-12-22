#!/usr/bin/env bash
# Offline rebuild. Never boots or attaches to a device. Unicorn requirements
# are identical to R35. Rerun the browser checks separately against the lab.
set -euo pipefail
cd "$(dirname "$0")/.."
source r132/flags.sh
stop_check
export PYTHONPATH="$out/tools:${PYTHONPATH:-}"
python3 -B -c 'import unicorn; assert unicorn.__version__=="2.1.4"'
bash r132/pack.sh
bash r132/check.sh
bash r132/usb.sh | tee "$out/usb.log"
cmp "$out/usb.log" r132/results/folder.txt
cmp "$out/growth.csv" r132/results/growth.csv
bash r132/arm.sh
python3 -B r132/emulate.py | tee "$out/arm.txt"
cmp "$out/arm.txt" r132/results/arm.txt
(cd "$out" && sha256sum -c ../r132/results/player.sha256 && (cd folder && sha256sum -c --quiet ../files.sha256))
bash r132/web.sh --prepared
