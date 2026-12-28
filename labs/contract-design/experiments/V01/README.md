# V01 · Direct shared windows

**Pass for ordered local work.** Resolve one writable window, use normal sample arithmetic and let the next job read the edited data. No lock, lease or payload copy is needed between jobs on the same owner. Keep synchronization at actual ownership transfers. The approved D01 header stays unchanged.

[Local trace](index.html) · [Checks](CHECKS.md) · [Linked evidence](evidence.txt)

## What a developer writes

Prepare a stable owner on storage that stays alive until every transfer retires. Acquire sample pointers only for the local operation.

```cpp
minimidi::Pcm cells[8];
minimidi::Track<minimidi::Pcm,8,3> ring;
if (!ring.prepare(cells,6)) return false;
ring.edit(3)->sample[31] = 12000;
if (!ring.advance(9)) return false;
auto recorded = ring.read()->sample[31];
if (!ring.advance(10)) return false;
ring.edit(-1)->sample[31] = -6000;
return recorded == 12000 && ring.read(-1)->sample[31] == -6000;
```

These offsets are known valid and there is no external transfer here. Handle null for dynamic offsets or conflicting transfers. A later advance to 14 recycles physical cell 1 into the far future and clears it. Locally retained sample values survive that reset. A retained pointer cannot stand in for a copy.

V1's [slot lookup](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h) and [USB adapter](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp) use eight 1 ms slots, independent +2 and −1 cursors and a mask. V01 replays those offsets, advancing the second cursor every other turn as a stress case. A cursor names a physical position. Once overtaken it sees newer content. Convert the masked position into the declared interval before lookup. For eight slots with three future blocks use −4…+3. D01 rejects −5 and +4 where the older mask aliases. The v2 comparison uses 32 frames per block and the R207 golden positions. Neither USB cadence nor audio rendering is simulated.

## Handoff rule

Plan each local job in order on one core. For an external reader, submit a borrow after the writer, keep that cell immutable, synchronize before consumption and retire on the owner after completion. For an external writer, receive exclusively, publish the complete block and synchronize the return before calling complete. A release/acquire flag in the native fixture represents the return. Thread creation publishes the input descriptor. No polling belongs in the PB job. DMA requires a device-specific submit barrier, cache handling where needed and confirmation that access stopped even on failure. A ticket checks identity, not memory visibility.

Reserve at most one transfer per track. Retire before another submission, conflicting access or advance to borrowed block + history + 1. If late, skip the affected use, keep storage pinned and catch up after quiescence. Disjoint local work remains available. Drain callbacks before address reuse. D12 remote copies have separate identities and lifetimes.

## Cost for one edit

Linked text bytes with Cortex Thumb GCC 12, -Os, section collection and newlib nano. The entry accepts a variable offset, reads sample 31, overwrites and returns the before/after difference. This lets the compiler forward the stored value. Setup, advance, external publication and the scheduler are outside this comparison.

| Path | M0+ | M33 | Owner bytes on Arm |
|---|---:|---:|---:|
| Unchecked masked index | 24 | 24 | 16 |
| Approved D01 edit | 56 | 46 | 32 |
| R207 three leases | 616 | 492 | 24 |
| Lean R207 probe | 432 | 306 | 24 |

All share 512 bytes of PCM. Zero whole-window copies on the local edit path. Both direct paths have zero atomic operations. The three-role R207 success path has two relaxed loads, three acquire compare-exchanges, two release decrements and one release store. This is a separate lease for each role, not the minimum possible under one exclusive writer. R207 can also amortize access within one lease. Recycle clears one 64-byte cell per elapsed block up to the ring size. D01 always carries transfer state and a conflict check. Its benefit here is smaller hot code, not smaller owner state.

M0+ links 72 + 44 bytes of Pico atomic helpers including spinlock paths. M33 uses inline atomics. Zero-initializing both lease descriptors also pulls in memset (166 / 168 bytes). The lean sensitivity probe initializes only the track fields read by this pinned implementation. Keep the documented zero initialization in consumers. Helper code may already be shared in a larger image. No cycle or strict timing conclusion follows from linked bytes.
