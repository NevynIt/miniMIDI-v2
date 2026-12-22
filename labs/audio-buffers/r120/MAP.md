# Fixed R9 wire v1

The same pin map and header serve the R109 bench, R123 quartet and R122 bridge.
Use `wire.hpp`, `control.hpp` and `adapter.hpp` together. They are freestanding
C++17 with no SDK, heap, device IDs or persistent global state. See
`vectors.cpp` for executable examples. Only a verified writer gets a transmitter.

Alpha supplies GP8 BCLK at 12.288 MHz and GP9 frame sync high on the first bit.
Each of 48,000 frames per second has 256 bits on each separate wire. Data changes
at low clock and is sampled on the high phase. Eight FIFO words, MSB first,
even slot high. Each slot spans 16 bits. PCM is signed, left before right.
A block is 48 frames (1 ms), 384 FIFO words or 1,536 bytes **per lane**.
`Wire::data` holds CPU integers. A serial dump uses big-endian words.

| Slot | A on GP4 | C on GP5 | B on GP6 |
| --- | --- | --- | --- |
| 0 | System | System | System |
| 1 | (48 × block + frame) mod 65536 | Same | Same |
| 2/3 Main | Dry | Wet only | Voice only |
| 4/5 Send | Effect send | Aligned bypass | Optional second send |
| 6/7 Bridge | A playback → C capture | C playback → A capture | Hard zero |
| 8/9 Aux | Kit or isolated hit | Freeze | Side voice |
| 10 Notes | Worker events | Worker events | Worker events |
| 11 Computer | A → C MIDI | C → A MIDI | Hard zero |
| 12 Control | Requests | Replies | Replies |
| 13/14 | Test tags | Test tags | Test tags |
| 15 | Hard zero | Hard zero | Hard zero |

D only listens. GP2/3 polling, placement and positive ACKs belong to the controller.
C and B have **opposite pins to the old R37 harness**. No turn-taking.
A USB client cannot advance the musical clock. Use A's physical count for the rack.

### Timing and recovery

Tag A's source k with origin k. Process **completed** k during k+1, publish for
k+3 before DMA fetch. On B/C the header origin is k for that return, so sample
47 of A100 reappears at sample 47 of C103, 144 frames later. Blocks 0–2 on B/C
have origin 0xffffffff and no rack audio. Additional intentional effect delay
is separate. Bridge and computer MIDI always use the transmission **number**
on both lanes, including C. They do not inherit the rack origin. Opening a USB
stream never retriggers a block or feeds capture back to playback.

Use `Plan{run, revision, epoch, {aBoot,bBoot,cBoot}}` approved outside the signal
path. Run, revision and boot are nonzero. A restarted writer must obtain a fresh
boot generation. New run on clock restart. Use a new run before block wrap.
On an agreed change select the new Plan at the exact transmission boundary.
Retire previous worker state on new boot, graph or Panic. Refill from clean
data. Do not mix returns with wrong origin. A missing or invalid return is a
zero stem for that block. Dry and unrelated routes continue. Never take a
grant, generation or musical Resume on trust from an arriving packet.

`Input(&wire, plan.peer(Role::C), k)` checks the complete snapshot for k.
An absent wire is `nullptr`. Hold the snapshot unchanged through the last read.
`read(Main, stereo)` overwrites all 96 values and returns false with silence
on invalid/absent data, true for a valid written rest. Check `Gate::allow`
across active inputs **before any mix or dispatch**. A valid Panic from a
known sender wins even over a graph change. Latch it, clear history, pending
sends, event queues and voices, leave control alive. Only an explicit fresh
Play with the newly approved epoch may reopen. Never wait for TDM before
local Panic. The local pin backend stays compiled out under R95.

### Fields

Each recurring position carries 96 bytes per block, high byte first.

- Position 0 starts with flags (bit 0 locally requested Panic), type (1 data,
  2 map every 100 blocks including zero, 3 Resume indication), version 1 and
  role (0 A, 1 B, 2 C). Bytes 4–31 hold seven u32 fields in order. Run,
  writer boot, graph revision, block number, origin, Panic epoch, valid slot
  mask. Bits 0 and 1 are mandatory. Enable both halves of a pair together.
  A map uses bytes 32–61 for slots 1–15, each class then slot ID, both zero
  if unused. Classes 1–5 mean sequence, PCM, MIDI, control and test.
- Bytes 92–95 of position 0 store a two-sum check. Start x=1, y=0. Visit
  unsigned 16-bit words frame first then slot, substituting zero for these
  two check words. Add each to x then add x to y. Reduce both modulo 65521
  every eight frames. Store y followed by x. This is a transmission check.
- MIDI has type 1, event count, u16 payload byte count, u32 transmission
  block, u32 loss generation, u32 check. The check visits just this channel
  and skips both check words at frames 6 and 7. Up to eight events each have
  offset 0–47, source/cable alias, u32 session, length, status, a, b. Send
  an empty Notes batch on quiet worker blocks to distinguish idle from loss.
  Record order resolves ties. Optional Burst spills complete events to the
  next block at offset zero. On a drop retire affected holds and re-establish
  state before replay. No unbounded queue. Do not echo remote packets.
- Position 12 carries an opcode, byte count, version 1, destination (D=3),
  u32 request ID, u32 effective block, the same channel check and up to 80
  bytes. Use `putMessage` and `getMessage`. D replies by I²C only.
- Positions not produced are initialized to zero. A test tag never enters PCM.

### Adapter calls

Begin the target wire once, fill its slots and seal it once. B/C call
`auto x = r120::work(alphaInput, k)`, then `r120::process48(worker,x,tx)`
with tx begun at k+3. Implement `bool process48(const Work&, Stereo&)` and
`void reset()` on the worker. B consumes x.notes, C consumes x.send.
On a broken required input the wrapper resets the worker. Handle a change
of Notes loss generation or origin session in the instrument owner too.
A `Stereo` is interleaved `int16_t pcm[96]`. Bridge ingress fills
`tx.put(Bridge,playback)` and `tx.midi(Computer,batch)` for that wire block.
At the other USB port call `bridge(localRole,remoteInput,Matrix::Straight,
capture,events)`. Audio validity and event count are independent.

From `labs/audio-buffers`, run the portable compatibility check.

```sh
mkdir -p build/r120
g++ -std=c++17 -O2 r120/vectors.cpp -o build/r120/vectors
build/r120/vectors build/r120/signed.bin
cmp build/r120/signed.bin r120/results/signed.bin
```

The 3,072-byte vector contains A100 then C103. A sends L/R (−32768,32767)
at frame 0, (1234,−5678) at frame 47, with a matching effect and bridge
pair, D4 on/off in both event positions and a request for C. C returns
a unity copy on Main. A's block check is 5208c443.
