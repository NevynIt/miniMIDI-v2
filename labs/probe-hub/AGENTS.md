# Pico Debug Hub

Read [the implementation brief](BRIEF.md) in full. This lab builds a headless hardware tool. Its primary deliverables are the RP2040 probe firmware and Python CLI. Preserve the official debugprobe baseline, licensing, CLI compatibility and known-good images. Keep the browser workbench on port 8113 independent of the USB control path. Do not expose debug, reset or update commands over HTTP.

Read the [shared handback](../environment/BENCH.md) and [installed pin table](docs/wiring.md#long-edges-only) first. Use the `bench` profile for this harness. The original task’s candidate pins and historical commissioning IDs are obsolete here. Use the [read-only verification procedure](../environment/WEBCAM.md#verify-a-visible-output) for B’s display and strip and C’s APC pads.

Build and test offline first. The shared bench's current debug probe is in service. Do not reflash it or operate targets without an exclusive assignment. Report physical checks separately and retain physical BOOTSEL recovery.

The upstream reference is mounted read-only at `/reference/debugprobe` (Raspberry Pi debugprobe v2.3.1). Work in `/workspace/labs/probe-hub/labs/probe-hub` on `labs/probe-hub`. Commit locally for host-side publishing.
