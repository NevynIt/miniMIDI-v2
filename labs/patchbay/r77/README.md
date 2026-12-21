# The missing note-off · R77

[Play A then B on Labs](https://ai.dweomyr.it/minimidi/patchbay/r77/) · [Offline comparison](../web/r77/index.html) · [R60 score](replay.json) · [Arrivals](results/events.csv) · [Applied order](results/applied.csv) · [State](results/windows.csv) · [PCM hashes](results/summary.csv)

Choose **Enable sound** and press **A**. Listen for C4 underneath the next phrase. Press **B**. The C4 clears and you hear the following notes alone. Try **USB → TDM**, **TDM → USB** and **Full queue**. The two thin lines below each waveform show C4 ownership for PC 1 and PC 2.

## The R75 failure, with the same packets

The original receiver advanced its serial counter when pedal-up arrived. It then classified the earlier, genuine note-off as a duplicate. [Ordered](order.cpp) holds later packets at each instrument input until the earlier packet arrives or the wait expires.

| Slot | Frame | PC 2 over TDM | A · R75 | B · R77 |
| ---: | ---: | --- | --- | --- |
| 2160 | 69120 | C4 on, serial 2 | Both PCs hold C4 | Both PCs hold C4 |
| 2210 | 70720 | PC 1 releases its own C4 | Only PC 2 holds | Only PC 2 holds |
| 2240 | 71680 | Note-off 3 enters a delayed link | C4 held | C4 held |
| 2245 | 71840 | Pedal-up 4 arrives | Apply pedal | Hold pedal |
| 2253 | 72096 | Note-off 3 arrives | Reject as duplicate | Apply 3, then 4 in this slot |
| 2254 | 72128 | Release ramp finished | C4 still sounding | Keys silent |

The link delayed the note-off by 416 frames (8.67 ms). **The fix adds zero slots to the release.** Only pedal-up waits, for 256 frames (5.33 ms). The corrected five-second signal matches the original R75 engine fed those two packets in order, sample for sample. All five strikes release. The other player has a separate queue.

## Handoff to R60

Use **ordered-1**, with the original [unison-1](../r75/README.md) at commit `10cc08607de48bff67017e72e5bd9d96bbb3f3f3`. Each score starts fresh. Time is zero-based at 48 kHz, with 32 frames per slot and 7,500 slots. A and B run the same actual Patchbay graph, R48 receiver and sine instrument. The transport is simulated. The main mix also includes R37's backing. The player solos the keys.

1. Number supported messages contiguously by logical endpoint and cable before choosing a link. Use a nonzero 32-bit serial and carry the source, path and generation with each packet. Supply `expect(source, first)` at binding if the first packet can arrive out of order. Here the opening strikes arrive in order. Preserve increasing serials across Panic. Disconnect and rebind before serial wrap.
2. On the slot where a move takes effect, pass the previous link's **last issued serial** to `seal(source, last)` before `Bridge::begin`. Include delayed and lost sends. Ignore injected copies. This must come from the sender. Raw MIDI and the receiver's last observed serial cannot provide it. With no announcement, old-path packets remain stale.
3. Use one [Bridge](../r75/bridge.hpp) with one [Ordered](order.hpp) instance. The active graph selects each binding. Check original path, generation and serial interval before resolving a packet to the same logical instrument. Old and new ranges never overlap. Keep the original identity in the trace. Instrument state stays with the R48 owner. Cutting a cable alone creates no messages and clears no keys.
4. Deliver arrivals for that slot in array order. A queued packet arrives at `due` before new arrivals. Do not feed expected events back in. `send` traverses the actual player cable and `arrive` injects a packet from the indicated link. `queue` and `drop` belong to the fault simulator. The ordering code sees only actual received packets, link cuts and time.
5. Check `applied.csv` in row order, including multiple deliveries in one slot. `waitSlots` starts at receiver arrival. A `gap` row records the first missing serial and skipped count. Its zero MIDI value is a diagnostic. In `windows.csv` the low two bits of the gate masks identify PC 1 and PC 2. Pitch masks start at key 60. PCM hashes cover raw mono signed 16-bit little-endian samples without a WAV header.

| Trial | Decisive check |
| --- | --- |
| `forward`, `reverse` | PC 1 sends off 3 at 2192. At 2197 the new route carries serials above 3. Reject the wrong-link copy at 2199. PC 2 plays G4 at 2200 and releases its C4 at 2203 with zero added slots. Accept the old-link off at 2205 under sustain, then the new-link pedal after 7 waiting slots. PC 2's G4 continues alone. |
| `burst` | Hold 6, 4, 7, 5. Refuse 8 at 2248, reject a pending duplicate at 2250. Missing 3 can enter a full queue. Drain 3–7 at 2253. Only an explicit retry delivers 8 at 2254. |
| `deadline`, `expired`, `loss` | Starting from pedal-up at 2245, the release wins through 2261 inclusive. At 2262 it has expired. In the actual drop case no release ever arrives. Both timeout cases report a gap and leave C4 held. |
| `unplug`, `clear` | Removal clears only PC 1's wait and voice. Reconnection rejects a delayed old generation. Panic clears both queues and staged transport work. Explicit Resume waits for a new strike. |
| Original R75 cases | Seven retain every observation byte. `overtaken` clears the stuck C4. In `stuck` the release is truly lost. A subsequent short G4 from that same source waits behind the gap. Its on and off land together at 2417, changing 309 samples. PC 1 plays on time. |

### Bounds for one firmware

The trial uses **four waiting positions per input** and an **inclusive 16-slot deadline** after evidence of a gap, up to 512 frames or 10.67 ms. The R75 pedal needs eight slots. Sixteen gives margin for the trial. A later packet can arrive without a prior warning, so no queue can prove a loss from silence alone. The fixture knows which drops were injected. The receiver reports overdue gaps, ignores late arrivals after retirement and never synthesizes releases. Use detach or Panic to recover a genuinely stuck note.

Two unfinished path changes fit per source. A third reports history overflow and retires the oldest range. The last 32 retired serials retain duplicate history. Older traffic expires. Capacity refusal leaves earlier messages intact. The test bridge accepts eight arrivals per slot and simulates a single packet in transit. No heap, PSRAM or SD is needed on the render path.

| GCC 12.2.1, Thumb -Os | R75 → R77 object text | Extra static RAM |
| --- | ---: | ---: |
| RP2350 Cortex-M33 softfp | 9,530 → 11,152 B | 272 B |
| RP2040 Cortex-M0+ soft | 9,970 → 11,634 B | 272 B |

[Arm object measurements](memory.csv) include a 268-byte ordering instance and a 4-byte adapter pointer. The shared engine remains 42,456 B. Total BSS is 43,248 B with 4 B initialized data. Host observation buffers, stacks, startup and library linkage are excluded. Both chips use the same code. R60 still needs to verify real sender metadata, timing, endpoint discovery and audio routing on the rig. The simulated deadline is a design choice.

## Reproduce

From the checkout root in the Labs container, with the pinned R75, R48, R37 and R06 Git objects and [original score dependencies](../r06/bindings.json).

~~~sh
make -C labs/patchbay/r77 repro
FULL=1 make -C labs/patchbay/r77 check sanitize arm browser
make -C labs/patchbay/r77 publish
R77_URL=http://127.0.0.1:8109/ node labs/patchbay/r77/browser.cjs
~~~

`repro` tests the three-message minimum on both builds and repeats the original failure window. `check` runs the pinned and current C++ through the same inputs and compares native and WASM byte for byte. Seventeen trials cover 127,500 slots and 4,080,000 frames per build per runtime. The [unit tests](unit.cpp) include 120 permutations, simultaneous full queues, clock wrap, route history overflow, invalid input, unplug and matrix cuts. The R75 and R06 checks run again. Only `record` refreshes the saved score and traces.

[Browser checks](QA.md) exercise all 29 slider delays, all 17 scores and both exact WAV downloads for each. The audible comparison repeats render frames while the transport stays on each source slot, so the pitch is unchanged. The page checks the ownership masks against the original-speed render throughout. Browser tests use a silent sink. On a fresh checkout, build with `bash tools/web.sh` from `labs/patchbay` and serve with `python3 -m http.server 8109 --bind 0.0.0.0 --directory dist` if the lab server is absent.
