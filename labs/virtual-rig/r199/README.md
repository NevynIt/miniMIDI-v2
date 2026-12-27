# Circuit listening desk · R199

[Hosted review](https://ai.dweomyr.it/minimidi/virtual-rig/r199/) · [Studio playlist](https://ai.dweomyr.it/minimidi/usb-descriptors/circuit/) · [Tracks presets](https://ai.dweomyr.it/minimidi/virtual-rig/r199/patch.html)

Start with Glass stairs, Play original, Enable sound, Play change and Stop. Use Studio for arrangements. Obtain the [Tracks](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) and [Rhythm](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) ZIPs privately from Novation. Select both under Open both ZIPs or NCS. Wait for 47 projects before Play all. The selector was empty at 1.2 seconds and populated at 4 seconds in separate runs. Official files only. Jill's own copies were unavailable.

## Import audit

All routes relative to /minimidi/. Chromium used the file chooser and checked visible options. See controls.txt and desk.txt. No persistent empty session selector reproduced on supported official inputs.

| Entry and control | Tracks | Rhythm | Together |
|---|---|---|---|
| usb-descriptors/circuit/ · Open both ZIPs or NCS |31|16|47|
| virtual-rig/r191/ · Open NCS, CPB or ZIP |63 sessions and banks|16|single|
| sequencer/circuit.html · Open NCS or ZIP |31|16|single|
| patchbay/r196/ · Sessions, Grid FX or Pack ZIP |31|17 including Grid FX|Choose one ZIP up to 64 MiB|
| object-store/?exchange · Local source |31|16|single|
| virtual-rig/r199/patch.html · Tracks ZIP or CPB |32 banks, 245 preset options across banks|explicit samples-only guidance|single|
| R194/index.html · Local Tracks bank, staged original |0, Unknown bank length|0, Unknown bank length|CPB only|
| mmedia/assets/recorder.html |WAV or unzipped folder|same|no ZIP|
| apc-emulator/circuit/ |NCS, CPB, SYX or folder|same|no ZIP|

Original R194 tested locally because the DSP service on 8101 was unavailable. R199 adds the ZIP reader in its own copy. No sibling service changed. Two R194 records previously reported silent remain a separate sound question. Hosted links tested at serving origins, including the Labs prefix on 8106. No authenticated edge test.

## Playback and exchange

listen.txt lists all 47 transports. scenes.json has measured PCM peaks and timing per scene. All 445 buffers nonzero, no missing samples, rejected or silent synth parts. 193880834 frames. Browser source start durations shortened to 52 ms after complete buffer synthesis to exercise queue completion. This skips normal scene lookahead and cannot establish gapless playback. Mono mix, estimated scene order, boundary resets, seeded probability, no mixer automation or FX. All 31 Tracks projects use approximate synthesis. Rhythm sample defaults disputed on RMR 2, 3, 4, 6, 7, TAETRO 2 and HD 2 with 4, 48, 6, 56, 2, 22 and 112 hits respectively. See desk table for every project.

R197 4f1cd449 and R198 200f9586. Four first sessions. Tracks → MMP1 and Rhythm → MMP1 retained exact ZIP and NCS. MMP1 → Tracks and MMP1 → Rhythm recovered originals and first-pattern projections on matching templates yielded zero changed bytes. Tracks → Rhythm kept 6/6, 3/3 and 15/23 notes. Rhythm → Tracks kept 5/5. These are first-lane projections only. Real cross-template copies change global tempo and leave other parts in place. No sample or patch translation. Truncated NCS, corrupt MMP and broken ZIP rejected. Shared checks 2–6 are partial software evidence only.

One observed JS heap 109000000 bytes, WASM 18153472 bytes. checks.txt measured 30000 hosted voice.next blocks including periodic six-note dispatch and peak scans. One missed 0.667 ms at 48 kHz, max 3.3 ms, p99 about 0.1 ms with coarse browser clocks. No hard realtime guarantee or board inference. Keep preparation off the audio thread.

## Reproduce

Extract Circuit-desk.zip and run python3 -m http.server 8199 --bind 127.0.0.1 there. Open http://127.0.0.1:8199/. Full Studio companion, documentation and acquisition links require network. Embedded demo notices retained. R191 integrates R187–190. R194 embedded in the preset page and Studio. Original examples only, no vendor media included.

From /mnt/data/Circuit/R199 with sibling staged handoffs and official files under /tmp/minimidi-circuit, run node listen.cjs > listen.txt, node check.cjs > checks.txt, python3 build.py, node controls.cjs > controls.txt and node desk.cjs > desk.txt. Requires local Playwright Chromium and hosted lab services. Copy site/ to build/r199 alongside the updated r11 server modules in the existing Labs build. gallery/ is the separate static distribution.

Future authorized exchange only. Record firmware, Components version, original tree hashes and one unchanged save control. On separate copies change only Tracks Factory first active pitch 55 to 57 at byte 772 or Rhythm DN 1 velocity 96 to 48 at byte 743. Compare tree copies with R191 rig.py diff. Reject unexplained deltas. After separate device authorization verify listing, reload, note timing, sample selection and a second export against control. Never install synthetic probes. No physical acceptance claimed.
