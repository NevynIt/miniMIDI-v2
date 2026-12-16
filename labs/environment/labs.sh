#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
compose() { docker compose "$@"; }
agent() { compose exec -u agent labs "$@"; }
case "${1:-help}" in
    prepare) python3 prepare-references.py; compose build ;;
    up) python3 prepare-references.py; compose up -d --no-build ;;
    login) agent codex login --device-auth ;;
    pair) agent codex remote-control start >/dev/null; agent codex remote-control pair ;;
    status) compose ps; compose exec -T -u agent labs codex login status || true ;;
    logs) compose logs -f labs ;;
    shell) agent bash ;;
    lab) shift; agent lab-worktree "$@" ;;
    fetch) agent lab-worktree fetch ;;
    stop) compose stop ;;
    restart) compose restart ;;
    *)
        printf '%s\n' "Usage: $0 {prepare|up|login|pair|status|logs|shell|lab NAME|fetch|stop|restart}" ;;
esac
