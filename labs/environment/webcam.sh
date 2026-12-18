#!/usr/bin/env bash
# One foreground capture on the host. Labs already mount the parent read-only.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
case "${1:-}" in
    --test) input=(-re -f lavfi -i testsrc2=size=640x360:rate=2) ;;
    /dev/video*|/dev/v4l/by-*)
        device=$(realpath -e -- "$1")
        [[ "$device" =~ ^/dev/video[0-9]+$ && -c "$device" && -r "$device" ]] ||
            { echo "Select a readable V4L2 capture device." >&2; exit 1; }
        input=(-f v4l2 -i "$device") ;;
    *) echo "Usage: ./labs.sh webcam /dev/v4l/by-id/DEVICE | --test" >&2; exit 2 ;;
esac
umask 077
dir="$PWD/.state/references/.webcam"
mkdir -p "$dir"
exec 9>.state/webcam.lock
flock -n 9 || { echo "Bench camera already in use" >&2; exit 1; }
cleanup() {
    if [[ -n ${capture:-} ]]; then
        kill "$capture" 2>/dev/null || true
        wait "$capture" || true
    fi
    rm -f -- "$dir/latest.jpg" "$dir/latest.jpg.tmp"
    if [[ -n ${viewer:-} ]]; then docker stop -t 2 "$viewer" >/dev/null || true; fi
}
trap cleanup EXIT
trap 'exit 130' INT TERM HUP
rm -f -- "$dir/latest.jpg" "$dir/latest.jpg.tmp"
# Optional private HTTP origin only on the authenticating proxy's own loopback.
if [[ -n ${LAB_CAMERA_PROXY:-} ]]; then
    image=$(docker inspect --type container -f '{{.Image}}' "$LAB_CAMERA_PROXY")
    # The Caddy image marks its binary with NET_BIND_SERVICE. Run as the frame owner.
    viewer=$(docker run --rm -d --name minimidi-camera-view --read-only --cap-drop ALL --cap-add NET_BIND_SERVICE \
        --user "$(id -u):$(id -g)" --security-opt no-new-privileges --tmpfs /data:mode=1777,size=1m \
        --network "container:$LAB_CAMERA_PROXY" --mount "type=bind,src=$dir,dst=/frames,readonly" \
        --entrypoint caddy "$image" file-server --root /frames --listen 127.0.0.1:18114)
    sleep 0.3
    [[ $(docker inspect -f '{{.State.Running}}' "$viewer") == true ]] || exit 1
fi
ffmpeg -nostdin -hide_banner -loglevel error "${input[@]}" -an -vf fps=2 \
    -threads 1 -q:v 3 -f image2 -update 1 -atomic_writing 1 "$dir/latest.jpg" &
capture=$!
wait "$capture"
