# R279 · FW-Q07 · Storage headroom

[Replay a storage stall](https://ai.dweomyr.it/minimidi/object-store/?headroom) · [Distributions](latency.csv) · [Window sweep](evidence.txt)

**Hold simultaneous physical read/write qualification.** PiZero was absent. Only archived measurements were authorized. Keep saves, directory creation and sync outside streaming. Prime 16 KiB for the tested single stereo stream and service playback during media waits. For strict deadlines preload or reject until sustained concurrent tests establish a safe bound.

## Physical evidence

R138 RP2040-PiZero SD and R140 Alpha RP2350 hub USB, matched client, two passes per load. Nearest-rank operation durations in microseconds. L1 adds cooperative three-oscillator rendering, L0 is idle. Stalls here mean at least 10 ms. See latency.csv for 512 B through 8 KiB, random and four-cursor reads and metadata.

| Operation | n | p50 | p95 | p99 | max | stalls |
|---|---:|---:|---:|---:|---:|---:|
| SD loaded sequential 2048 B |256|1785|30878|33158|33352|16|
| USB loaded sequential 2048 B |256|5788|7778|7785|10781|2|
| SD save 8192 B |192|24968|31005|35266|36682|192|
| USB save 8192 B |192|131155|131176|637166|645153|192|

Separate paced 262144-frame captures at 48 kHz stereo 24-bit consumed 288000 B/s. At 4 KiB SD lost 2 and 3062 blocks, USB 68 and 66 (48 frames per block). All three 16 KiB passes per device ended with zero underruns and CRC 5979a188. Full lead is 56.89 ms, 49.78 ms after reserving a 2 KiB page. See *-paced.csv for low water, prefill and worst reads. R139/R140 sampler score rows include 121/184 clean SD and 130/192 clean USB across different test sets. Do not rank devices from those fractions. R103 Halo cold loading also saw 33992 µs USB reads on its earlier path. No fitted PSRAM transfer evidence.

## Replay contract

Import calls.json as twelve arrays of 128 completion intervals in µs. Keys are medium, pass and workload. Use replay.py run(calls,k) logic for a k KiB ring. Start full, consume to make space for one page, drain continuously during each span_us including prior result processing, clamp at empty and add 2048 B. Sum lost byte fractions then round up to frames. Sweep even KiB. These estimates use different traces and scheduling from the physical paced tests.

Read-only minimum rings for these finite passes were SD 12/4 KiB and USB 6/6 KiB. Add 40 ms on refill 33 and they become 22/14 and 16/16. Mixed inserts the first 32 separate 8192 B save spans in order before every fourth completion, excluding sync and creation. At 16 KiB all four fail. USB would require 1182 KiB initial buffering for this finite deficit alone. Repeated overload cannot be fixed by buffering. The full save distribution includes longer stalls than this prefix.

For comparison R269 mono S16, 32 frames per tick, two grants per tick, no deferral uses 16 blocks for batch space plus nine service ticks plus ceil(peak_us × 0.0015) gap ticks. Round up to KiB. Its synthetic 40 ms gap needs 6 KiB. The script checks the playback rule against R269 golden rows. Isolated gap extrapolations above 16 KiB exceed its tested grid. No firmware timing, SRAM allocation or new physical qualification follows from the model.

## Reproduce

From /mnt/data/Firmware/R279 run sha256sum -c SHA256SUMS then bash check.sh and node browser.cjs (Playwright, muted, existing Labs origin 8105). Open index.html standalone or use web/build.py integration. Authenticated edge untested. No new firmware component required.

Pinned sources from labs/object-store at 87821a0d8ddb. sd.csv and sd-{save,paced} from r138/results, usb equivalents and both score files from r140/results (R139 4d5226ef6dd7 comparison). inputs.sha pins copies. R269 9f81443525b0 and R238 e39d61109160 manifests checked and both original check.sh outputs matched evidence.txt. Upstream 603a5a2, architecture 3a51b72.

Before admitting either target, repeat paced reads under actual simultaneous save and flush with independent counters for queue delay, occupancy, underruns, write loss and CRC. Include long-tail stalls and verify responsive recovery. R161 persistence and R179/R185 software checks cannot establish this overlap. No hardware accessed or reserved by this analysis.
