# R207 · FW-E02-MEM v1 · Audio Buffers

[Follow cell 1](https://ai.dweomyr.it/minimidi/audio-buffers/#r207) · [Test output and Arm object hashes](evidence.txt)

Can a prepared write survive becoming current and a later history edit, without waiting on unrelated tracks? Yes in the offline contract. In the eight-cell replay block 6 schedules +12000 for block 9. At 10 a writer replaces that history with −6000. At 14 the same physical cell becomes +3 and clears. Each row of golden.csv gives the absolute block and sample 31 from physical cells 0 through 7. The page consumes this checked trace.

## Consumer handoff

Import memory.h and memory.c from labs/audio-buffers/r207 (staged revision in REVISION), plus include/fw.h from Probe Hub R204 1ce55d19b1374744b0a157f0f4a245b5cda60c47. Compile as C11 with GCC or Clang, link from C or C++17. No runner in production. See trace.c for setup, check.c for a FW-T05 v1 PB callback and consumer.cpp for concurrent publication. The retries there are host test load only.

- Give mm_init a live, 64-byte aligned array of mm_cell with the actual capacity in cells. Use separate arenas per placement. Allocate once before playback. mm_reserve provides nonrotating cells. mm_bind reserves a fresh zeroed track of N power-of-two cells with F in [0,N). Failed reservations consume nothing. Retire all users before resetting an arena. Never duplicate a live descriptor.
- A single scheduling owner calls mm_advance before dispatch with absolute block (first frame / 32). Coordinate dispatch so jobs acquire the intended block. Equal time does nothing, backwards fails, a stall clears the newest min(elapsed,N) cells ending at +F. History spans N−F−1. Signed offsets alias modulo N. No saturating mix or implicit addition.
- Acquire a zero-initialized read or write lease once per job and track. Resolve each delta once for 32 native signed mono samples. Writer access includes reading for in-place edits. Release each reader or publish the writer exactly once. Never retain a pointer beyond that point. A reader pins the entire track, including its block number. Another track can advance independently. A failed acquisition or busy advance changes nothing. Defer or skip according to scheduler policy and catch up from absolute time. Weak compare-exchange may also refuse under interference. No fairness guarantee.
- One 32-bit gate per track counts readers up to UINT32_MAX−1 or marks a sole writer. Release/acquire publishes CPU edits. DMA needs separate completion and cache handling before retirement. No binding graph swap, hardware clock or queue here.

## Replay and limits

Run `bash check.sh pc` here with GCC/G++, pthreads, sanitizers and coreutils. Set R204 to an absolute staged directory if outside /mnt/data/Firmware. `bash check.sh` adds Clang wasm32 via /opt/emsdk, Node and Arm GCC. Both traces must diff cleanly. The script verifies the R204 manifest before use. From the lab run `python3 -B host/site.py` with existing site assets, then `PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python r207/browser.py http://$(hostname -I | awk '{print $1}'):8104/` against the existing origin.

5,715 cases span N=1…64 powers of two, every F, elapsed 0…N+1 across 32-bit rollover, every sample, guards, invalid setup and rewind. R204 runs four 48 kHz blocks with one note at frame 31, two readers, refused competing access and a later overwrite. RR and callable are doubles. C++ checks intact monotone observations through the final publication, allowing skipped versions. WASM is single-thread replay only.

No heap or globals in provider. One cell costs 64 bytes. Prepare clears 32N samples. Normal advance clears 32, catch-up at most 32N. One acquisition attempt per operation, no per-sample synchronization, events, voices or queues. Arm GCC 12.2.1 -Os Thumb object text 512 B M0+ and 482 B M33, zero data/BSS. Stack figures in evidence are own frames. Advance plus writer accounts for 80/48 B before runtime helpers. Both objects need memset and M0+ also needs atomic helpers. Confirm multicore semantics and SRAM placement of helpers, code, descriptors, stacks and cells before admission. No linked target, cycle counts, WCET, DMA or physical qualification. Replay the same golden on PC, WASM and both RP integrations before relying on parity.

Plan 603a5a2, architecture 3a51b72 chapters 02/08. Reuses Audio Buffers ADRs 0002/0004/0005 and R15's 32-frame processing convention. R97's 48-frame speaker packing stays downstream. Original miniMIDI code under repository license.
