# R85 · Open Files without lifting the pedal

[Try the Files comparison](https://ai.dweomyr.it/minimidi/apc-emulator/r85.html) · [Measurements](../web/r85/summary.json) · [Replay for R61](../web/r85/replay.json) · [Silent handback](results/run.txt)

The web comparison now offers **Enable sound** for a local preview of accepted notes, sustain and drum hits. File commands stay silent. The original controller measurements below were made with audio off.

**Keep Shift + Select for the page chooser.** Hold Shift, tap Select above Stop, release the buttons in either order, then tap the top right pad for Files. This preserves Sustain and the printed Device shortcut. Test reach and discoverability with a person in R61.

| Starting with B4 and Sustain held | Result across ten pages and two release orders |
| --- | --- |
| A · Shift + Sustain | All 20 attempts left the pedal musical. The player has to lift it before using the chord. The second press selects pages. |
| B · Shift + Select | All 20 kept one continuous pedal hold. Panel-only. One extra pad selects Files. |
| F · Shift + Track 8 | All 20 kept the pedal. One chord goes straight to Files. It takes the Device control on the printed panel. |

The chooser stays put when you select the current page. The direct shortcut toggles back when starting in Files. A and B reserve Shift + Track 8 for Device. F uses the [R66 shortcut](../r66/README.md) instead. These mutually exclusive profiles are the subject of the comparison. The older pages and the separate design drafts keep their bindings.

## Walkthrough

1. Select **Patterns**. Leave **B** active. Choose **Hold B4 + Sustain**, **Try shortcut** and the top right pad. Watch both green indicators. Keybed B4 and panel Track 8 both send note 71, on cables 0 and 1 respectively.
2. Select **Type JAZZ 90**. It plays J A Z Z Space 9 1, DEL, 0. Alternatively tap the top left pad for Save As and use the [B6 keypad](../r66/README.md). K1 moves the cursor and K8 changes the Main value stored with the name.
3. Press **OK** in the bottom right corner, release it and tap **Track 1**. Try the same name again. **Track 2** now offers replacement. ESC takes you back to the draft, a second ESC discards it and a third returns to Patterns. Release the held pair.
4. Switch to **A**, hold B4 and Sustain, wait, then try the shortcut. Repeat with **F**. Switching profiles, changing start page and Reset each discard the scratch directory. Turn off the pad guide and computer name preview to see what the LEDs alone can tell you.

## What ran where

**Physical.** A fresh UID response, advancing heartbeat, original firmware readback and USB inventory verified separately powered C on the reduced bench. C's native host found two hubs, one audio adapter and an APC. Studio Zero was already absent and remained absent. The installed workbench acknowledged moving a red light from 7 to 39 and clearing it. The temporary, silent SRAM program on this RP2040 identified the mk2 at `09e8:004e`, verified its 145-byte configuration and opened OUT 01 and IN 81. Outputs on cable 1 used palette Note On, including zero for off as in [R20](../hardware/README.md). The input monitor counted **zero live MIDI events**. No player was asked to perform overnight.

**Replayed.** The host submitted 2,987 synthetic port-tagged messages, 163 timer ticks and 112 resets by UART. Synthetic timestamps decide the [R68](../r68/picker.hpp) 40 ms rule. The same C++ code on C, native Linux and browser WASM owned the picker, R66 editor, [12-entry RAM directory](../r66/ram.hpp), held edges, action counters and LED changes. The ten initial musical layouts use the [stock R68 idle frames](banks.cjs). The navigation comparison counts requests at the page boundary. It runs no sequencer, audio, object store or live instruments. Thirty extra picker destinations only echo position. No physical input latency, audio continuity, live hand reach, display text or SD persistence was measured.

**Evidence.** Two complete board runs agreed with native on every state report and LED byte. Each returned 39,906 completed USB MIDI updates for 3,262 commands, excluding calibration and clearing. No gaps in completed transfers, missed final releases, leaked hits or unintended launches. Two deliberate launches in the final positive control checked the counter. The scripted checks include both release orders from all ten pages, both press orders in the 40-position sweeps, all 40 keypad keys, duplicate spelling, overlapping OK and confirm, changing page mid-confirmation, Panic, ESC, 39/40 ms and the stored spelling `Echo 5` when entering `ECHO 5`. The scratch directory and its revisions exist only in RAM. Full set recall is a separate [R78 rehearsal](../r78/README.md).

**Timing.** On the final pass, 1,256 injected MIDI events changed LEDs. C took 8.646 ms median, 11.090 ms at the 95th percentile and 11.169 ms worst from command dispatch to the last USB completion. The maximum including 55-lamp resets was 13.318 ms. UART delivery, return text and optical delay are outside that measurement. The test serializes requests, so 8 ms simulated spacing does not demonstrate 8 ms throughput. A full redraw could block several audio deadlines. Keep a pending LED frame and service bounded groups outside the audio and release paths in the integrated firmware.

**Camera.** The [read-only procedure](../../environment/WEBCAM.md) used a dark baseline, isolated lamps, held page changes and a final clear. The first run had 16 repeated frame timestamps. Its visual pairs are excluded. The repeat required the second replacement to advance by at least 250 ms and both stamps to follow the USB acknowledgement by over two seconds. Each [observation](results/optical.jsonl) records only time, age and light measurements. No image was saved. The isolated test counts at least 100 changed pixels per spot, a peak signal of at least 80 and agreement within five pixels in both frames. Pad estimates use red change less 30% of the green and blue changes, track lamps use the strongest channel. Position estimates near the border can lie off centre. For layouts we checked sustained changes and specific track regions. This cannot identify sub-frame gaps, every color or every lamp in a composite frame.

The final 61 states yielded 122 distinct frames, at most 40 ms old when opened. **37/40 positions** appeared in both samples. Notes 16, 25 and 34 were clipped but distinguishable. Notes 24, 32 and 33 were inconclusive with this framing. The two confirmation lamps were decisive. In the two Save frames the change in Track 1's region was 202 against 11–13 on Track 2. At collision it was 20–22 against 178. The measurements are peak channel changes in each 13 × 13 region's mean relative to the dark baseline. Both final clear frames were within seven counts of baseline in the brightest 8 × 8 block. **The LEDs identify the confirmation action. Only the optional host text showed the actual name.**

**Recovery.** C used probe E6625887D3712437 slot 3 only. The first pilot got no UART reply and one new UART error. The second stopped when the original bridge lacked its own stack guard. We adopted R82's SRAM stack handover and enabled the SDK guard. The original cause of the missed reply remains uncertain. The guarded pilot matched 121 commands and 931 messages. Both full passes used the same guarded image. Each run ended with a watchdog return and checks of the installed image. No flash programming, card access, speaker, microphone, USB audio stream or unprobed board was needed. C used its existing probe, a 6 s watchdog, 15 s command timeout and explicit UART return.

At 01:19:46 UTC on 21 December 2026 the [final log](results/run.txt) shows all 49,152 bytes of C's original `web-C-01604f693d9d` matched, its heartbeat advanced, GP2–22 and PIO0/1 were idle, SWD was deselected and all UART bridges were off. Probe output enables and pulls were zero. The exclusive lock was released. The original C inventory was unchanged. Do not rely on Studio Zero for a follow-up until independently rediscovered.

## Rebuild and compare offline

Start in `labs/apc-emulator`. Use the R66/R68 tools, Linux g++, GNU Arm Embedded, CMake, Ninja, Node with Playwright Chromium, Emscripten and Python 3.11. The board comparison uses the [R20 SDK and TinyUSB pins](../hardware/README.md) and Probe Hub's native-host fixes. Set `TINYUSB_REPO` to a local clone containing commit `dae3f9a366bfcddbf9dcf1b48d7500286a849539`. The script exports that revision privately.

```sh
bash r85/build.sh
# If no lab server is running, start make serve in a separate terminal.
APC_LIVE_URL="http://$(hostname -I | awk '{print $1}'):8103/" make check-r85
make check-files check-map files-arm map-arm
```

The same silent comparison source links for both stock profiles using only internal memory. The RP2040 binary uses 54,140 text, 1,476 data and 19,752 BSS bytes. RP2350 Arm uses 51,276, 1,440 and 19,280 bytes respectively. These are SRAM link totals for this fixture, excluding reserved stacks and heap headroom. The Pico 2 build is link-only. Neither binary needs PSRAM. Both are C-specific test images with a slot identity and injected UID. They are unsuitable as standalone USB firmware. [The local runner](hil.py) is limited to supervised R85, checks the active ledger and verified target, and has no web endpoint.

The synthetic replay lists each path, initial page, optional 40-position mode and inputs. Each timed input uses milliseconds since reset, port, status, data 1 and data 2 in decimal. A one-element input advances the simulated timer. Checks follow the numbered input. Rebuilds compare every response against the archived gzip JSON lines in command order. Each line contains host acknowledgement time in UTC milliseconds, board microseconds and the [state report and LED bytes](protocol.hpp). The [analyzer](analyze.py) checks the board, camera, handback and public data without opening a device.

**R61 handoff.** Keep the two cable identities separate and retain press ownership through confirmation. Try the `name` and `cancel` cases on the commissioned rig. Verify physical Shift reach, the full keypad, B4 release and a held pedal with a player. Check actual and draft spelling, ESC, replacement and the incrementally updated OLED while servicing MIDI. Measure display work and release gaps on that rig. A lamp alone cannot establish what will be overwritten.
