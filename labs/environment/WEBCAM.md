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
