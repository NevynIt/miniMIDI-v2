# R144 · Stage the answering quartet for R123

**R144 was offline.** The [R123 panel report](../r123/README.md) covers the
later wired test, single-strip Alpha build, timing limits and travel restore.
The original R144 build recipe is at commit e3ced4dbfe25. Current arm.sh
builds the verified R123 quartet. Follow current primary BENCH and R9-NIGHT
handbacks under a separate hardware assignment. Keep this archive
private. Only the simulator and opt-in digital preview are served on the lab
page. No USB host, storage, local I²S, amplifier, microphone or playback
service is part of these images. GP18–21 stay unused.

## Run now without a board

From labs/stack-boot/r144 in the shared clone with the pinned commits available,
use the lab SDK 2.1.1 and Emscripten environment.

```sh
bash pins.sh
bash native.sh
bash wasm.sh
node check.cjs
bash arm.sh
python3 -B package.py
/opt/browser-venv/bin/python -Bu private.py
```

The last command starts an independent native quartet and drives the private
browser controls in muted Chromium. No serial port opens. Add --window for
manual operation with a display. For the public rehearsal use
/minimidi/stack-boot/r144.html on port 8102. The read-only server is
../r28/serve.py. Run browser.py with the same Python environment against
that server. Start the rehearsal with the octave alone. While D minor holds,
select all parts, choose Long, apply, cut Charlie and request Short. Check
the rejection, select Dry only, restore Charlie and reapply. Solo individual
parts. The preview plays up to two seconds of recent monitor data. Public
WASM lives in its browser tab. The independent native and panel transports
do not depend on the browser for timing.

## Evidence and bounds

- [Native trace](results/native.txt) gives eight identical WASM state and
  mix-hash checkpoints. Sanitized host run matched. The held three-note
  chord kept exactly three Bravo attacks through the revision change.
  B entered at source block 135, all four agreed for block 635, with
  144 frames of B/C alignment. An old base was rejected. With C cut,
  votes 11 of required mask 15 left revision 3 unchanged. Dry monitor
  matched Alpha exactly. A later fresh change reached revision 4.
- In a second run C's callback and lane vanished for 500 ms. Compared
  all 384,000 stereo dry frames to a separate dry-only take, including
  200 ms on the forced dry path. No differences, dry holes, event drops
  or main clips. Delta changed boot 616 to 617, missed its old job,
  rebound and returned four notes on a later bar. All 384 single-bit
  corruptions of its allocation request failed. The simulated GP2/3
  transaction takes 14 blocks. See R123 for board timing.
- [Browser checks](results/browser.txt) ran at 360 and 1280 pixels.
  [Independent simulation](results/closed.txt) includes the command log,
  four nonzero stem peaks and advancing transport and mixed-sample hash
  after closing Chromium. This is scripted browser operation.
- [Image sizes and exact hashes](results/arm.txt) cover all four builds.
  build/R144-private.zip holds the same UF2s, SHA256SUMS and this runbook.
  Alpha, Bravo and Charlie use SRAM execution at 120 MHz and R109's high+4
  GP5 receiver on Alpha. The public simulation keeps the original mixer.
  The panel build runs the same score on one specialized strip.

## Endpoint map and R123 commands

| Endpoint | Private image | Role |
|---|---|---|
| A · RP2350B | build/r9_weact/q_A.uf2 | Sole musical control via native USB CDC. APC Live held Reed, R117 coordinator, mix, Halo renderer, GP4, clocks GP8/9 |
| B · RP2040 | build/pico/q_B.uf2 | R119 four-voice octave on GP6, UART service on P1 |
| C · RP2040 | build/pico/q_C.uf2 | R119 wet-only stereo return on GP5, UART service on P4 |
| D · RP2040 | build/pico/q_D.uf2 | Vote144, resident **application only** at 0x10010000, 40960 bytes padded. P3 resident updater only. GP2/3 I²C1 100 kHz address 0x34, no TDM or USB connection |

1. R123 operator only. Pin the actual identities and current recovery builds.
   Verify the archive checksums. For Delta use Probe Hub bringup/delta check,
   install and status per BENCH. Preserve the resident and the prior Halo104
   app. Prove its next P3 update route separately. Vote144 adds explicit
   approval to the existing note job. Halo104 alone cannot vote for this edit.
   Never send Delta a full-board UF2. A/B/C retain id, ping, reboot, bootsel
   and watchdog. The firmware gates arm on the pinned R95 UID per role.
