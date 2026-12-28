# V02 · One native kernel, many voices

[Play the comparison](index.html) · [Measured blocks](counts.txt) · [Inventory](coverage.csv) · [Reproduce](CHECKS.md)

**Keep both dispatch shapes.** Use one prepared job per instrument bank when its voices share a lifetime. Separate jobs remain useful for independent wiring and retirement. Eight held voices on the M33 model saved 123 instructions (0.68%) and 56 job bytes in a batch, while the observed stack grew eight bytes. No new contract fields or scheduler policy needed.

Select eight voices, compare the two call modes, then scrub to block 825. The first slot changes to MIDI 76 at block 600. The stolen note's release at 825 leaves the replacement playing. Amber shows the actual release at 1200. The comparison plays three transposed chords through the C++ jobs in WASM. Synthesis is local, with conservative preview volume and no MIDI device.

## What to import

Use [voice.hpp](voice.hpp) and [voice.cpp](voice.cpp) in labs/contract-design/experiments/V02 with the pinned includes in [run.sh](run.sh). This is an experimental consumer library. D03R owns Job, Voices and native entries. D02 owns MIDI windows. D01 owns PCM. D10 checks package compatibility and D12 checks lane reservations in separate preparation probes. Playback needs neither a network nor a loader.

For three slots, declare a Job of Bank<3> and export it with MINIMIDI_JOB_V1 as in [listen.cpp](listen.cpp). Prepare Dispatch<3,3> once. Use Dispatch<3,1> with the mono entry for separate jobs. Both accept the same Owner<3> action slice. Keep each processor and the shared table resident until stop. One owner consumes one ordered D02 window per block. Then run dispatch, retire completed slots and publish the saturated PCM. Stop before changing shapes. On failure suppress the block, stop all jobs, reset the owner and prepare afresh. Never replay a partially applied window.

The owner handles channel-one notes on route zero at block boundaries. It rejects nonzero offsets in this comparison. The separate D03R player replay checks intra-block offsets. One key retriggers its slot, then vacancies, oldest tails and oldest held notes determine allocation for new keys. Each stolen held note incurs one pending release for that key. The 16-bit counters fail closed at capacity. Late releases consume that debt first. This FIFO policy is local to this experiment. At most 51 events each scan at most eight slots per pass. The 256-byte debt array is shared across the bank and absent from kernel-only users.

## What the linked images cost

Each image contains one 1,536-byte immutable wave and pitch table, one sound function and N distinct 8-byte FM states. No heap. Job storage includes those states. Separate Arm jobs cost 16 bytes each. A batch costs 8 + 8N. Actions cost four bytes per voice inside Owner. Total Arm owner sizes are 268, 280 and 312 bytes. The measurement harness uses a standalone command array instead of this owner, so do not bill it twice.

| Slots | Arm job bytes separate → batch | M0+ held instructions | M33 held instructions |
|---|---:|---:|---:|
| 1 | 16 → 16 | 4,058 → 4,058 | 2,592 → 2,592 |
| 3 | 48 → 32 | 11,296 → 11,230 | 7,038 → 7,005 |
| 8 | 128 → 72 | 29,371 → 29,136 | 18,138 → 18,015 |

At eight slots M0+ linked code and padding cost 784 → 796 bytes, M33 712 → 728. Add the table and a four-byte measurement constant. At eight slots the measured stacks are 268 → 284 and 256 → 264 bytes respectively, including the 128-byte accumulator. Add a 64-byte exclusive output block. See counts.txt for every variant. Individual and batch are the same build at one voice.

Counts include the outer runner, indirect native PB dispatch, job checks, kernel calls, accumulator clearing, mix and saturation. They exclude setup, MIDI allocation, retirement, interrupts and physical memory contention. The emulator renders prepared voice actions from native ownership tests. Neither cycle guarantees nor a universal eight-voice capacity follow. Admission here means the offline dimension and memory profile only.
