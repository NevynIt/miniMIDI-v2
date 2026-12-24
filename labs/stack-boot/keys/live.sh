set -eu
cd "$(dirname "$0")"
FULL=1 bash swapped.sh
cd build/work
if ! python3 -c 'import unicorn' 2>/dev/null; then
 export PYTHONPATH=/workspace/labs/probe-hub/labs/probe-hub/build/yd-pre-console/emul
fi
python3 ../../cost.py ws177
