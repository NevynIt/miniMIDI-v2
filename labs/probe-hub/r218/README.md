# R218 · Nonblocking diagnostics v1

[Run the console](https://ai.dweomyr.it/minimidi/probe-hub/#r218) · [API](diag.h) · [Golden trace](golden.csv) · [Build evidence](evidence.txt)

Can a console that stops reading change a processing block's result? In the 28-block replay all words matched a continuously drained copy. At frame 192 the four-frame transport filled. At 448 the eight-record trace ring rejected its first new log. Detach discarded the pending query, reconnect preserved device history, and a fresh query returned six drops while the live counter reached seven. Final injected counts were four overruns, six underruns and 28 IRQs. No hardware, physical IRQ measurement, playback or timing qualification.

## Import

Use diag.c and diag.h with R209 comm.c and include/mm_comm.h plus R204 include/fw.h. C11 and GCC-compatible aligned 32-bit atomic loads/stores required. Cross builds have no unresolved symbols, heap, stdio or runtime lock calls. Zero-initialize naturally aligned storage in shared coherent SRAM. Supply one ring per PB writer, one non-reentrant IRQ writer per IRQ counter and one RR consumer. Never read live fields with plain loads concurrently. Do not mix multiple producers. Session changes require quiescent transport users per R209.

```c
static diag_ring history;
static diag_sink console;
static mc_link link;
static mc_session session = {1, 1};
/* At startup */ mc_reset(&link, session);
/* IRQ */ diag_irq(&history);
/* PB after computing word */ (void)diag_log(&history, &block->clock, word, over, under);
/* One RR turn */ (void)diag_step(&history, &console, &link, session);
```

- PB appends one absolute frame and observation word. MC_BUSY drops newest immediately. No waits, retries or console calls. Flags count one occurrence each even on refusal. All four counters saturate at UINT32_MAX. IRQ only increments its own counter.
- Give RR exclusive use of the device side of the R209 byte queues. Enqueue a two-byte question mark plus LF via mc_put_bytes MC_RX. Read MC_TX via mc_get_bytes. One transport frame per reply. Little-endian S + four u32 values (overrun, underrun, IRQ, dropped), ! for malformed requests, T + u64 frame + u32 word for unsolicited records. Snapshots are individually atomic, without a shared sampling instant.
- One step takes at most one RX frame and offers one TX frame. R209 caps each copy at 64 bytes. MC_BUSY preserves one pending response or leaves the trace in place. Command priority can starve telemetry. MC_EMPTY means no work. MC_DOWN rejects detached or stale sessions. Reset to {0,0} to detach, then a fresh nonzero generation to reconnect. Old queued transport frames and held replies are discarded. Ring and counters span connections to the same trusted console. Clear them while quiescent before changing trust domains.

## Acceptance

Run `bash check.sh` here on the shared Linux host. It checks both SHA256SUMS digests and files under /mnt/data/Firmware. R204 1ce55d19b1374744b0a157f0f4a245b5cda60c47 supplies v1, runner and ordered PB/Callable/RR fixtures. R209 d1f718a124df9ffffc58fb7a2256e99c3d111e20 supplies the real byte queues. Plan 603a5a2, architecture 3a51b72. Reuses R26's producer isolation, R43's session separation and Probe Hub DIAG counter reporting. No Lua or physical console dependency.

GCC native and Clang WASM compare every CSV field. ASan/UBSan tests cover cursor wrap, high frame bits, IRQ saturation, full RX/TX, stale generations, malformed queries, 100000 concurrent log attempts, and all five valid R204 fixtures against uninstrumented entries with transport absent. The demo cycles case zero's ordered events every three blocks, 32 frames at 48 kHz, at most two events per block. The test runner allows four blocks and four events each. No voices or synthesis. Columns are action, first frame, PB word, log status, service status, received tag, trace frame low or snapshot drops, ring depth, TX depth, overruns, underruns, IRQs, drops, generation, query status. Actions 0–4 read, stall, detach, attach, query. The native harness alone prints rows.

Arm GCC 12.2.1 -Os Thumb soft ABI freestanding, linked at 0x20000000 including mc_reset and R209 byte dependencies. M0+ / M33 text 906 / 856 bytes, data 0, linker BSS padding 2 / 0. Caller storage 152 ring + 76 sink + 1320 shared link, no heap. Static stack estimates in bytes from GCC, PB logging 24 / 16, IRQ 8 / 0, RR including deepest transport calls 176 / 160. Allow separately for callers, interrupts and context. Unicorn M0 ISA approximation and M33 execute the linked full, IRQ, detached and backpressure paths. No WCET claim or proof of scheduler deadlines. Replay render and recovery checks on integrating PC, WASM and RP targets.

From the owner checkout `bash check.sh --publish` embeds the compiled module in the existing Labs page. Run `/opt/browser-venv/bin/python browser.py http://CONTAINER_IP:8113` for muted 360 and 1280 px comparison and interactive reset, stall, query and reconnect checks. Server test uses the Labs origin behind authenticated access.
