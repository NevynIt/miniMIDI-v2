# Probe Control protocol 1

Use the CDC interface named **Probe Control**, DTR asserted, raw mode. Line rate on this interface does not affect a target. Send one printable ASCII command in uppercase with single spaces and LF or CRLF. Up to 95 bytes may precede LF, including an optional CR. A bad byte or oversized line invalidates the entire line through LF. Read one LF-terminated response before sending another. Responses fit in 448 bytes including LF. There are no unsolicited records. Closing DTR discards a partial command. It does not release a debug session.

Responses start with `OK <verb>` and usually contain space-separated `key=value` fields. Ignore additional fields. Counters are unsigned 32-bit values and wrap. An error is `ERR <code>`. The following is an illustrative exchange, with `>` marking host input.

```text
> SELECT 1
OK SELECT slot=1 epoch=4
> STATUS
OK STATUS slot=1 active=0 epoch=4 queued=0 pending=0
> RESET 2
ERR BUSY
> DESELECT
OK DESELECT slot=0
```

## Commands

`N` is exactly one digit from 1 to 3. Slot 0 in a reply means no selection.

| Request | Successful reply fields and effect |
|---|---|
| `HELP` | Lists verbs. `RELEASE_FORCE` represents two words. |
| `INFO` | `serial board profile proto run`. The RUN mask has bit 0 for Target 1 through bit 2 for Target 3. |
| `VERSION` | `version git build`. The full build string also appears in the UF2. |
| `PINS N` | `slot swclk swdio tx rx run run_enabled uart`. Zero GPIO numbers. The `bench` and `sides` profiles report `run=255 run_enabled=0` for an absent RUN pin. |
| `STATUS` | `slot active epoch queued pending`. Active means DAP connected. Pending includes transport work and a required reconnect. |
| `SELECT N` | `slot epoch`. Requires idle SWD. A new selection drops prior routing and increments the generation. Repeating an idle selection keeps its generation. No target access until a debug command. |
| `DESELECT` | `slot=0`. Requires idle SWD. Releases pins. |
| `RESET N` | `slot via=SWD` by default. Requires idle debug and either slot N or no selection. Uses a temporary SWD connection. Success means watchdog writes were acknowledged. Verify the next boot separately. In the alternate RUN build `via=RUN` indicates a low pulse and release. A different slot can continue its session during that pulse. |
| `RELEASE FORCE` | `OK RELEASE slot=0 epoch=…`. Discard outstanding debug work and release pins. No resume, watchdog write or RUN pulse. An unread USB response may require re-enumeration. |
| `UART N ON` or `UART N OFF` | `OK UART slot=N enabled=1` or `enabled=0`. Opt in only on a wired, powered pair. Independent of selection. |
| `DIAG` | Probe counters and resource observations described below. |
| `DIAG N` | `slot enabled baud rx tx overflow errors` for the UART, from the Zero's perspective. |
| `LOG` or `LOG K` | `ms event slot`. Read K records back from newest, default 0. Timestamps use the low 32 bits of the microsecond timer divided by 1000. |
| `SELFTEST` | Checks GPIO uniqueness (12 signal pins on `bench` and `sides`, 15 with the original reservations), queue bounds and selection invariants without probing targets. |
| `REBOOT` or `BOOTSEL` | `serial`. Requires idle and deselected. Acknowledge, release all signal pins and enter firmware restart or the RP2040 ROM. Re-open by identity. |

The `rescue` profile leaves target pins released and has control, identification, diagnostics, self-test and reboot features only. Its DAP endpoint returns an unsupported-command indication. Use `INFO` to identify this profile.

## Diagnostics

