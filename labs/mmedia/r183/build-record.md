# R183 • Crossing 1.5 offline build record

Baseline Android 121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838, including R172 (R178/android-delta.txt). MMP1 Crossing 95627 bytes, R178 e4403975 compact player, R179 01c99537 medium with two cache pages, R162 06f5df3c panel and R163 4a34d03c transport. Previous candidates R165 and R166. No PSRAM assumed. REVISION and SHA256SUMS identify this handoff.

|Profile|Flash bytes including reset area|Static SRAM|Heap ceiling bytes after reserving 32768 stack|Offline result|
|---|---:|---:|---:|---|
|waveshare_rp2040_pizero|2025460|202676|34892|M0+ profile, isolated HAT and peer simulation|
|r9_weact|1996464|179736|319976|M33, SDK final-sector helper excluded|
|waveshare_rp2040_zero|2016956|190088|47480|M0+ profile, 80128 flash bytes left|
|yd163|2016940|190088|47480|M0+ profile, 80128 flash bytes left|

## Evidence boundaries

- evidence/adapter.txt covers all four UF2 families, page addresses, content and native descriptors, class replay, dynamic attach, stale tickets, pedal release, reconnect, fallback, monitor packets and watchdog/ROM dispatch. The PiZero host harness additionally covers isolated controls, conflicting buses, page turns 5/9, jump edit, damaged save and boot rollback.
- Each linked ELF runs in Unicorn 2.1.4 (M0 model for M0+, M33 for WeAct). Flash, SD sectors, USB init, locks, GPIO cleanup and watchdog are simulated. Checks 1–6 use exact 59 events and 400000 stereo S16 frames at 48 kHz against R178, zero tolerance. Includes factory capture and overdub, 505342-byte save, stopped restart, playback and Undo. Separate FAT16 run selects 136 programs, probes notes at 0/40/128/135, tests mute, stores AAEEA with 8/16 lengths, tries bank boot without SD then retries with it. Stack observations exclude interrupts. Heap figures are sampled spans.
- evidence/android.txt is the separate R179 replay with Android JNI, all programs and kits rendered, capacity refusal, factory and Pocket comparisons, alternate page views and AAEEA exchange. This validates the shared core and project format. The Android transfer did not traverse physical CDC. Use CDC instead of Android touch, service controls and Files. No touchscreen Grid, clipboard UI or full mixer editor. Select another song by import. APC panel and feedback tested with simulated devices only.
- Up to 12 admitted voices, constrained by layers and memory. One second per stereo take plus one overdub, two 512 KiB project slots. No long continuous recorder. The pack requires read-only SD for playback here. No USB stick filesystem or simultaneous host with bank. Mute gates player output only. Stop external monitor routes separately. Bank removal mid-stream requires reboot. Large arbitrary projects and heap exhaustion remain unqualified.
- No physical access, audio output, flashing or push. Next authorized operator should check identity, isolation, recovery, actual SD stalls, flash erase gaps, USB timing, sustained voices and controller feedback before deployment.

## Repeat from the staged directory

Use Pico SDK 2.1.1 at /opt/pico-sdk with FatFs, Arm GCC 12.2.1, Ninja, CMake, Linux g++ and Python 3. Set UNICORN_PATH to the directory containing the unicorn Python package. JDK 17 for the separate Android check.

```sh
sha256sum --quiet -c SHA256SUMS
export WORK=$(mktemp -d) CROSSING="$PWD"
bash verify.sh
for b in waveshare_rp2040_pizero r9_weact waveshare_rp2040_zero yd163; do
  bash emu.sh "$b"
  cmp "$WORK/$b/release.uf2" "firmware/$b.uf2"
done
bash R179/verify.sh
```

Keep R179 source archive, TimGM6mb GPL-2 notices, Pocket sources, original licences and dependency archives with the package.
