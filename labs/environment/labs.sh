#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
compose() { docker compose "$@"; }
agent() { compose exec -u agent labs "$@"; }
skills() { compose exec -T -u agent labs python3 - < install-skills.py; }
require_usb() {
    for dir in usb serial sound; do
        [[ -d /dev/minimidi-labs/$dir ]] || {
            echo "Select the Pico and probe once with ./labs.sh usb-setup." >&2
            exit 1
        }
    done
}
case "${1:-help}" in
    prepare) python3 prepare-references.py; compose build ;;
    up) require_usb; python3 prepare-references.py; compose up -d --no-build; skills ;;
    skills) skills ;;
    webcam) shift; exec ./webcam.sh "$@" ;;
    usb-list) python3 usb-host.py list ;;
    usb-setup) sudo python3 usb-host.py select ;;
    login) agent codex login --device-auth ;;
    pair) agent codex remote-control start >/dev/null; agent codex remote-control pair ;;
    status) compose ps; compose exec -T -u agent labs codex login status || true ;;
    logs) compose logs -f labs ;;
    shell) agent bash ;;
    lab) shift; agent lab-worktree "$@" ;;
    fetch) agent lab-worktree fetch ;;
    stop) compose stop ;;
    restart) require_usb; compose restart ;;
    *)
        printf '%s\n' "Usage: $0 {prepare|up|login|pair|status|logs|shell|lab NAME|fetch|stop|restart|usb-list|usb-setup|webcam DEVICE|skills}" ;;
esac
