# Architecture and resource use

```mermaid
flowchart LR
  CLI["probe CLI + serial lock"] --> Control["CDC 0 · Probe Control"]
  CLI --> O["OpenOCD ◀ GDB"]
  O --> D["CMSIS-DAP v2 bulk"]
  CLI --> U["picotool · USB ROM only"]
  subgraph zero["Waveshare Zero · one USB device"]
    Control --> H["Hub · slot, generation, commands"]
    D --> Q["8 tagged packets"]
    Q --> H
    H --> S["CMSIS-DAP · one PIO0 SWD machine"]
    H --> R["Pin release + reboot"]
    R --> ROM["ROM BOOTSEL"]
    C["CDC 1, 2, 3"] <--> B["3 RX + 3 TX rings"]
    B <--> T["75 µs timer · two hardware UARTs + PIO1"]
  end
  U --> ROM
  Term["Serial clients"] <--> C
  S -->|"one pair at a time"| P["Pico 1 · Pico 2 · Pico 3"]
  T <-->|"three independent pairs"| P
```

The [bench wiring profile](wiring.md#long-edges-only) maps CDC 1 to A on PIO1, CDC 2 to B on UART0 and CDC 3 to C on UART1. SWD uses PIO0. B has SWCLK on GP3 and SWDIO on GP2. The state machine sets pin directions using the pair’s bit mask so GP4 remains available to C.

The offline workbench, stock demos and native tests compile [the same state machine](../src/core.cpp) and [packet admission logic](../src/dap.cpp). [Their electrical model](../src/sim.cpp) counts routed writes and resets. It has no USB link to the probe. The [server](../tools/serve.py) accepts only five static paths.

## What was kept

The [unchanged v2.3.1 build](../artifacts/baseline/debugprobe-v2.3.1-pico.uf2) remains separate. The Zero build uses the pinned upstream DAP.c, DAP_config.h, serial-number algorithm, PIO SWD program and CMSIS-to-PIO implementation. The adapted USB descriptors keep the vendor debug function and WinUSB binding. [Sources and notices](../licenses/README.md) identify changes.

The original board gate, static SWD GPIO assumptions, single-UART task and UART stdio conflict with this board. A separate CMake target uses the SDK Zero definition, omits FreeRTOS and USB/UART stdio and runs a single foreground owner for command dispatch, SWD and TinyUSB. The periodic interrupt moves UART bytes only. No competing core or context can remap SWD in the middle of a packet. Startup releases the centrally defined [signal set](../src/pins.h) and disables pulls. GP15 and the optional GP16 LED are outside it.

## What survives a lost host?

**Queued requests.** Only one DAP OUT transfer is armed at once. The DCD completion hook tags it with the admitted generation before TinyUSB dispatch. The busy check also examines DPRAM FULL, the undispatched completion flag and outstanding IN. The foreground stores the slot and generation with each packet. A delayed completion or popped packet must still belong to the selected generation at execution. Deferred `QueueCommands` packets wait for a terminator. The ring holds eight packets and the upstream engine advertises six.

**A live or dying process.** An ordinary DAP packet has no owner field. A short gap between Disconnect and Connect is normal even within one OpenOCD operation. The [CLI](../host/link.py) holds a nonblocking Linux file lock per probe through the entire operation, including these gaps. It passes the descriptor to child processes and binds them to the supervisor with a parent-death signal plus a parent identity check. A separate short lock serializes CDC transactions. Queries can run while a GDB server owns SWD. A stopped or silent debugger has no expiry. An operator using raw USB tools must guarantee exclusive ownership. A fresh request from an unmanaged surviving client cannot be attributed to an earlier slot by standard CMSIS-DAP.

**Changes of selection.** SELECT reserves an idle route. DAP Connect sets the PIO mapping and drives only the selected pair. Disconnect or invalidation stops SM0, changes the old pins to inputs without pulls, releases optional RUN, clears FIFOs and restarts the machine. Selection changes also clear protocol configuration. A forced release discards the queue and ends at slot 0. No automatic resume or reset is safe after a partial flash. If a debug reply has already reached the USB controller, reuse is blocked until completion. After 150 ms with an orphaned IN and a drained control reply, the exceptional path detaches USB for 25 ms to clear endpoint ownership. A stalled control reply also gets a 500 ms bound on that path. This can interrupt serial clients. Ordinary switching does not disable UARTs.

**Link loss.** Bus reset, suspend or unplug invalidates the session and disables bridges. A lost application without an electrical USB event can leave SWD active. The watchdog supervises the foreground with a 1.5 s timeout. A reset begins deselected, with no UART pair enabled. Neither a watchdog nor a software command can recover every broken firmware or USB stack.

**Interrupted programming.** The current target may be left halted, running a RAM stub or partially written. Each managed flash samples the physical flash UID and compares it against its saved slot. Each chunk checks the UID again in the SRAM routine just before erase. There is no automatic continuation on the next selected slot. Probe updates use a separate durable journal and a USB route plus same-handle flash identity check. See [recovery](operations.md#interrupted-update).

## Debug and reset

The packet parser bounds input and worst-case reply lengths before running the first subcommand. It accepts SWD, transfer configuration, block and single transfers, write-abort, status, info, SWJ and SWD sequences, pins, clocks and bounded delays. It rejects lifecycle changes in groups and JTAG. Requested clocks are 10 kHz to 24 MHz with a rounded PIO divider. A slow transfer can reach the 18 ms packet limit. Prefer 1–3 MHz. Delay is limited to 1 ms and SWJ pin wait to 10 ms. An abort command can be acknowledged at a packet boundary. In-flight synchronous work relies on deadline and link interruption checks. Vendor-specific, SWO and JTAG commands are unsupported.

A manual DAP SWJ_Pins write parks SM0 after draining its FIFO. Its waiting PULL instruction would otherwise drive SWCLK low again. The requested levels persist across read-only pin queries. The next transfer restarts the machine. Release restores the input state even when SM0 was parked. This behavior was [checked over SWD on a bare Pico](onboard.md).

Default `RESET N` activates multidrop SWD, selects RP2040 core 0, verifies DPIDR, requests debug power and configures the MEM-AP. It stops the watchdog, clears scratch 4, selects the SDK reset domains, loads a nominal 10 ms interval and enables the watchdog. A target with a stopped watchdog tick, inaccessible SWD or custom boot path may need other recovery. Regular DAP ResetTarget follows upstream's no-device-specific-reset response unless the RUN profile is used. It never silently asserts a missing RUN line. The separate CLI operation uses the whole-chip watchdog because a core-only reset may leave shared locks behind.

## Serial and scheduling

Each UART has a pair of 2048-byte single-producer/single-consumer rings. The timer moves at most 16 bytes per direction per port. It never waits on USB. The foreground moves at most 128 bytes per direction per port each pass, subject to FIFO space. Host-to-target backpressure stops draining CDC when a TX ring fills. Target-to-host overflow increments a counter and drops bytes. One stalled reader has no shared queue with the others.

PIO1 runs independent TX and RX programs at eight clock cycles per bit. A start edge qualifies the receiver, followed by a sample at cycle 12 and every eight cycles thereafter. A bad stop sets a per-machine flag. A joined FIFO holds eight words per direction, about 694 µs at 115200 8N1. A 75 µs service interval leaves headroom in the model. The [physical USB test](commissioning.md) exercised the timer and rings. External signal timing and worst-case interrupt latency remain open. `pio1` assigns two more machines to the existing Target 1 wires for a controlled comparison.

## Linked resource budget

Measured from the [release ELF files](../artifacts/zero/) with `python3 tools/resources.py`. Values are bytes. MCU limits are 270,336 bytes SRAM and 2,097,152 bytes flash. Static RAM includes vectors, executable code copied to RAM, initialized data and BSS. Each profile reserves another 4,096 bytes for the one stack and 2,048 bytes minimum heap. The last column subtracts these too. It is an upper bound before allocator growth and linker bank placement.

| Profile | Flash | Static RAM | Reserved total RAM | Unreserved RAM |
|---|---:|---:|---:|---:|
| hub | 51,440 | 81,248 | 87,392 | 182,944 |
| rescue | 35,716 | 53,028 | 59,172 | 211,164 |
| diagnostic | 51,352 | 81,984 | 88,128 | 182,208 |
| led | 51,720 | 81,524 | 87,668 | 182,668 |
| pio1 | 51,488 | 81,296 | 87,440 | 182,896 |
| run | 52,080 | 81,888 | 88,032 | 182,304 |

- The hub has 12,288 bytes of UART ring payload, 12,288 bytes of CDC FIFO payload and 576 bytes of tagged DAP slots. These are included above. There is no application allocation per request. The largest individual compiler stack estimates are 416 bytes for DAP dispatch and 328 for control. These omit caller chains and interrupt nesting. A 32-byte guard and `DIAG stack_free` support on-board validation. The [bare Pico run](onboard.md) reported 3,076 bytes free in its default test image. The [Zero under USB and SWD load](commissioning.md) reported 3,068 bytes free. These observations do not bound every possible call path.
- The [descriptor test](../tests/check_usb.py) reads the linked bytes. One vendor interface and four CDC associations make nine USB interfaces and five logical functions. Bulk OUT/IN pairs use endpoint numbers 1, 3, 5, 7 and 9. CDC notifications use IN 2, 4, 6 and 8. Budgeting 384 bytes for the registers and both fixed EP0 buffers, ten double-buffered 64-byte bulk endpoints and four rounded 64-byte interrupt endpoints gives 1,920 of 4,096 bytes USB DPRAM, separate from SRAM. The [four-port spare](../r74/README.md) adds one CDC pair and one notification for a total of 2,240 bytes.
- SWD uses PIO0 SM0 and 11 of 32 instructions. The optional LED adds SM1 and four instructions. PIO1 uses 14 of 32 instructions and two of four machines, or all four on `pio1`. No DMA channels are claimed. The LED profile adds 280 bytes flash and 276 bytes static RAM. Each 24-bit update occupies 30 µs of the dedicated machine at 800 kbit/s, up to 20 updates/s. No busy waits or LED observation are required. The [load comparison](verification.md) supports leaving it off by default for a headless bench.
