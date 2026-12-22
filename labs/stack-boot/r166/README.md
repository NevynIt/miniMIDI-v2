# Crossing v1 on three RP boards · R166

Each UF2 contains the common player, a built-in synth, sequencer, two prepared sample readers and the 95,627-byte Crossing project. The board performs the music locally. USB serial supplies the controls, including first sound consent. No player service, network or library is required. The supplied images start stopped, muted and with the external host and storage pins disabled.

[Build record and limitations](build-record.md) · [Player and fixture pins](inputs/common/baseline/COMMON.md) · [Shared behaviour](inputs/common/baseline/one-minimidi.md)

**Offline releases for commissioning. Physical behavior is untested. Never use these images on Delta, a resident updater, a probe or the wired travel system.**

## Select one standalone target

Use only the UF2 matching the exact board under `artifacts/`. Verify the SHA256SUMS in its folder. All start at 0x10000000. Two RP2040 boards share a family identifier, so ROM acceptance alone cannot identify the right file.

| Folder | Build selector | Clock | Host D+ / D− | UART0 TX/RX | Flash requirements |
|---|---|---:|---|---|---|
| WeAct-RP2350B | r9_weact | 144 MHz | GP16/17 | GP32/33 | WeAct B QFN80, unpartitioned ARM secure, 16 MiB profile |
| RP2040-Zero | waveshare_rp2040_zero | 120 MHz | GP6/7 | GP0/1 | Waveshare standalone 2 MiB |
| YD-RP2040 | yd163 | 120 MHz | GP16/17 | GP0/1 | verify at least 2 MiB, generic 03h stage 2, divide by four, 2 MiB application ceiling |

The native USB connector runs the full-speed composite device and recovery. Each separate host pair requires an appropriate carrier and a protected power source. DIN requires a MIDI electrical interface. Optional SPI1 SD uses GP10/11/12/13 for clock, MOSI, MISO and select. There is no assumption of a fitted socket. Check pin ownership, 3.3 V levels, VBUS isolation, power budget and physical BOOTSEL access before future deployment. Host reserves PIO0 and DMA7. Keep unfitted or shared peripherals disabled.

For a separately authorized install, match port, UID and flash layout, enter ROM with BOOTSEL, transfer just the selected UF2 and verify the same UID with `id`. Preserve existing projects and partitions. USB serial accepts `bootsel`, `BOOTSEL` and `reboot`. A watchdog timeout after 3.5 s or failure to open the boot project returns to ROM. Keep a known-good standalone image for manual recovery. No automatic rollback. The WeAct release excludes the SDK helper targeting the final flash sector. Avoid intermediate SDK images.

## Play and inspect

Use newline-delimited USB CDC commands. Start with `id`, `ping` and `state`. The latter reports the applied slots, frame, voices, program pages, step, four-row window, take, cumulative peak, late service and I/O counts. `enable` opts into digital sound. For native USB output to a computer, open the 48 kHz stereo S16 stream first and then issue `enable`. Otherwise the reply is `local only`. Changing the USB alternate setting or reconnecting requires new output consent.

Try `note 1 60 101` then `note 1 60 0` for a local attack and release. `on 10` enables the kit. Use `keys` for ordinary multichannel input from native USB cable 0. `apc` restores the default second APC on native cables 0 and 1. `lights 0` and `lights 1` return 73 key-light bytes in hex. Panel feedback uses MIDI. No light strip is assumed.

| Intent | Commands |
|---|---|
| Slots | `on S`, `off S`, `patch S P SOLO`, `voices S MIN MAX`, `samples MASK` |
| Transport | `play`, `stop`, `seek 1` through `seek 32`, `record TRACK` during playback, `end` |
| Tape | `print N` records N ten-millisecond pages, then loops. `dub` starts a second take from the loop boundary. Use `stop` before `undo`, then `loop`. |
| Recovery | `mute` cuts PCM. `panic` releases, silences and pauses. `resume` clears Panic and restores a previously enabled native path unless muted or disconnected. Use `error clear` after inspecting an error. |

