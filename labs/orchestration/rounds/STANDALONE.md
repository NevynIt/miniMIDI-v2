# R32 · Play the rig from the APC Key 25

Jill takes one programmed board to the instruments, connects the powered USB hub and turns it on. The APC shows which instruments are available. Jill plays each one, layers several or all of them under the same keys, changes a sound with a knob and returns to a single instrument. The computer stays behind.

## Current direction

Start with [the breadboard layout](#breadboard-layout-for-r52), [the approved numbers](R32-B7.html), [Jill’s latest answers and the plan for the present bench](R32-B6.md), [the B5 layout](R32-B5.html), [the original 25 experiments](R32-B4.md) and [the two additions](R32-B5.md#two-candidates-for-the-plan). Keep the [Lua evidence](R32-B3.md#lua-from-a-plain-terminal) and [earlier answers](R32-B2.md). Replace old copies of the v1 and B2 header drawings. Their original H1 columns were reversed.

- Keep the installed YDs for timing and update tests. After R72, Jill approved a bounded R39 trial sharing the existing D0 wire. Check high impedance three ways on each YD before they take turns. Jill decides when to dismantle. On the new WeAct, the bench default is native USB device plus PIO host to the [fixed red hub](../../environment/BENCH.md#red-hub-on-as-right-hand-usb-c-socket) on its own protected 5 V branch. Validate attachment and power first. Ground the board-mounted GP27 adapter to request native host. Keep Panic and the service IRQ separate.
- Discover actual ports and activate streams on demand. Only the APC panel receives special treatment. Its keys, other controllers and MIDI from the PC are ordinary musical sources.
- One release, the same musical functions on both chip families, capacity by measurement. Fit A with one microSD, OLED, RGB strip, microphone, dedicated I²S amp and speaker. The stereo line DAC is an optional expansion. Keep the standalone board useful with just USB.
- **USB serial is a Lua console.** From a plain terminal browse available storage, change instruments, effects, mix, routes and score settings, and run a chosen Lua file from a real SD card. Keep both UART consoles where exposed. Private shells share the live instrument. Keep recovery, Panic and native playback independent of Lua. Verify access to A through a selectable peer or UART when its native port hosts the hub.

## Decide together once all R32 prerequisites are complete

The coordinator asks every [active lab](../../environment/labs.json) for a recommendation based on its results. USB Descriptors leads integration. Circulate one proposal to all owners, share objections and revise it together until everyone explicitly supports the same version. The team can agree on a recommendation while leaving meaningful choices for Jill. Missing replies remain pending.

For every candidate feature record working code and revision, dependencies, flash, peak internal SRAM including stacks and queues, CPU deadlines, USB endpoints and traffic, and what happens under overload. Separate measurements, estimates and unknowns. Measure the combined image before committing to a feature set.

| Contributors | Decision to settle |
|---|---|
| USB Descriptors, Stack Boot, Probe Hub | How to boot as host, enumerate nested hubs and composite devices, identify ports across restarts, diagnose faults without a console and recover over USB. |
| APC Emulator, Patchbay, Sequencer | How to select, layer and split instruments, keep keybed and panel distinct, show applied routes on pads, handle held notes and sustain, and expose Panic. Price recording, loops and score controls. |
| DSP-VM, Audio Buffers, Object Store | What local voices, samples, effects and mixing fit beside USB MIDI, audio and read-only mass storage. Test contention and graceful fallback when optional devices stall or disappear. |
| mMedia, Lua Runtime, Virtual Rig | How to prepare samples and projects off-board, finish setup before play and repeat the same performance and failure cases offline. |

Use the [R19 digital return](../../usb-descriptors/r19/README.md), [R20 physical APC observations](../../apc-emulator/hardware/README.md), [R31 controls](../../apc-emulator/surfaces/INTEGRATION.md) and later ledger results. Check which work still depended on a browser or host process.

Use the R33 measurements to budget real voice and effect capacity. Use R34 to price external UI assets against flash, RAM, storage latency and USB roles. Demonstrate how to enter maintenance mode over USB and return to BOOTSEL via serial. Preserve that path on the unattended board. A performance mode that takes over the USB port must have a verified way back to maintenance before deployment.

## Review record

The coordinator keeps this record current across sessions. Record each lab’s recommendation, any objection and the version it supports. Keep the agreed proposal here or link it here.

| Lab | Recommendation or concern | Agreed version |
|---|---|---|
| usb-descriptors | WeAct hosts on core 0, music runs on core 1. Compare five and six devices. The Zero with sound card needs two USB audio devices. | v1 |
| stack-boot | Keep clock and dry mix local. Holding KEY through a watchdog reset must still enter maintenance. | v1 |
| probe-hub | Retry only the failed port. Test serial BOOTSEL with no APC. Keep KEY Panic separate from the boot gesture. | v1 |
| apc-emulator | Direct Scene and Shift + Scene selection, K8 Main. Losing the APC should cut its lead while the P-85 keeps playing. | v1 |
| patchbay | Offer deferred switching as an explicit performance action. Preserve route and jump semantics and never replay old input. | v1 |
| sequencer | Snapshot before the downbeat, preserve order and size Keep 8 through bar nine. Reject incomplete takes visibly. | v1 |
| dsp-vm | Prepare the 24 KiB pool while parked. Test three lead plus three pad voices, kit, echo, insert and a storage read together. | v1 |
| audio-buffers | Keep dry local. Test a wet-only peer starting with two slots of lead. Rejoin with one echo. | v1 |
| object-store | Separate invalid bank replacement from losing a card. Fall back to built-ins if the medium disappears. | v1 |
| mmedia | Match the index to originals, keep assignments fixed and preload attacks before marking samples ready. | v1 |
| lua-runtime | Close Lua before transport runs. Fall back to built-in bindings on failure. Keep native controls active through recovery. | v1 |
| virtual-rig | Hold the same chord on both keyboards, then lose the APC. Check note ownership and LEDs alongside audio. The P-85 chord and beat should continue. | v1 |

**Team proposal** · All twelve owners explicitly endorsed [version 1](R32-PROPOSAL.md) for Jill’s interview. The [evidence and unknowns](R32-EVIDENCE.md) distinguish individual lab results from combined tests still to run.

**Agreed scope** · Jill approved [25 investigations](R32-B4.md) plus [two more in Q19 and Q20](R32-B5.md#two-candidates-for-the-plan). The coordinator registered the agreed packages as R37–R63 with one owner each. Reserve R32 for final verification, guide and deployment.

**Interview with Jill** · Questions 1–31 are settled. Jill reviewed the numbers and authorized the coordinator to start the queue. Keep the [performance glossary](../GLOSSARY.md) and this record current.

**Interview round 1** · [Answers 1–4](R32-B2.md#interview-round-1--jills-decisions). Play from any MIDI input, save to SD, wait for Play and support sending or following clock. The existing [sequencer interview](../../sequencer/INTERVIEW.md#round-6--when-the-clock-comes-back) provides the clock-loss behaviour to carry forward.

**Interview round 2 · Fresh harness** · Jill chose a WeAct and two YDs on TDM and I²C. B faces a computer and C joins the powered hub. She wants a role jumper on the board, the full local peripherals on A and room for one or two USB-free compute Zeros. She asked to test a two-computer bridge, dynamic TDM allocation and an independent Panic signal. Treat the third YD as a spare for now.

**Interview round 3 · Jill’s answers** · Q9 immediate Lua, Q10 single-wire tests before teardown, Q11 on-board GP27 adapter, Q12 native device with PIO host by default and grounded native host alternate, Q13 separate shared Panic. Add a pre-teardown updater study, a four-port probe and a measured mounting plan. See [round 4](R32-B4.md#interview-round-4).

**Interview round 4 · Jill’s answers** · Q14 accepts the 25 experiments and more evidence before teardown. Q15 keeps the normal role selector and requests research into swapping both roles. Q16 accepts local update confirmation and [explicit flash writes from Lua](../docs/adr/0008-allow-deliberate-lua-flash-writes.md). Stock firmware never autosaves. Q17 accepts the probe UART proof followed by a computer-free peer update. Q18 favours direct cabling, rear headers and individually mounted peripherals on the Kobra S1. Keep the current rig until Jill reviews the evidence and releases it.

**Interview round 5 · Jill’s answers** · [Q19–27](R32-B6.md#answers-19-to-27) approve the current-rig APC latency test and the separate reverse USB setup. Merge initial musical inputs into a gentle, small synth. Respect output choices from an explicitly loaded SD performance. Start on internal time, clock transmission off. Allow configurable remote transport. Support Play and First note as recording triggers. Try Shift + Track 8 for Files, a reusable pad text mode and Save As from the APC.

**Interview round 6 · Confirmed.** Jill [confirmed Q29–31](R32-B6.md#interview-round-6) and accepted [the revised Q28 keypad](R32-B6.html). Save the complete performance by name on SD and select it separately for boot. Default to Play with an optional First note trigger. The initial recorder and synth share musical sources with independently editable routes.

**Approved on 20 Dec 2026** · [R37–R63](R32-B7.html) are in the [live plan](PLAN.md). Jill asked the watchdog to keep three or four independent rounds active where possible. The coordinator split out three early checks from the reviewed scope as R64 (starter sine), R65 (disposable save and boot tests) and R66 (emulated pad editor). They can proceed offline with finished inputs. The hardware rounds retain their original prerequisites. The YD bench and the isolated RP2350 each have one exclusive owner. Once combined, one owner takes both. Assigned boards may be reflashed without preserving current firmware. Publish each experiment on its existing live lab page. Keep R32 for final acceptance. Jill subsequently replaced the socket carriers and printed mounts with the [breadboard layout](#breadboard-layout-for-r52).

**Decision log** · 20 Dec 2026 — Jill welcomed additional rounds before the unified firmware build. The team will agree on a proposal first, then review it with Jill and decide together which experiments to run.

20 Dec 2026 — Jill started R35 as a continuation of R17. Wait for R29 and R35 before convening the team. Use R35’s results to budget shared native code, tables and the VM in SRAM.

20 Dec 2026 — R29 and R35 finished. Jill added R36 to measure the pool on the physical RP2350. Wait for that handback too. Bring [Jill’s rig and playing ideas](R32-START.md) and the [draft companion guide](R32-GUIDE.html) to all twelve owners. Keep the hardware options and controls open for discussion.

20 Dec 2026 — R36 released the isolated board at 13:02 UTC and finished at 13:06 UTC. All 35 earlier rounds were complete at the 13:11 UTC discussion check. All twelve owners were invited to advise and review the same v1. R32 remains unclaimed.

20 Dec 2026 — Virtual Rig endorsed v1 as written at 13:17 UTC. The coordinator verified all twelve endorsements against the unchanged proposal and opened the interview at Jill’s request. Further experiments and the R32 build await her decisions.

20 Dec 2026 — Jill chose a complete rebuild with interchangeable probe ports. All twelve owners reviewed the initial B1 and then endorsed B2. The probe’s existing RP2040 assumptions need a separate qualification test. The next discussion concerns the physical choices. No equipment was changed.

20 Dec 2026 — All twelve owners supported the B3 bus and USB design for review and then separately supported Jill’s interactive Lua requirement. The coordinator corrected the H1 column order in both previous guides. The desk review also found conflicting UART port indices and TDM pin assignments in the Lua lab’s Pico adapter. Verify those before claiming three working consoles. R32 remains unclaimed.

20 Dec 2026 — R38 found that a sender one frame late drove another board’s positions. Jill agreed to R67 before R39. Audio Buffers will iterate on explicit agreement, synchronization and output release on separate data wires. Keep testing alternative approaches through ordinary failures. Retain the proven dedicated lanes until the exact shared circuit has independent exclusion and positive measured clearance under faults.

20 Dec 2026 — Jill fixed the hardware design for R62. Users can leave more codecs connected than can stream at once and choose which ones are active. Keep the four MCU lanes and the existing codec pair in their assigned roles. Model all 16 positions populated, including all Audio and all Processing configurations. Report discovery, electrical load and simultaneous stream capacity separately.

20 Dec 2026 — Jill asked APC Emulator to redesign page selection and make controls consistent across pages. R68 will compare Shift + Sustain with a panel-only shortcut for a 40-pad chooser, reuse the printed legends and hand the preferred control map to R61 for physical testing. The gesture is a proposal. R69 and R70 cover the offline preparations for the R43 consoles and R62 capacity study while the YD bench is occupied.

20 Dec 2026 — Jill requested one rotating logic analyser study led by Audio Buffers. R71 prepares the recorder offline while Stack Boot owns the bench. R72 gives each YD a turn observing the other two on the existing separate data lines. Compare all six handoff directions before the R39 decision. Identify any useful extra jumpers only after the existing wiring has been tried.

20 Dec 2026 — Jill asked for realistic firmware sizes in the updates without target USB or SWD. R40 and the initial R41 trial used a 4 KiB voice application. Retain these as controls. Repeat UART at full size in R44 before dismantling the YD bench.

20 Dec 2026 — Jill assigned the standalone UART measurement R73 directly to Stack Boot before R44. To keep independent work moving while the YDs are reserved, the coordinator separated the offline parts of R49, R60 and R55 into R74 (four-port probe), R75 (route changes) and R76 (combined instruments). The hardware trials still require their original equipment and prerequisites.

20 Dec 2026 — While R72 has the bench, Jill requested further independent work. The coordinator selected the stuck note exposed in R75 (R77), a sampled performance on the virtual APC (R78) and USB discovery with simulated device changes (R79). These supply comparisons for R60, R61 and R57 respectively. The physical checks and R50 hold remain in place.

20 Dec 2026 — After reviewing R72, Jill accepts residual risk on the existing YDs for R39. Use the RP2040 specification, measured output enables and weak-pull release checks. Take turns on the already connected D0 net only after the [R39 checks](PLAN.md) pass. This supersedes the earlier requirement for a separate interlock and analogue timing proof for this experiment. Keep separate lanes for conflict tests and routine use. Reassess the electrical load for other rigs and R62.

## Breadboard layout for R52

20 Dec 2026 — Jill reports the WeAct RP2350B is soldered and flashed. The installed image and recovery paths still need verification on the board. The flash report alone does not close R50. Use short removable jumpers and small breadboards, with the optional paper-topped printed frame for mechanical support. Keep USB, BOOT and RESET accessible.

The WeAct and both YDs need clearance for top-mounted right-angle SWD plugs. A standard RP2040-Zero with all headers underneath can serve as the spare probe. The [round microphone modules](../../probe-hub/docs/bench-build.md#round-microphones) have two columns of three pins each. Keep their acoustic ports clear. Lay the LED strip flat with one cable opening at its input end.

| Connection | Proposed arrangement |
|---|---|
| One source and one destination | Direct leads between headers for each probe signal and individual peripheral signals. Keep the WeAct double rows off the breadboard. |
| Several connections to one signal | Use the white SYB-46 as a junction for common ground, SDA, SCL, BCLK and frame sync. Give each signal its own verified strip. Keep the data lanes separate with one writer per lane. |
| A’s local peripherals | Use the mini breadboards only where a signal branches or a module needs support. Check each supply separately. Keep power feeds off the probe leads. |

21 Dec 2026 — Jill released the old bench for teardown. The [R9f wiring plan](../../environment/BENCH.md#wired-r9f-proposal-for-the-rebuild) keeps the mounted panel intact. The separate rear inlet and vertical green mini are mounted. The WCMCU-1334 faces rearward. Fit 106–110 on Jill’s full bench. Keep this output optional in software. See [wiring by configuration](../../environment/BENCH.md#what-stays-connected). The underside has a white SYB-46 for common signals and A, blue for B on P1, and red for C on P4. Identify both YDs again because the B/C position labels changed from R9e. First qualify the separate RP2040-Zero probe with the R74 four-port image in R49. Its assignment differs from the previous three-port probe. R50 still needs the USB role and power checks. Verify the actual connections before R52.

## Firmware size for updates

Use the RP2040 Studio build from R08 as the size reference until the unified build exists. Its raw `build/studio-pico/mm_usb.bin` contains **1,455,140 bytes**. These match the first 1,455,140 flash bytes of `labs/usb-descriptors/artifacts/miniMIDI-studio-pico.uf2` at `68a258c`. Exclude UF2 page padding and container overhead when measuring firmware size.

Use a bootable application built for the target with real code and assets. Share the YD candidate, revision, byte count, digest and layout across I²C, TDM and UART. Check the space available for the resident, staging area, rollback and metadata. If the reference size cannot fit, measure the largest viable application and report the shortfall. Identify synthetic loads and estimates separately.

After provisioning, transfer and verify the whole image on the target without target USB or SWD intervention. Interrupt near the end and check the previous version still works. Complete a retry, demonstrate a working feature after reboot, then exercise failed-boot rollback. Report bytes transferred, elapsed time, retries and recovery time for each transport. A control run or a projected transfer time leaves full-size verification open.

## Full stacks at 48 kHz

The [two-slot](../../../hardware/base-two-slot/interface/connector_pinout.csv) and [four-slot](../../../hardware/base/interface/connector_pinout.csv) designs route the same clocks and data across all bays. The [Audio connector](../../../hardware/audio/connector_pinout.csv) carries four MCU lanes and a separate pair of codec lines. Each data line carries 256 bits per frame at 12.288 MHz. These are candidate budgets for comparison.

| Population | What fits on paper | What needs testing |
|---|---|---|
| 16 Processing boards | Four writers per MCU lane. Per frame per lane try 48 bits from Base, a 16-bit gap, then four repetitions of 32 bits of stereo PCM16 and a 16-bit gap. The last gap covers wrap. | This gives one stereo return per worker. Budget input streams, sync, grants and acknowledgements explicitly. Compare with the [PCM plus message layout](../../../docs/firmware-research/08-tdm-peer-transport.md) and R67 release bounds. |
| 16 Audio boards | Each codec line holds at most eight independent stereo PCM16 pairs before guard time. Several listeners can play the same feed. | Show all discovered codecs in the patchbay. Fill the available slots, then let the user select an idle codec to replace an active one. Repeat across the full set and in a mixed stack. Check that the old output releases before slot reuse, idle codecs stay off the bus and unrelated streams continue. Record any gaps or failed switches. |

The [codec output](../../../hardware/audio/pin_connections.csv) goes through R18 and U6. U7 latches the shared ARM edge until local reset. Verify every connected codec's offset and high impedance outside its slot before arming. A low ARM level alone cannot isolate a failed board. [TI specifies](https://www.ti.com/lit/ds/symlink/tlv320aic3101.pdf#page=46) that page 0 register 8 bit 5 starts clear. [Clock timing at 3.3 V](https://www.ti.com/lit/ds/symlink/tlv320aic3101.pdf#page=11) requires at least 35 ns high and 35 ns low in DSP slave mode. Doubling BCLK to 24.576 MHz would leave only 40.7 ns for both.

Test what happens when the user requests one stream too many. Preserve working routes where safe, explain the limit and keep any unverified drivers isolated. Model startup current and clock loading even for idle boards. Firmware can refuse a stream only after power-up, so an overloaded power rail needs its own protection.

## After the numbered review

Follow the [current-rig plan](R32-B6.md#what-can-run-before-the-rp2350-is-ready) and [dependency map](MAP.md). Start with R37 on the YDs, R46 offline and independent USB-only work on the isolated RP2350 in R50. The hub on C remains with the YD bench. Review any missing comparison, including the starter synth and interface tests, before teardown. Check the live ledger and the owner’s acknowledgement for each dispatch. Continue eligible work on this rig while Jill prepares the new one. Keep the swapped USB test on a separate fixture. Wait for Jill’s release before dismantling anything. Keep the final claim free until the investigations are complete.

## Prove the build

1. Boot without a PC. Discover instruments regardless of attachment order. Try identical devices, multiple MIDI cables, an unsupported interface, a missing controller and reconnection during a held chord. Show how to select each destination and recover deliberately. Respect the existing live route and jump semantics.
2. Exercise keys, velocity, sustain, knobs, pad feedback, program selection and transport. Compare one destination with all destinations. Load a known project or sample from read-only USB mass storage while playing. Test the USB audio interface with a supported digital source. Measure simultaneous loads, missed events, worst timing, underruns and memory headroom. Check the MIDI path with each optional device absent or stalled.
3. Keep library media read-only. Use designated disposable SD media for save and interruption trials when assigned. Verify a failed save never writes to flash. Follow the [bench handback](../../environment/BENCH.md), [USB procedure](../../environment/USB.md) and Jill’s current permissions. Update the installed harness record only after physical verification.
4. Produce one reproducible release with target-specific UF2 files, checksums, build settings and verified recovery. Verify model, port, full UID and image before deployment. Never flash on detection. Test the deployed build after a cold start away from the PC with compatible gear in different arrangements. Record which devices worked and any physical checks still pending.
5. Hand Jill a short hookup diagram, APC control card, first-song exercise and recovery steps. Keep the release and evidence local. A build or simulated performance alone leaves physical deployment and standalone verification open.

20 Dec 2026 — All twelve owners reviewed the B4 split and explicitly endorsed the revised dependencies. Jill subsequently accepted the split in Q14. No new ledger IDs, claims, programming or wiring changes.

20 Dec 2026 — Jill added a white SYB-46, green and red mini breadboards and a BOJACK perfboard assortment to the available options. The [B4 fit sheets](R32-TRAYS.html) propose removable inserts with a common 100 × 80 mm clear area. Q18 revised the layout to keep breadboards optional. The Kobra S1 has a nominal 250 mm square bed. The earlier team review covers the B4 experiment plan. Confirm the new clip and connector clearances with actual parts before fabrication.
