# R242 · FW-P02 timed MIDI v1

[Hold a chord](https://ai.dweomyr.it/minimidi/sequencer/timed/index.html) under Sequencer → Demos. Play Bounce with two echoes. Switch to Autonomous for a pulse without keys. Try One hit to see a strike at frame 31, Stop at 32 and two quieter replies. Staged index.html works offline. The browser renders a synthetic preview of actual WASM deliveries. Stop preview mutes that monitor immediately.

**Question.** Can a held chord, a clocked generator with no note input and committed repeats share bounded scheduling without a song? Yes within the v1 envelope below. No score, editor, instrument, routing or wall clock is needed. The host supplies accepted transport views even while parked.

## Import

Use REVISION on labs/sequencer, path labs/sequencer/r242. Compile timed.c as C11. Include timed.h from C or C++. Supply R204/include (1ce55d19), R206 (f5dd8a61), R207 (86442b88), R209/include (d1f718a1) and R228 (5aea503b). check.sh verifies all staged manifests. Link memory.c for mm_input. R209 supplies the same ordered MIDI window used by R225. Its queue implementation is needed only by the integration test. The test host also links clock.c and transport.c.

    p02_config c = {
      P05_QUARTER/4, P05_QUARTER/8, 3*P05_QUARTER/8,
      0, P02_ARP, P02_BOUNCE, 2, {0,{0,0,0}}
    };
    /* Bind once before dispatch. Supply this same first tick via R228. */
    if (p02_init(&unit, &first, c) != P02_OK) return;
    /* Once per 32 frames, including empty input windows. */
    int result = p02_block(&unit, &view, in, offsets, NULL, &out);
    if (result == P02_OK || result == P02_LIMIT) {
        /* Deliver out.midi in order. Never retry a committed block. */
    }

* One owner, one mode per instance. Use separate state, input, view and output storage. Keep settings fixed until draining. Reinitializing drops obligations. To retire, send local FC, remove fresh inputs and keep calling until count is zero. Keep the transport parked or unchanged during retirement. Panic and destination cleanup belong to the host.
* Supply a contiguous P05 view at 44100 or 48000 Hz. Input is NULL or a matching mc_window. Ordered offsets 0–31 are optional local scheduling data. NULL offsets apply the entire batch at frame zero. Output offsets support traces or local sample-accurate consumers. HAL events carry only cable and MIDI bytes, in delivery order. Route every accepted output via current wiring. Reserve downstream space or retain committed results across backpressure.
* ARP accepts Note On/Off by cable, channel and key. Zero velocity lifts. A duplicate held key is ignored. The final held chord at each frame drives one step. Up, Down, Bounce and alternating octaves use ascending pitch with insertion order for ties. Octaves cap at 127. P85 Wrap inspired the four choices. This slice omits sustain, latch and editable pattern slots. The first parked strike is immediate. Under running beat transport join the next subdivision, including the current edge when due. Later changes keep the traversal index.
* AUTO generates the configured positive Note On from frame zero with no input. Optional current R207 read lease converts signed mono PCM to CC74 by (sample + 32768) / 512 at the attack. This CC precedes the note. The owner releases the lease. HIT treats Note On as a fixed-gate strike like Sequencer Input::Echo. Physical Note Off does not cut an already generated gate.
* All three use gate and delay in the same units as interval. Choose fixed audio frames (minimum 32) or musical ticks (minimum 12000 at 2880000 per quarter). Delay can be zero with no taps. Up to four repeats, each velocity floor(previous × 2/3), minimum one. Musical deadlines integrate actual milli-BPM with fractional remainder, including clock slew. Fixed-frame deadlines ignore tempo. Relative deadlines survive seeks. Running beat steps use applied P05 position. Pending releases and repeats use elapsed time.
* Known transport Stop cancels fresh steps and clears keys. A later live strike can start playing again while parked. Local FA/FC with zero data control song-free operation, including AUTO. Route F8 and transport sync to P05. If already parked, send FC explicitly to stop a free generator. Admitted obligations drain first in deadline and insertion order. Tied releases and attacks keep that order. Restart does not flush the queue.

## Capacity and failure

One PB call per 32 frames. Up to 16 inputs, 16 held keys, 16 pending events and 16 output messages. No allocation, callbacks or unbounded retry. One optional mm_input call. Each fresh strike reserves one release plus two obligations per tap before emitting. The shortest gate and delay exceed the remaining span within the block even at 300 BPM. Reserve one output slot for every outstanding event at block entry, including future ones. This conservative policy can refuse a strike during a saturated block. It never evicts a release. LIMIT consumes the block and reports refused keys/strikes, retaining valid output. INVALID and CLOCK reject the block before mutation. Correct and retry the same view. A stopped polling loop cannot drain releases.

Each frame visits at most 16 pending entries, shifts at most 16 per queue operation, and processes its share of at most 16 input events. Each strike reserves at most nine entries. Modular elapsed-time comparisons are valid because maximum uint32 durations scaled by rate and four taps remain below half the uint64 range.

## Replay and evidence

Run **bash check.sh** here with FIRMWARE defaulting to /mnt/data/Firmware. Requires GCC/G++, Python 3, Node, Arm GNU and wasm32 Clang. Compare golden.csv with build/reference.csv, native.csv, wasm.csv and safe.csv under build. oracle.py computes expected frame positions independently. See evidence.txt for exact hashes, stack reports and results.

* Seven traces, 112 rows. C–E–G arrives out of pitch order at frame 5, releases one second later. A running grid joins at 6000 and changes to 90 BPM at 12000. Existing C++ Sequencer in the pinned R206 test subset matches all 48 original up/down/bounce events.
* With no keys, 1200-frame clock intervals drive P05 to 100 BPM. Verify all releases at three tap counts for all seven paths. The final aggregate includes no sounding notes. A separate R04 E5 regression preserves release and echo at 102000, then final release at 120000 through jump and Stop.
* 44.1 kHz low-word rollover, full 16-release burst through R209, 17th refusal, all-or-none multi-tap pressure, held capacity, malformed offsets, same-frame Stop and recovery. Native ASan/UBSan. Shared checks cover ordered routing and deterministic performance on host/browser and future RP integrations.

Refresh from labs/sequencer after check.sh using the existing desk engine. The server serves dist on 0.0.0.0:8110 behind Access. Browser verification covers the menu, matching served bytes, seven routes, null sink opt-in, mute and Stop at 320 and 1280 pixels.

    python3 r242/publish.py && python3 tools/web.py
    cd r242
    /opt/browser-venv/bin/python browser.py http://$(hostname -I | awk '{print $1}'):8110

Source baseline e6b9e48, architecture 3a51b72 and plan 603a5a2. MIT. Host state 400 bytes, batch 112. GCC -Os Thumb soft-float M0+/M33 objects 2336/2226 bytes, zero static data/BSS. Linked code footprint with runtime helpers and mm_input 3904/3052 bytes. Own block stack 112/88 bytes plus strike 88 and reserve 40/32. Place caller, code, buffers, helpers including division and copy, state and stack in SRAM. These are footprint links only. CPU clock, inclusive runtime stack, IRQ/bus/DMA interference, observed cycles, emulator counts and WCET unqualified. No hardware tested.