- `commands` counts control dispatches. `rejects` includes rejected commands and DAP packets. `packets` counts dequeued DAP packets. `stale` counts discarded work. `forced`, `faults` and `events` count forced releases, detected faults and event records. The circular log holds 24 records, or 128 on `diagnostic`.
- `usb` reports TinyUSB readiness. `mounts` counts host configuration events. `reset` reports watchdog or the combined power/RUN category. `oe` and `pulls` are hexadecimal masks sampled from pad configuration and output-enable status, bit N for Zero GPN, restricted to hub signals. `pio0` and `pio1` are decimal masks of running state machines. `dma=0`. `stack_free` estimates untouched bytes after startup above the guard. `loop_us` tracks the longest observed foreground interval.
- UART `rx` counts bytes read from hardware. `tx` counts bytes submitted to hardware. `overflow` includes ring drops, discarded queued bytes on shutdown or reconfiguration and observed hardware overruns. `errors` includes framing, parity, break and invalid line coding. Hardware flags can coalesce. Inspect sequence gaps and CRCs for end-to-end loss. Queued bytes can be discarded on configuration changes and disconnects.

On each Target UART CDC, set line coding before enabling traffic. The default is 115200 8N1. UART0 and UART1 accept 5–8 data bits, one or two stop bits, none/odd/even parity. PIO accepts 8N1 only. The accepted rate range is 1200–460800, subject to clock rounding and available throughput. `DIAG N` reports the realized hardware baud or the PIO request. Invalid coding disables the port. Restore valid coding and enable it again. DTR gates CDC traffic. It does not turn off idle TX. Use `UART N OFF` to release the pins. There is no flow control or special 1200-baud reboot.

## Errors and timing

| Code | Meaning or action |
|---|---|
| `LINE`, `COMMAND`, `ARG`, `RANGE` | Check encoding, exact spelling, arguments or retained log range. |
| `BUSY` | Debug ownership or pending I/O prevents the operation. Check `STATUS`. Only force release after excluding the old owner. |
| `NO_TARGET` | No successful SWD reset. Treat a missing board and a powered but inaccessible board as separate possibilities. |
| `LINE_CODING` | The selected UART cannot implement the requested format. |
| `RESCUE` | Requested operation is unavailable on the control-only build. |
| `INVARIANT`, `RESTARTING` | State check failed, or restart handoff in progress. Inspect diagnostics or rediscover. |

The control design target is 50 ms per round trip with a responsive USB reader. One firmware loop handles control before a single debug packet and limits work per UART. The PIO path checks an 18 ms deadline. BOOTSEL and REBOOT allow at least 30 ms after accepting a command and require the control TX completion before restart. A missing completion cancels the action after 500 ms. A host timeout never proves that an operation was cancelled. Rediscover before deciding how to recover. These budgets still require USB measurements on the Zero.

`CONNECT`, `QUEUE`, `HANDOFF`, `FINISH`, `POWER N` and `UNPLUG` in the workbench are simulator actions only. The debug transport is binary CMSIS-DAP v2 on interface 0.

## YD target UART

Use the selected **target** CDC port with DTR asserted after [enabling its UART](operations.md#yd-commands-over-uart). Each YD runs UART0 at 115200 8N1 with TX on GP0 and RX on GP1. Commands are lowercase and end with CR, LF or CRLF. Replies end with LF. There is no startup banner or echo.

| Request | Reply and effect |
|---|---|
| `?` (single byte) or `id` | `YD role=B id=2 uid=0123456789ABCDEF` for an example B. The 16 hex digits identify the flash independently of the jumpers. |
| `help` | `YD id \| reboot \| bootsel` |
| `reboot` or `restart` | `OK reboot`, then a hardware watchdog reset into the installed image. |
| `bootsel` | `OK bootsel`, then enter the RP2040 ROM USB loader. |

The [fixture](../src/target.cpp) waits for the UART transmitter to drain before either reset. Both actions affect only the receiving YD. The single-byte identity query clears partial text. A binary frame starts with 0xA5 and consumes 32 bytes including its CRC. Its payload is never interpreted as text, even when the CRC fails. Unknown command lines are ignored.
