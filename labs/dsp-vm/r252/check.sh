set -eu
cd "$(dirname "$0")"
PYTHONPATH="${PYTHONPATH:-}:../build-r132/tools" python3 -B check.py
sha256sum -c --quiet golden.sha256
