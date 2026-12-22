# R118 · Musical console over Alpha CDC

Vendor `console.hpp` beside Patchbay's `rack.hpp` at `8824ebaa0cff82977492cdd221e902de4811f230`. Include APC Live's `performance/music.hpp` and its normal dependencies at `7abeff13487f99edf4a90ba75ce760a6afa2f92e`. C++20, Fixed16, no allocator or interpreter needed by the adapter. Run `bash r118/build.sh` from `labs/lua-runtime` with these Git objects locally available. It extracts pinned inputs into build-r118, builds the native example and runs the ES module client against that process. No R116 dependency.

### Integration

1. Keep one `r118::Console console(music,rack)` on the **music owner**. Use Alpha's actual R117 authority. Reconstruct the console on Alpha reboot. Set `console.session(generation)` on attach with a nonzero token unique across links and boots. Retire with zero on DTR loss or unmount. Flush partial input, old replies and any queued command from that session. A complete accepted commit is now the instrument's. A partial upload dies with its session.
2. On core 0 use `r118::Line::feed(byte,command)` instead of the existing line collector. Send `legacy` lines unchanged to the original native recovery/ROLES handler using `line.text` immediately. Discard `invalid`. Never forward an M1 line to the shell. Pass complete `musical` commands to the music owner through a bounded queue. Cap work per poll. Keep native Panic out of band and ahead of waits, even with no TX space. Never accept fixture @ controls on CDC.
3. At each 48-frame boundary, honor Panic, process panel edits, call `console.changed()` for accepted external strip or clip changes, run `rack.begin(k,boots)` then `console.begin(k)` before rendering. Use one monotonically increasing block counter including when stopped. Handle at most one complete command with `console.handle(command,reply,&fit)` on that same owner. Copy `reply.n` bytes of `reply.line` into a bounded TX slot. Never wait for a reader. Reject a musical edit if the required capacity is unavailable. The adapter assumes the stock APC Song and ids mirror its gated rows. Do not mix independent raw recorder rows onto the same clip.
4. Only a **new waiting** F needs the placement owner to dispatch `console.cue()`. Bind the admission fit to this plan. No fit means unavailable. Collect genuine affirmative votes with `rack.ack` before the boundary. The owner alone routes actual remote sound. F requests C room 0 short, 1 long or 2 removed. Other eligible layers are preserved. The local fixture supplies simulated costs and votes. It demonstrates control decisions, with stock Live audio only.

### Browser

Import `MusicClient` from `client.mjs`. Its callback takes one complete ASCII line including LF and returns a promise for the corresponding reply line. Use a single outstanding request. No device discovery or automatic sound on page load.

```js
const c = new MusicClient(exchange);
const h = await c.hello();
const reed = await c.read(2);
const clip = await c.phrase(2, 0);
clip.cells[48] = 69;                   // C5 to A4 in the local fixture
const when = (Math.floor(h.block / 4000) + 1) * 4000;
await c.upload(2, 0, clip.cells, clip.revision, when);
// On a lost reply reconnect, then read without repeating the commit.
const proof = await c.reconcile();
```

At 120 BPM the fixture loops every 4,000 blocks. Choose a future boundary with enough lead time in the actual transport. `ready` means accepted for that block. `applied` means the target confirmed it. `reconcile` uses only H, R and Q and checks boot, ID, address, base, deadline, digest, applied revision and all 64 bytes. Retain `c.pending` across a client replacement. An intervening request can supersede the single receipt. Report unknown on loss of evidence.

`set(track,field,value,base)` takes tone, volume, pan, x or y with a 0–127 value and a current read revision. `place(room,await c.graph(),when)` uses the independently versioned R117 graph. Check `receipt()` and `graph()` after the target. Track indices are 0–7, slots 0–4. Read any strip. Phrase edits cover tracks 1–7. Kit has multiple simultaneous hits and is deliberately excluded. No focus, clock, file, admin, arbitrary source or note ownership controls on this link.

The example edits one Reed note with a missing commit reply, disconnects, reads old data at block 3999 and new data at 4000. A4 plays at frames 336000 and 528000. Reference logs are in `results/`. See `fixture.hpp` for the native calls and `verify.mjs` for the client and simulated clock.

## Real USB transport and R105 overlay

Import `openMusicPort` from `serial.mjs` separately. On a user gesture choose `const link = await openMusicPort(await navigator.serial.requestPort())` and construct `new MusicClient(link.exchange)`. Call `await link.close()` on exit or before replacing the link. A timeout retires the transport. Keep the pending record and pass it to the new client's `reconcile(previous.pending)`. The client sends only checksum-framed musical lines. The test in `parity.mjs` splits replies into individual bytes and discards the acknowledgement through an in-memory Web Streams port.

Run `bash r118/link.sh` to apply `r105.patch` to a **private build copy** of APC Emulator `64061fdd9210dfe88fb06931cbe32bf4b68a3c8a`. Requires the same cached pinned USB dependencies as R105. This compares the original native-only Alpha link with **R105-M1** using `mailbox.hpp`. The latter reports only Alpha, rejects placement without fitted workers and preserves native MIDI, recovery, storage, digital Panic, GPIO restrictions and the standalone clock. It grants no votes. A dedicated rack integrator can supply current boots, costs and the genuine acknowledgement path. Keep transport off the render path and update the external edit epoch on actual panel writes. The example conservatively invalidates drafts on panel input. The R105 overlay has only been linked offline. No device use or claimed firmware performance.

## Timing update for the R105 integration

One pitch edit now updates just the matching Sequencer row. The Thumb count for publication in the local M33 fixture fell from 12,048 to 1,404 instructions. Dense replacement used 18,600. Since R105 previously measured just 39 µs slack at 150 MHz in one concert block, its patch constructs `Console(music, rack, true)`. While playing this profile accepts one changed nonempty cell or an identical phrase, and returns `cpu` for operations requiring compaction. Stop playback to apply a dense rewrite or erase. The ordinary constructor exercises all 32 cells during playback in the local fixture. No guarantees of physical deadline margin. The wire format is unchanged.

This supersedes the first link estimate. With the faster publication path the linked overlay adds 1,476 bytes through flash end and 1,936 bytes through SRAM BSS end relative to the installed R105 source. The program itself runs from SRAM. For the estimated path and transfer tests run `bash r118/arm.sh`, `bash r118/faults.sh` and `bash r118/bench.sh` after the native build.