2. Use LF at 115200. Collect id and panel on A/B/C while idle. Require
   fixture=R144, expected role, ready=1, nonzero gen and released pins.
   Collect D id and halo before clocks. Use the actual decimal A, B and C
   generations in the same **arm RUN BLOCKS GEN_A GEN_B GEN_C** command on
   B, C then A within 15 s. RUN is fresh, increasing and nonzero. Use
   16000 blocks for an initial run or 60000 for a browser pass, maximum
   120000. No autonomous startup. Close the setup clients.
3. For the physical browser path only, set ALPHA_UID to the verified full
   uppercase ID. Run the private.py command above with **--r123 CLAIM**
   only after arm. It verifies the active assignment and exact Alpha USB
   5-1 identity and checks the panel reply. It drives a fresh take with
   Playwright by default. Add --window for manual controls instead.
   Chromium is muted and its local files are supplied in memory. There
   is no HTTP to hardware bridge. The callback admits only the commands
   below. For mechanical setup and post-take stats use the separate
   consoles. The UI never arms, programs or resets a board.
4. Manual alternative on A USB after arm. Read state until D generation
   is nonzero. Send **edit 1 1 2 0**, wait for applied revision 2, then
   **edit 2 2 14 1**. Confirm applied 3 with need=got=15. Try **edit 3 2 0 0**
   for stale. Send **cut 4**, then **edit 4 3 14 0**. Expect missing with
   mask 11 received. **dry** selects the aligned local monitor immediately
   regardless of outstanding votes. **cut 0** restores the ingress.
   **edit 5 3 14 0** needs fresh votes, then **mix**. Use **solo 1** to
   **solo 4** for A through D. Cut masks only a return and vote at A.
   It does not reboot or remove hardware. Dry is a monitor override. A
   unanimous edit with parts 0 retires the allocations.
5. Panic on A stops clocks and clears the local mix. Followers release on
   loss of clock. Check every board independently. If a follower misses
   a commit, keep dry and start a fresh run. Use stats after the take
   on A/B/C and halo on D. Capture each boot, timing, work, rejects, late
   publications, flags and deadline misses. Check panel running=0 oe=0,
   the required recovery images and verified idle before physical handback.
   See the R123 report for measured load, worker withdrawal and recovery.
   Mid-take Delta generation change remains a simulation here.

### State decoding

Q followed by decimal fields except the result word. Block, revision,
request, target, applied ID, result, needed mask, received mask, live parts,
room, cut, solo, dry override, held count, accepted answers, valid B and C
returns, dry/publish errors, main clips, D generation, cumulative peaks
for main/A/B/C/D, A/B/C generations, running monitor hash and run. The rack
decides when producing source n=k+3, so state can show an applied decision
three blocks before the corresponding transmission. The mixer changes at
the target block. Solo reads the raw stem. All outputs are digital only.

### Pins and assumptions

- pins.sh uses DSP-VM a1457522b30f with R119's pinned APC Live
  3e51dc1857a7, R117 8824ebaa0cff, R120 a651c54991da, and overlays
  R109 pico.hpp 1b4f3c53da26. Bindings come from R95 70a041285976.
  R104 code at 2108a8d2c362 remains unchanged. Build products use no
  external RAM. The admission ceilings in mail.hpp are model inputs.
- Each request targets current block +96. Slot 12 carries unicast R117
  prepares and positive votes. A publishes a single common decision on
  its own control address with opcode 0x74 for both followers at the
  source boundary. Only a matching reservation and verified applied
  state can activate a new part. A lost decision fails closed locally.
  This single-block commit has no retransmission or post-commit quorum.
- D is stateless for allocation. The 48-byte envelope carries R117 cue
  body bytes 2–37 and kind 0xb1, with R104 CRC. Its vote 0xb2 contains
  a complete 28-byte R117 vote. Musical jobs use R104 separately with
  a 25 ms foreground exchange timeout and 48-frame cutoff. D returns
  timed notes only. A renders D5, A5 and C6 for this fixed score.
  The lab phrase alternates D minor and D minor seventh every four seconds.
  Changes never replay elapsed attacks. A newly allocated octave gets a
  snapshot of keys still held. There is no physical APC input in this build.