Slots are 1–16 and tracks 0–7. Program IDs 0–6 select Tines, Script, Brass, Cascade, Velvet, Kit or Hybrid. SOLO 1 enables single selection. Three program pages and six voices are shared. Sample mask bits 1 and 2 enable Wood and Dusk in slots 15 and 16. A fourth program can be refused. Decide which part to release and unload before retrying.

## Connect optional gear

Use `host` only with the carrier fitted. Inspect `port NODE OPTION`, both zero-based. Read the epoch, option count, interface and cable. Kinds 0–5 are MIDI in, MIDI out, audio in, audio out, storage and panel. Use `bind ROLE EPOCH OPTION` with the actual reported values and `where ROLE` for status. Use `forget ROLE` before changing a choice. Forgetting either first APC role retires the pair.

| Role | Assignment |
|---|---|
| 101 | Generic keyboard. Alternatively use `din` and `din off` at 31250 baud or native `keys`. Release the previous assignment first. |
| 102 and 103 | First APC keybed and panel on the same socket. In the APC fixture these are options 0 and 2. |
| 104 | P85 with the project profile |
| 105 and 106 | Native second APC |
| 201 | External output. Only 001f/0b21 R112 stereo layout, 48 kHz. Explicit `arm MS` after enable, 1–16000 ms. Reconnect stays disarmed. |
| 202 and 207 | USB MSC and optional `sd`. `read ROLE LBA` prefetches one 512-byte sector. Use outside playback. `sd off` releases SPI. |
| 204 | Independent host MIDI output. A return to a selected input socket is refused. |

`map CHANNEL MASK` routes role 101 to internal cables. `out CABLE MASK` selects channels on 204. Bit 0 is channel or cable 1. Index zero selects System. `thru 1 0` preserves the input channels without forwarding System. `thru 0 0` disables it. Physical choices use socket and interface identity and survive address churn in RAM. Reconfirm after moving equipment. Identical units swapped into a socket are indistinguishable. A cold boot requires rebinding. Musical maps are saved in the project.

## Save a copy and select a future boot project

Stop recording and transport, release notes, wait for tails and mute. Capture the binary CDC response to `save` without terminal newline conversion. Decode the capture with `python3 receive.py capture.bin New.mmp`. The decoder requires a new output file and validates framing, offsets and CRCs. The board writes no card or user flash. Its MSC volume contains a read-only guide. A save leaves the current boot choice unchanged.

Choose a compatible project explicitly for a separate offline build, for example `PROJECT=inputs/common/reference/Return.mmp bash build.sh yd163`. This produces an alternate image under `build/alternate/`. Use the 600,000-byte limit and the same project schema. No runtime bank swap. Original takes and samples stream from the immutable project. Internal RAM permits new loops with an undo parent of up to 700 ms on WeAct or 100 ms on either RP2040. A longer imported loop can play from flash up to the 100-page profile limit. A new overdub needs the writable quota.

## Reproduce offline

Use the staged directory on Linux. It contains the pinned inputs, licenses, test project, source and per-board evidence. From the lab checkout `prepare.sh` first copies verified R163 and R164 exports. It only adapts private build copies. The R164 runtime, input actions and common baseline remain unchanged.

```sh
export PICO_SDK_PATH=/opt/pico-sdk
bash verify.sh
```

Tested with SDK bddd20f928ce76142793bef434d4f75f4af6e433, local picotool, ARM GNU 12.2.1, GCC 12.2, CMake 3.25.1, Ninja, Bash, GNU tools, Python 3, Unicorn 2.1.4 and Node 22.24.0. Use the same toolchain for byte comparisons. No connected devices or network access are required. `bash build.sh r9_weact` builds one profile. Audited defaults are in `build/release/`. After verification and a clean commit, `bash stage.sh /fresh/destination` creates the release handoff.
