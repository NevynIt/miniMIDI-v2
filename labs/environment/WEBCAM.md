# Shared bench webcam

The host operator chooses the camera and starts one foreground FFmpeg process. Leave capture off until the bench is framed and everyone in view agrees. Use a dedicated port outside the [USB selector](USB.md). A selected USB port would also expose raw USB access. No video device, microphone or camera controls are passed to Labs.

From this directory on the host, use a readable V4L2 capture device. Prefer its stable by-id path. For a synthetic check, use `./labs.sh webcam --test`.

```sh
ls -l /dev/v4l/by-id/
./labs.sh webcam /dev/video0
```

All lab sessions can read the latest JPEG at `/reference/.webcam/latest.jpg` through the existing read-only bind. FFmpeg publishes two frames per second by atomic replacement. There is no recording history. Check modification time before use and treat a missing or stale frame as unavailable. Stop with Ctrl-C to remove the frame. After a hard crash discard any leftover image before using the bench. Never commit or forward frames.

For browser viewing on the configured host, prefix the start command with `LAB_CAMERA_PROXY=agentbox-caddy-caddy-1`. This adds a temporary read-only file server on the proxy container's own loopback. Only the authenticated Labs route `/minimidi/webcam/` should expose the viewer, with GET and HEAD for the single image and no caching. Stop and start capture again if the proxy container is replaced. Without this option only the local file is shared.

Viewing grants no authority to operate the bench. Match a visible run ID with UART evidence. Do not infer electrical safety or sub-frame timing from an image.

## Verify a visible output

The [bench](BENCH.md) has a fixed, manually focused 640 × 480 view at about two frames per second. Space is tight. Use the existing framing for **the OLED, RGB strip and APC Key 25 pads**. In the setup view the pad grid fills most of the picture, the strip runs along the lower edge and the dark OLED is near the right edge. Check the visible area each time. The breadboard, pin labels and wiring need not be visible. Use the [wiring map](../probe-hub/docs/bench-map.html) for those. The camera has no software focus or lamp control. Leave it and the host capture process alone.

Read `/reference/.webcam/latest.jpg` directly inside Labs with an image viewer or image analysis tool. Reopen the path for every observation. The host replaces the file, so an open descriptor can keep showing the old frame. A signed-in human can also open **Bench camera** from the Labs dashboard at `/minimidi/webcam/`. No camera login or USB device access is needed for the local file.

Check freshness before interpreting a frame. This example reads metadata only and waits for a new frame.

```sh
python3 - <<'PY'
from pathlib import Path
import time
frame = Path('/reference/.webcam/latest.jpg')
first = frame.stat().st_mtime_ns
time.sleep(1.2)
latest = frame.stat()
age = time.time() - latest.st_mtime
if latest.st_mtime_ns <= first or not 0 <= age < 4 or latest.st_size == 0:
    raise SystemExit('Camera stale or empty. Visual check inconclusive.')
print(f'Fresh frame, {age:.2f} seconds old')
PY
```

For an assigned hardware test, choose a pattern the running application supports. Start with a baseline, request a distinct change, then return to baseline. Log a run ID and the UART acknowledgement or MIDI event with the host time. Hold each state for about two seconds and inspect at least two fresh frames taken after the request. Allow for capture delay. Keep the same viewing area for each comparison.

| Target | Useful observation | What to check separately |
| --- | --- | --- |
| B · OLED | Alternate a large inverted block or short run number and its inverse. Check position and clearing. | The screen was dark during setup. Small text and even the controller type remain unverified. A bus acknowledgement alone cannot show what was displayed. |
| B · RGB strip | Walk one dim pixel between two visible positions, change colour and switch it off. | Check direction and colour order. Use only visible pixels. Exposure and glare can obscure hue or merge adjacent lights. |
| APC Key 25 · pads via C | Light one visible pad, move to a second known pad and clear both. Establish orientation from a known corner before mapping rows. | Confirm USB enumeration and MIDI feedback separately. Seeing a pad light cannot verify an incoming key press or release. |

Record expected and observed states, timestamps, frame freshness and any uncertainty in text. Keep images private and out of Git. Mark unavailable, stale, obscured or ambiguous observations **inconclusive**. Use electronic measurements for fast flashes, latency, clock integrity or electrical state. Report audio, storage and SWD results from their own tests.
