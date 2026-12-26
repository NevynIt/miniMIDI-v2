# R179 · Crossing 1.5 external media

**For R178, R183 and R184.** Use a fresh copy of the 38 MiB `CROSS15.BIN` file on writable SD or USB storage. Keep the master and source assets intact. Replacing a working file erases its saves. No firmware rebuild is needed to save, restart or exchange MMP1 projects. The media adapter does not implement a second player.

## Connect

Use the R178 C++20 runtime with `CROSSING_SMALL`. Include `control.hpp` before `blocks.hpp`. Compile the same cache setting throughout. Use static lifetime for the objects and keep each at its original address.

```cpp
static mm179::Medium medium;
bool load(mm179::IO file) {
  if (!medium.mount(file)) return false;
  if (!crossing::install(true, {&medium, medium.sizes[0], medium.readGM}) ||
      !crossing::install(false, {&medium, medium.sizes[1], medium.readPocket}))
    return false;
  return crossing::mount(medium.current(), medium.store());
}
bool saveStopped() {
  auto sink = medium.begin();
  if (!sink.write) return false;
  auto bytes = crossing::commit(sink);
  return bytes && medium.commit(bytes);
}
```

- IO callbacks use byte offsets within the file. Supply the actual byte length, nonzero unique connection epoch and current session callback. Return zero on removal. Reads and writes must transfer the complete range. Sync must acknowledge durable completion. Null write and sync allow read-only use. Check `medium.live()`, `fault`, `degraded` and the player diagnostic. Retire players and all borrowed callbacks before remounting. Never reuse an epoch or an old sink.
- For a block backend, `mm179::Blocks{ctx,epoch,transfer,barrier}.file(size)` requires a **persistent** Blocks instance. Translate file sectors through the filesystem or an exclusively owned verified contiguous extent. SD transfer receives relative LBA and 1–4 sectors. For USB use `mm179::MSC{ctx,firstLBA,submit}` as the Blocks context with MSC::transfer and MSC::sync. The session callback unwraps MSC.ctx. Validate the entire allocated extent before permitting writes. Do not direct file offsets to the raw disk origin. Handle DMA alignment, timeouts, command status, matching tags and device leases in the transport. See driver.hpp for simulated wiring.
- Serialize all calls. No interrupt or class callback may wait on this interface. The eight 2 KiB cache entries are shared between sample and project reads. Prefetch using readGM/readPocket on the foreground owner. Misses are synchronous. For the slow USB profile use offline preparation, project transfers or a separately staged fast working copy. Do not enable live tape unless the backend meets the deadline. The component has no asynchronous scheduler.
- `song(0..4)` selects Crossing, Drum-Room, Glass-Harbour, Moon-Kite and Red-Line. `current()` returns the last intact commit or Crossing and pins that source. Only call it when acquiring or replacing the sole active source. Use `mm164::Player` directly with `medium.store()` if the board does not use control.cpp. The same source and sink interfaces accept external MMP1 bytes. Export by reading the exact source length. Import by streaming chunks to begin(), syncing and committing the final length. Validate player compatibility before promoting an unfamiliar project. Commit checks the container and section checksums, not semantic compatibility. No automatic remapping of missing sounds.
- Use fresh take IDs, at most three scratch IDs per mount. Page numbers start at zero. Finish recording and stop before saving. One 1-second take uses 100 × 2,048 bytes. Each scratch extent holds 1,024 pages, enough for ten seconds. An oversized project or take must be refused. A saved project carries both completed takes. Incomplete takes and unsaved scratch are discarded at restart. Save checkpoints update last recovery without changing the factory songs. An explicit startup preference remains the host's responsibility.
- The first 16 MiB hold an indexed bank and songs. MiB 16 holds page CRCs and three independent commit markers. Three 5 MiB project slots start at MiB 17 and three 2 MiB scratch slots at MiB 32. Begin invalidates and flushes an inactive marker. Commit flushes the image, validates it from storage, then publishes and flushes the marker. In a failed final flush the new valid generation may already be durable. Remount to determine the winner. Keep independent backups. CRCs detect damage, not hostile input.

## Reproduce

Run `bash verify.sh` in the staged directory on Linux with Bash, tar, GNU utilities, Python 3, JDK 17 with JNI headers, GCC 12 C++20 and Arm GNU 12.2.1. Set JAVA_HOME for a non-default JDK. All tests run in scratch with software audio buffers. The archive includes the exact Android host sources, sample sources, dependencies and R178 constrained snapshot. The checker regenerates the medium, compares it byte for byte and tests a disposable RAM copy. To export from the checkout run `RP=/path/to/R178 bash stage.sh /fresh/absolute/path`. Recheck player.sha256 when the shared player changes.

Android source is labs/android `121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838` under labs/android/r170. TimGM6mb.sf2 remains unmodified under GPL-2 with NOTICE.txt and GPL-2.txt. The full editable SoundFont, original Pocket WAVs, songs, MIT LICENSE.txt, balance.py and bank.py are included in inputs.tar.gz. Keep these sources and notices with the pack. Other component notices remain in their source trees.
