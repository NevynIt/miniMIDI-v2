set -eu
export PYTHONPATH=${UNICORN_PATH:-/workspace/labs/probe-hub/labs/probe-hub/build/yd-pre-console/emul}
python3 -B emulate.py "$WORK" "$1"
