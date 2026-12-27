set -eu
cd "$(dirname "$0")"
export PYTHONPATH="/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools:${PYTHONPATH:-}"
python3 -B replay.py
sha256sum -c images
gcc -Wall -Werror -Ibuild test.c -o build/test
build/test < build/pulse0.bin
