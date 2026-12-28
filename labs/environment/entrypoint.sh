#!/usr/bin/env bash
set -euo pipefail
if [[ $(id -u) == 0 ]]; then
    install -d -o agent -g agent -m 700 "$XDG_RUNTIME_DIR"
    chown agent:agent /workspace /home/agent
    exec setpriv --reuid=agent --regid=agent --init-groups "$0" "$@"
fi
umask 077
mkdir -p "$CODEX_HOME" /workspace/labs
if [[ ! -e "$CODEX_HOME/config.toml" ]]; then
    cp /opt/lab/agent.toml "$CODEX_HOME/config.toml"
fi
lab-worktree init
case "${LAB_INITIAL:-all}" in
    all) lab-worktree all ;;
    none) ;;
    *) lab-worktree "$LAB_INITIAL" ;;
esac
# Virtual audio for Chromium, capture and analysis; no physical devices.
if pulseaudio --start --exit-idle-time=-1; then
    if ! pactl list short sinks | grep -qw lab_audio; then
        pactl load-module module-null-sink sink_name=lab_audio >/dev/null || true
    fi
    pactl set-default-sink lab_audio || true
    pactl set-default-source lab_audio.monitor || true
else
    echo "Virtual audio unavailable; offline audio rendering still possible." >&2
fi
cd /workspace/miniMIDI-v2
# Contracts uses the reviewed web tree in the primary Labs checkout.
python3 -u -m http.server 8112 --bind 0.0.0.0 --directory labs/contract-design/web &
contracts_pid=$!
# The C++ guide has a separate Labs route and publication tree.
python3 -u -m http.server 8114 --bind 0.0.0.0 --directory labs/minimidi-cpp/web &
cpp_pid=$!
# Hardware Designer is maintained in the primary checkout.
python3 -u -m http.server 8115 --bind 0.0.0.0 --directory configurator/web &
configurator_pid=$!
shutdown() {
    trap - TERM INT
    kill "$configurator_pid" "$cpp_pid" "$contracts_pid" 2>/dev/null || true
    codex remote-control stop || true
    pulseaudio --kill || true
    exit 0
}
trap shutdown TERM INT
echo "Worktrees ready. Waiting for Codex login (labs.sh login)."
until codex login status >/dev/null 2>&1; do
    sleep 5 & wait $!
done
echo "Starting Codex Remote Control. Use labs.sh pair for phone pairing."
until codex remote-control start >/dev/null; do
    echo "Remote Control startup failed; retrying in 20s." >&2
    sleep 20 & wait $!
done
echo "Codex Remote Control started."
# Managed daemon start is idempotent and uses the saved remote-control setting.
# This keeps the daemon running without repeatedly restarting healthy sessions.
while true; do
    sleep 60 & wait $!
    if codex login status >/dev/null 2>&1; then
        codex app-server daemon start >/dev/null || echo "Codex daemon restart/check failed." >&2
    fi
done
