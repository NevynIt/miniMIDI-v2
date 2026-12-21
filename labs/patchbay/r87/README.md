# First Keys · R87

[Try First Keys](https://ai.dweomyr.it/minimidi/patchbay/r87/) · [Offline page](../web/r87/index.html) · [Results](results/summary.csv) · [Delivered messages](results/trace.csv) · [State](results/windows.csv) · [Replay](replay.json)

Hold **A** and **L** for two C4s. Unplug Keys A. Channel 3 stays lit and B keeps playing. Tap keys to latch them on a phone. Try **Saved empty**, then **Run cable test**. The test reboots the virtual board with factory settings.

Choose **Enable sound** to listen. **Soft Keys** renders the local routes. **Studio Zero** uses the same instrument to play only the MIDI delivered to the simulated USB receiver. In the cable test, switch to **Lost releases** after reconnecting to hear the stuck C4. **Mute local** affects just the local path. **Mute sound** silences any preview. **Panic** clears the notes.

The preview uses separate instances of the same WASM build. Notes follow your playing or the pauses in the cable test. The scope, signal log and downloadable results keep their original timing.

## What boots

The [C++ rig](stock.cpp) runs without a browser, PC host, APC, card or extra RAM. The USB devices, logical bindings, boot selection and powered external receivers are simulated. All audio ends in a private integer buffer. No physical I/O.

| Boot input | Applied routes for the two keyboards | Soft Keys attacks | Studio Zero attacks |
| --- | --- | ---: | ---: |
| Missing or rejected file | All musical inputs to Soft Keys and the first MIDI OUT on each **other** device | 2 | 2 |
| Saved split | A to Studio Zero cable 2, B to Soft Keys | 1 | 1 |
| External only | A and B to Studio Zero cable 1 | 0 | 2 |
| Muted layer | Both to both synths, local output at digital zero | 2 | 2 |
| Saved empty | No streams. Stays empty through hotplug | 0 | 0 |

Counts use the same two strikes. One-based cable numbers here, zero-based in the traces. A valid save replaces the defaults. An unavailable saved cable waits, even if another cable works. A newly connected synth joins on future messages. No replay of held keys. Mute gates local PCM after rendering. In **gate**, frames [640,1472) and [2048,3968) are zero. Every other sample matches **no-gate**, including the return of a sustained voice without a new attack.

**Recommendation for R32.** Keep channel-preserving fanout as the quick start. Provide direct saved routes when a peer has MIDI Thru. In the [bounded one-hop test](limits.txt), a second keyboard forwarded the first strike back. Factory routing delivered two attacks to each synth and one back to A. Saving just the synth routes delivered one per synth and zero back. A USB descriptor alone cannot identify downstream Thru.

## Pull the cable on a held note

The [R06 engine](../src/engine.cpp) still emits nothing on cable edits. The host adapter handles physical loss separately. Unplugging a source clears only its local presses and pedals, then releases its outstanding keys on connected peers. An unplugged **destination** can stay powered and keep playing. The adapter retains the outstanding releases until the host positively identifies that same logical endpoint. This requires a trustworthy binding. Never give a replacement device the old endpoint's releases.

| Absolute 48 kHz frame | Action | Powered receiver with lost cleanup | With cleanup |
| ---: | --- | ---: | ---: |
| 64, 320 | A plays C4 on channel 16, pedal down | 1 | 1 |
| 2,816 | Pull Studio Zero | 1 | 1 |
| 3,072, 3,328 | Release A, lift pedal while away | 1 | 1 |
| 5,632 | Reconnect. Send `8F 3C 00` then `BF 40 00` before fresh input | 1 | 0 |
| 6,656 | B plays C4 on channel 3 | 2 | 1 |
| 12,032 | B releases with velocity-zero Note On | **1** | **0** |

Both takes have identical local PCM. Only the fault control drops the two cleanup messages. Recovery assumes the receiver accepts them. The receiver counts same-pitch presses FIFO and shares CC64 by channel. At frame 512 of **shared-pedal** only A remains sustained locally, while the external synth holds **both** until frame 1,536. Other receivers may retrigger or cut a unison. Keep separate channels for independent external pedals.

## Replay for R32

Use **first-keys-1**, reset per case. Time is zero-based at 48,000 frames/s. Apply actions before opening each 32- or 64-frame block. Deliver MIDI in array order with the frame offset inside that block. Compare order per destination. USB arrivals here are FIFO, with no delayed cross-link traffic. See [R77](../r77/README.md) for reordering across links.

- Actions are `[frame, op, value]`. Op 1 selects boot preset 0 factory, 1 split, 2 external, 3 empty, 4 muted, 5 invalid. Add 256 to start fully connected and 512 to drop cleanup. Ops 2 and 3 attach and pull device 0 A, 1 B or 2 Studio Zero. Op 4 sets mute, 5 latches Panic and 6 resumes.
- MIDI rows are `[frame, source, status, a, b]`. Sources 0, 1–4 and 5–6 represent cables on A, B and Studio Zero. Add 128 to inject an expired lease. In the state trace, each source has four route bits for A, B, Studio Zero and local, least significant first. Windows use block starts. Message timestamps include offsets. PCM hashes cover raw mono signed 16-bit little-endian samples.
- **28 scores**, 629,376 samples per width, 835 deliveries including 12 cleanup messages. Native and WASM matched all 29,502 blocks. All seven R64 digests matched, including eight strikes in unison at peak 16,312. Every channel voice family crossed all 16 channels. Zero direct self-echoes, excess attacks or unexpected stuck notes. An echo means delivery to the originating device. Excess attacks count copies beyond matching input multiplicity per destination. Stuck means outstanding presses or sustain after settling. The separate Thru trial explicitly injects a new input.
- The [stress test](unit.cpp) kept B playing through 2,000 removals of an identical A, rejecting 4,000 expired events. It also tried an input-only keyboard with unrelated device IDs, an absent second cable and a 33-message block. Overload latches Panic. Resume requires fresh traffic.

## One firmware

[Arm link measurements](arm.csv) use the complete R08 Studio reference at `68a258cb8d291e708386e02ea72895a77140dd26`. [The overlay](overlay.py) keeps a single 15,480 B slot for either boot configuration, one pitch table and one packed FM table. The R79 inventory including its 8 KiB pool takes 12,108 B. Factory uses 10 streams on six pipes, reserving 2,560 B within that pool. The fixed graph supports 19 ports, 88 cables, one insert per port, one delay and 32 channel messages per window. Soft Keys has eight voices and 48 press records. Each external adapter tracks 48 outstanding key presses.

| SDK target | Linked flash | Added flash | Static internal SRAM | Added SRAM | Static end to stack limit |
| --- | ---: | ---: | ---: | ---: | ---: |
| Pico 2 · M33 | 1,449,616 | 7,752 | 202,072 | 22,556 | 314,024 |
| Pico · M0+ | 1,462,612 | 7,472 | 206,380 | 22,556 | 47,572 |

Bytes from SDK linker symbols. Largest individual Patchbay stack frames were 640 and 648 B. The last column still has to cover runtime allocations. The link probe retains the headless entry points and tests them in the host Studio regression before restoring the Studio graph. Physical host selection, USB scheduling, storage parsing, full runtime heap and stack, clock deadlines and receiver behavior remain unmeasured. No UF2 deployment. The model uses USB MIDI 1.0 channel voice messages and one musical interface per device. No PSRAM or SD required.

## Reproduce

From `labs/patchbay` with C++20, Python 3, Emscripten, Node, Chromium Playwright, Arm GCC 12.2.1 and the local Pico SDK. The offline build extracts [R79](inputs.py) at `97f1ab776e316d091a9bd4c6cc6e510b682b0180` and R64 at `178443a1155736b2960c260080ef30865a5a277e` from local Git objects. Keep the shared clone available. Only build copies are sized for the stock board.

```sh
make -C r87 check sanitize
make -C r87 arm
make -C r87 browser publish
R87_URL=http://127.0.0.1:8109/ node r87/browser.cjs
make -C r77 check
```

The existing host serves `dist/`. For a fresh server build the parent editor with `bash tools/web.sh`, then use `python3 -m http.server 8109 --bind 0.0.0.0 --directory dist`. [Browser checks](QA.md) cover the default with playback blocked and the optional preview on a silent sink.
