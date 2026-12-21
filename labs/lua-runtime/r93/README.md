# R93 · Snapshot or macro?

[Try the two pads](https://ai.dweomyr.it/minimidi/lua-runtime/r93.html) · [Snapshot Lua](results/snapshot.lua) · [Macro Lua](results/macro.lua) · [Event trace](results/trace.csv) · [Comparison](results/matrix.csv) · [Arm results](results/arm.json)

**Recommendation for R32** — Offer a snapshot as the default way to recall a patch. Offer an ordered macro when the intermediate moves matter. Label which one a pad holds. Show the applied routes and revision on both surfaces. A snapshot can undo another player’s mute. A macro can leave a partly changed patch after a failure.

Try **Studio takeover**, then **Next event** three times. Studio moved the keys to Cue alone. The macro’s last move closes Cue. Both C4s are still held but neither reaches an output on the right. **PC 1 up** and **PC 2 up** show the two independent releases. Try **Bad insert** and **Repair insert and press again**, or record your own take.

## What was recorded

Two simulated PC sources play C4 on one logical piano. PC 1 starts over USB, PC 2 over TDM. The keys and backing both feed Main. The recorder opens a separate Cue feed, moves PC 1 and the piano return to TDM, then closes Cue. The final patch and the accepted edits produce these two actual Lua programs.

```lua
-- Pad 24, one complete scene
mm.patch.scene {
  link = "TDM",
  main = true,
  cue = false,
  bed = true,
}
```

```lua
-- Pad 25, offsets in 48 kHz frames from the press
mm.patch.at(0, "cue", true)
mm.patch.at(128, "link", "TDM")
mm.patch.at(256, "cue", false)
```

The snapshot covers the four editable routes of this installed patch. PC 2, the receiver and the prepared insert identities stay fixed. The link change groups MIDI, audio return, drive and inverse fader in one Patchbay submission. No port addresses, voice state, timestamps from the old session or revision numbers enter either script.

The [recorder](rehearsal.hpp) observes the activated graph after each accepted authoring move. Rejections and no-ops add no steps. The first accepted move defines offset zero. The web recorder uses 128 frames per tap. Editing the generated Lua allows other multiples of 32. The [loader](script.cpp) runs the scripts in private Lua 5.4.8 jobs before performance, then closes both. The pad plays the resulting native edits. No Lua polling, garbage collection or parsing occurs in the replay loop.

## Outcomes

Each run starts independently at revision 1. Both players attack at frame 69,120. Panel note 24 or 25 goes down at 70,304. Its release only rearms the pad. All 14 runs deliver PC 1’s velocity-zero release at 70,720, leaving PC 2 alone until its release at 71,680. The piano tail clears by 71,712. No switch issues a synthetic note, depends on a lit lamp or triggers an automatic repair.

| Replay | Snapshot | Ordered macro |
|---|---|---|
| Clean | TDM, Main and backing, rev 2 | Same final graph, rev 4. Extra Cue send for 256 frames, 5.33 ms |
| Studio mutes backing before press | Backing restored, rev 3 | Backing remains muted, rev 5 |
| Studio takes over during the gesture | Keys on Cue, backing on Main, rev 4 | Keys disconnected from both outputs, backing muted, rev 6 |
| Studio asks for USB on the macro’s link frame | TDM then USB, generation 3, rev 3 | USB throughout, generation 1, rev 4 |
| Invalid MIDI insert on the audio return | Rejected together. Original USB graph at rev 1 | Earlier Cue send remains. USB at rev 2. Final move cancelled |
| Repair and fresh pad press | TDM at rev 2 | TDM at rev 4. Cue open for 448 frames in total |
| Late copies from R75 | Two stale and one duplicate | One stale and two duplicates. Both runs keep the same keys and Main samples |

**Same final signal can hide different edits.** With no Studio writer both Main streams have the same rolling PCM checksum `81a5c8fc`. The macro differs on Cue and moves the link 128 frames later. In the late-packet case the first old USB attack arrives while the macro still uses USB. Its serial has already played, so the receiver rejects a duplicate. Under the snapshot the link generation has already changed.

### What each surface sees

[The rack](route.cpp) owns one Fixed16 Patchbay and R75 bridge. Each 32-frame window accepts the due pad step, then any Studio write, then activates the valid draft at `begin()`. MIDI and rendering follow. A write starts from the latest accepted draft and changes only its named fields. On a tie Studio wins any shared field. This is the experiment’s deterministic ordering choice. There is no conflict detector or retry loop.

- The graph and pad LEDs read the active wiring. Studio also reads it, except during an injected reply loss. A draft can be superseded before activation. A published revision can therefore leave a route unchanged.
- At frame 70,368 in **Studio takeover**, both sessions apply revision 4 while Studio still shows its last confirmed revision 3. At 70,400 it reads revision 4 without another write. The macro next moves the link at 70,432 and closes Cue at 70,560. Neither operation changes the note owners.
- In the R43 console, `print(mm.patch.set("link","TDM"))` returns the submission status followed by the **current applied** revision, link, Main, Cue and backing. After a boundary, `print(mm.patch.read())` returns the new state. [The test](test.cpp) drops the console after submitting a change and before a delayed print. Two sessions read the result, and a repeated identical request adds no new revision. The browser simulates a one-block lost reply. R84’s measured outage was longer.
- On a failed insert Patchbay rejects the draft. The macro stops at that step and leaves earlier publications alone. After repair, a separate press at 70,496 starts over. The first Cue write is now a no-op. Panic cancels pending macro steps and clears the piano through the existing station path. Resume waits for new notes. A forward jump skips missed edits.

## Verification and resource costs

[Native and WebAssembly](check.sh) agree on 170 checkpoints. [Independent verification](verify.py) reconstructs the Main and Cue checksums using R48 keys and R37 backing across 57,344 frames. The snapshot matches all 11 R75 stale-case checkpoints inside the excerpt. A separate sweep applies ten Studio transactions at every one of 81 boundaries from attack through final release, once per pad. All **1,620** trials matched expected routes, revisions, peer readbacks and both note releases. The sweep models interleaved commands on one owner, with no timing claims about physical USB or TDM.

The event trace uses zero-based slots, absolute frames at 48 kHz and decimal graph masks. Add 1 for TDM, 2 for keys to Main, 4 for keys to Cue and 8 for backing to Main. `prior` precedes both writes, `requested` is the accepted draft, `graph` and `revision` are applied, `peer` and `peer_rev` are the last Studio readback. `gates` bits 1 and 2 identify PC 1 and PC 2. Signed sample values use PCM16 units. Checksums fold each 16-bit sample word from slot 2,144 onward. The comparison table counts frames with the Cue cable open, including frames after the piano falls silent.

[The Arm harness](arm/main.cpp) links the same station, R69 recording owner, R86 pages and R93 rack. It loads the real scripts, reads the applied patch via the console, shares the Lua stack with two live R86 pages and runs the same-frame and recovery cases. GCC 12.2.1, Thumb `-O3`, Unicorn 2.1.4. Counts below are instructions between markers for one 32-frame block, including test checks and render.

| Core | Steady | Snapshot | Macro + Studio | Rejected step | Text |
|---|---:|---:|---:|---:|---:|
| RP2350 M33 softfp, FP + DSP | 11,277 | 20,914 | 30,596 | 17,870 | 620,240 B |
| RP2040 M0+ soft float | 17,959 | 32,506 | 46,398 | 27,588 | 663,108 B |

The rack is 43,032 B, including the 42,456 B engine and 520 B bridge. The station occupies 3,728 B. Two prepared pads need another **68 B** and the recorder 44 B. Loading the two scripts separately peaked at 4,755 B of Lua heap. With both R86 pages live the combined peak was 15,817 B. Jobs share a 24,576 B stack. Final counted Lua heap, stack and job records were zero. The allocator retained 45,592 B for reuse. Each link has 136,000 B of BSS and 2,728 B of initialized data, including the harness.

These links use internal SRAM and a simulated flash image. No PSRAM or SD is required. At nominal 150 and 125 MHz the block budgets are 100,000 and about 83,333 cycles respectively. Instruction counts cannot establish deadline margin with real clocks, memory contention, drivers, interrupts or a full Studio mix. The simulation assumes ordered transport per source and prepared endpoints. It does not repair a genuinely lost note-off.

## Reproduce

From `labs/lua-runtime` in the shared clone, with Ninja, CMake, Node, Emscripten, Arm GCC and Python. Unicorn 2.1.4 can be on the Python path or in `build/emu`. Arm counts depend on the exact toolchain. Inspect a changed profile before updating the reference.

```sh
make r93
make r93-sanitize
python3 -m http.server 8108 --bind 0.0.0.0 --directory dist
# From a second terminal with Chromium available
/opt/browser-venv/bin/python r93/browser.py http://127.0.0.1:8108/
```

Use the existing server when running. The workbench runs both performances sequentially in one WebAssembly module and inspects their aligned traces. The slider changes only the viewing frame. Simulation data stays in memory. All speakers, microphones, serial devices and hardware remain unused.

[Preparation](prepare.sh) reads local Git objects. R06 `abd3ff60a6b2` and R07 `be022f0b0d8e` establish grouped changes and finite setup. R75 `10cc08607de4` adds a staging operation to R06’s group while retaining the same engine. Its receiver comes from R48 `731bd0779bee` and backing from R37 `827357d5287d`. R43 `0bf8326e4251`, R84 `e3d003a05a88` and R86 `3009c3e39ec6` supply the shell, reconnect case and page lease pattern. R07, R43, R69 and R86 regressions were rerun offline.
