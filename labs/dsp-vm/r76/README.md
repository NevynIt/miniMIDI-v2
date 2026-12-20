# R76 · Night Shift

[Play the four sounds](https://ai.dweomyr.it/minimidi/dsp-vm/night.html) · [Input](results/events.json) · [Output](results/render.csv) · [Voice trace](results/trace.csv) · [Studio links](results/arm.csv)

**Keep Soft Keys ready from power-on.** Admit the sample set once. A program change then selects the next attack and leaves the old notes with the instrument that played them. An unavailable selection plays Soft Keys. Repair the pack and select the sound again to bring it back.

Hold **Space** and play **S** on Soft Keys. Press **2** then **D** for Reed. Press **3** then **H** for Halo. Try **Remove Chime.wav** under the pedal. **4** selects the Pocket pads. Or use **Same riff** to compare three sounds at identical velocities. Live taps get a minimum 20 ms gate, 100 ms on Pocket. Replay uses exact event times and separate controls. Listen and Save WAV use the same local render, with gain applied only for listening.

## What matched

[deck.hpp](deck.hpp) combines [R64 Soft Keys](../r64/starter.hpp), the [R12 instrument](../sampler/instrument.hpp) used on Pico and [Ember](../studio/ember.dsp) after summing. The C++ engine serves native tests, live AudioWorklet keys and offline WASM replays. The Studio experiment builds the same source into the existing engine.

16 takes, 2,724,480 stereo frames, 48 kHz, Fixed16, 32-bit phase, 64 frames per block. Every sample and the checked counters matched native and WASM. The centered channels matched each other. No clipped samples, starved blocks, rejected layers or outstanding notes at the end of any take. The last dry block was zero. Ember's fixed-point pole can settle one PCM count from zero. Panic clears it.

| Input | Peak voices | Dry peak PCM16 | With Ember | Median host ns per active block, dry → wet |
|---|---:|---:|---:|---:|
| Soft Keys, no card | 4 | 4,136 | 7,658 | 380 → 920 |
| Reed, SoundFont | 4 | 8,659 | 15,918 | 420 → 960 |
| Halo, Decent Sampler | 4 | 8,399 | 15,324 | 410 → 960 |
| Pedal handoff | 7 | 6,253 | 11,532 | 440 → 990 |

[Host timing](results/host.csv) includes dispatch, synchronous memory refills and rendering over 15 passes. It counts windows with voices active after rendering. Initial setup is outside the timer. OS scheduling affects the worst block. Use these numbers only for this host.

- **Handoff.** At frame 40,000 two voices from each melodic instrument overlap. Three strikes of A4 share a key across programs. The pedal lifts at 70,400. Note Off releases the oldest outstanding strike for that source, channel and key. Stolen or retired notes absorb their later release. The tests cover separate players, zero velocity, CC64/120/123 and Panic. A one-shot may finish under the pedal.
- **Pressure.** 19 attacks reach eight Soft Keys voices and six sampled voices at once. Two starter slots are reused and the sampler reports three steals. The CSV `steals` field counts sampler steals only. R64's eight loud A4s reproduce peak 16,312 and hash `c7f2f80d`. These are configured limits in an offline replay.
- **NIGHT 8.** All 350 R46 events, 122 attacks, five peak voices, first nonzero frame 11,530 and 737,280 frames including the initial rest. [PCM SHA-256](results/pcm.sha256) reproduces the mMedia reference `104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625` per channel.

## Failure rehearsal

| Input | Expected result |
|---|---|
| `absent`, `missing`, `changed` | No card, a missing WAV or a one-byte mutation at startup leaves only Soft Keys. Zero sample preload. Repair at 48,000 and select Halo for the second A. All three takes match. |
| `chime-lost` | Fail Chime's next real refill. At 13,056 Halo retires and Reed continues. The next Halo request falls back to Soft Keys. Repair at 76,800 and reselect at 81,600. |
| `card-out` | Remove all samples at 16,128. Insertion at 57,600 leaves Soft Keys selected. A new Reed D at 76,800 survives the old D release at 90,048. |

[Withdrawal steps](results/withdraw.csv) compare the absolute PCM step at the fault against immediate removal. A 64-frame fade from the last available sample took the Chime step from 2,451 to 431 and card removal from 391 to 41. The next 15,680 frames of Reed matched a Reed-only render exactly. If the current sample has already vanished the fade has no seed and the voice ends immediately.

## Memory and the unified firmware

R46 supplies the shareable [NIGHT 8 pack](https://ai.dweomyr.it/minimidi/mmedia/#r46). The 922-byte MMI1 index addresses 12 unchanged files totalling 183,414 bytes in flash. A cold validation checks every file's size and CRC. Keep that work outside the render deadline on hardware. Replays use synchronous memory and simulate card faults.

- 16 pages of 2 KiB. Three pages hold 6,140 bytes of attacks, 307 frames per region for ten mono PCM16 regions at 22,050 Hz. Thirteen pages serve tails. The primer knows no future notes. R46 used 112 KiB for the same score.
- Each refill is at most 2,048 bytes. The cap is 12 refills per block, two observed at peak. NIGHT 8 requested 694 reads totalling 1,358,662 bytes. Lookahead is two pages and 800 kB/s is a sampler admission setting. Card validation and attack preload have separate byte counters.
- [Arm object sizes](results/objects.csv) overlap. The 41,488-byte deck contains a 40,460-byte sampler including 36,268 bytes of cache and 136 bytes of stereo FX, 524 bytes of Soft Keys and a 384-byte release ledger. Each starter voice is 32 bytes. Each sample voice is 72 bytes, with 16 allocated and six admitted. There are 48 pending strikes and 32 pedal routes. A 49th outstanding strike resets the instrument. A 33rd pedal route is ignored. The sample release adapter assumes one attack region per matched strike in this pack.

| Whole Studio build | Flash bytes (change) | Static SRAM bytes (change) | Span before heap use |
|---|---:|---:|---:|
| RP2350 | 1,653,040 (+211,176) | 221,676 (+42,160) | 294,420 |
| RP2040 | 1,673,764 (+218,624) | 226,176 (+42,352) | 27,776 |

[Overlay](overlay.py) builds a disposable startup bank in one R08 Studio image. Ports 1 and 2 retain their identities. CC91 switches Ember. The desk receives the centered mix. The [integrated test](probe.inc) checks the four sounds, sustained program changes, effect and panic through Studio, then restores the normal bank for its regression suite. [Post-desk checksums](results/studio.txt) reflect desk gain. Stock and modified ELFs were linked for both chips. The maps check the deck in SRAM and originals in XIP. No PSRAM is used.

The last column measures `__StackLimit - __end__`. The RP2040 margin is tight even against [R18's](../r18/README.md) host proxy for heap use. Measure allocation and stack high-water marks before adopting it there. The offline links establish placement and size. Physical streaming, deadlines and simultaneous edit capacity remain open.

## R55 replay

Use [results/events.json](results/events.json) and [results/trace.csv](results/trace.csv). Reset per take, mount `card`, apply `wet`, start on Soft Keys. Deliver rows in array order before the block starting at the absolute frame. Finish at `frames` exclusive. Each row is `[frame, status, a, b, source]` at 48,000 Hz. Source starts at 1. The MIDI status low nibble holds the zero-based channel. R46 track ordering is retained in the event sequence, with one source and the original channel bytes.

| Command | Meaning |
|---|---|
| MIDI PC | 0 Reed, 1 Halo, 2 Pocket, 3 Soft Keys. Halo covers MIDI 60–96. |
| 255 | Test Panic |
| 256 | Set media to 0 absent, 1 verified, 2 missing Chime, 3 changed Chime |
| 257 | Ember off or on |
| 258 | Fail the next Chime refill |

1. Compare pre-desk signed little-endian PCM16 per channel. The short hash starts at 2166136261, XORs each unsigned 16-bit sample, then multiplies by 16777619 modulo 2³². Trace rows give the state after the named block. Ready mask bits 0–2 are the sampled programs.
2. Run `soft`, `unison` and the [Duo comparison](../r64/HANDOFF.md) without a card. Then run the three riffs dry and wet, `handoff`, `pressure` and `night`. Feed simultaneous attacks directly to the engine to distinguish transport batching from steals.
3. Replace synchronous reads with the R55 storage service. Time cold validation, prime, first attack and actual refill bursts separately. Inject the missing-file and disconnect cases at the reader boundary. Record worst render time against 1,333.33 µs per 64 frames, first missed refill, simultaneous voices, heap and stack peaks. Use a matched 32-frame build for the shorter deadline. This rehearsal used no physical devices.

### Rebuild from labs/dsp-vm

Keep R46 `a26b3941703abfce9aa8b159f024fb93729b49cc` and R08 `68a258cb8d291e708386e02ea72895a77140dd26` locally. The R64 preparer checks the Studio snapshot. Use Node 22.12+, Python 3, C++20, CMake, Ninja, Emscripten and the lab web dependencies. Arm results used GCC 12.2.1 and SDK `bddd20f928ce76142793bef434d4f75f4af6e433`. The map comparisons are toolchain-specific.

```sh
bash r76/check.sh          # native, ASan/UBSan, WASM and checked-in fixtures
bash r76/check.sh --arm    # also compare stock and modified Studio links and run Studio tests
bash tools/web.sh          # build the lab site
node tests/night.cjs http://localhost:8101/
node tests/demos.cjs http://localhost:8101/
```

The browser tests take the running lab's base URL. They use a real worklet in OfflineAudioContext, muted media and no hardware output. The site bundles the verified original pack in WASM. No personal sound library is needed.
