# Choose a branch

Generated from [the briefs](PLAN.md) by `rounds.py map`. Arrows are **required** handoffs.
The table shows direct links in both directions. Helpful results can be used in either order.
See [how to get live choices](README.md#choosing-a-branch) before starting a round.

```mermaid
flowchart LR
    R01["R01 · probe-hub"]
    R02["R02 · audio-buffers"]
    R03["R03 · sequencer"]
    R04["R04 · sequencer"]
    R05["R05 · dsp-vm"]
    R06["R06 · patchbay"]
    R07["R07 · lua-runtime"]
    R08["R08 · usb-descriptors"]
    R09["R09 · apc-emulator"]
    R10["R10 · virtual-rig"]
    R11["R11 · virtual-rig"]
    R12["R12 · dsp-vm"]
    R13["R13 · object-store"]
    R14["R14 · dsp-vm"]
    R15["R15 · audio-buffers"]
    R16["R16 · dsp-vm"]
    R17["R17 · dsp-vm"]
    R18["R18 · dsp-vm"]
    R19["R19 · usb-descriptors"]
    R20["R20 · probe-hub"]
    R21["R21 · virtual-rig"]
    R22["R22 · dsp-vm"]
    R23["R23 · stack-boot"]
    R24["R24 · sequencer"]
    R25["R25 · sequencer"]
    R26["R26 · probe-hub"]
    R27["R27 · dsp-vm"]
    R28["R28 · stack-boot"]
    R29["R29 · usb-descriptors"]
    R30["R30 · probe-hub"]
    R31["R31 · apc-emulator"]
    R33["R33 · dsp-vm"]
    R34["R34 · object-store"]
    R35["R35 · dsp-vm"]
    R36["R36 · dsp-vm"]
    R37["R37 · audio-buffers"]
    R38["R38 · probe-hub"]
    R67["R67 · audio-buffers"]
    R71["R71 · audio-buffers"]
    R72["R72 · audio-buffers"]
    R39["R39 · audio-buffers"]
    R81["R81 · audio-buffers"]
    R40["R40 · stack-boot"]
    R41["R41 · stack-boot"]
    R42["R42 · audio-buffers"]
    R69["R69 · lua-runtime"]
    R43["R43 · lua-runtime"]
    R73["R73 · stack-boot"]
    R44["R44 · stack-boot"]
    R45["R45 · usb-descriptors"]
    R46["R46 · mmedia"]
    R47["R47 · sequencer"]
    R48["R48 · virtual-rig"]
    R82["R82 · dsp-vm"]
    R83["R83 · sequencer"]
    R84["R84 · usb-descriptors"]
    R85["R85 · apc-emulator"]
    R86["R86 · lua-runtime"]
    R87["R87 · patchbay"]
    R88["R88 · usb-descriptors"]
    R89["R89 · virtual-rig"]
    R90["R90 · mmedia"]
    R91["R91 · object-store"]
    R92["R92 · sequencer"]
    R93["R93 · lua-runtime"]
    R94["R94 · apc-emulator"]
    R74["R74 · probe-hub"]
    R49["R49 · probe-hub"]
    R50["R50 · usb-descriptors"]
    R51["R51 · usb-descriptors"]
    R52["R52 · probe-hub"]
    R53["R53 · stack-boot"]
    R54["R54 · object-store"]
    R76["R76 · dsp-vm"]
    R55["R55 · dsp-vm"]
    R56["R56 · lua-runtime"]
    R79["R79 · usb-descriptors"]
    R57["R57 · usb-descriptors"]
    R58["R58 · usb-descriptors"]
    R59["R59 · usb-descriptors"]
    R75["R75 · patchbay"]
    R77["R77 · patchbay"]
    R60["R60 · patchbay"]
    R68["R68 · apc-emulator"]
    R78["R78 · apc-emulator"]
    R61["R61 · apc-emulator"]
    R70["R70 · dsp-vm"]
    R62["R62 · dsp-vm"]
    R63["R63 · usb-descriptors"]
    R64["R64 · dsp-vm"]
    R65["R65 · object-store"]
    R66["R66 · apc-emulator"]
    R80["R80 · usb-descriptors"]
    R32["R32 · usb-descriptors"]
    R03 --> R04
    R04 --> R05
    R04 --> R06
    R04 --> R07
    R05 --> R07
    R06 --> R07
    R07 --> R08
    R10 --> R11
    R12 --> R14
    R13 --> R14
    R13 --> R15
    R13 --> R17
    R16 --> R17
    R09 --> R20
    R02 --> R21
    R10 --> R21
    R02 --> R22
    R02 --> R23
    R24 --> R25
    R05 --> R27
    R02 --> R29
    R08 --> R29
    R18 --> R29
    R01 --> R30
    R09 --> R31
    R17 --> R35
    R35 --> R36
    R37 --> R38
    R38 --> R67
    R67 --> R71
    R71 --> R72
    R38 --> R39
    R67 --> R39
    R72 --> R39
    R39 --> R81
    R40 --> R41
    R40 --> R42
    R37 --> R42
    R07 --> R69
    R47 --> R69
    R40 --> R73
    R41 --> R73
    R43 --> R44
    R40 --> R44
    R41 --> R44
    R42 --> R44
    R73 --> R44
    R46 --> R47
    R37 --> R48
    R64 --> R82
    R47 --> R83
    R08 --> R84
    R43 --> R84
    R47 --> R84
    R66 --> R85
    R68 --> R85
    R07 --> R86
    R43 --> R86
    R06 --> R87
    R64 --> R87
    R79 --> R87
    R08 --> R88
    R43 --> R88
    R80 --> R88
    R10 --> R89
    R11 --> R89
    R46 --> R90
    R46 --> R91
    R65 --> R91
    R24 --> R92
    R47 --> R92
    R06 --> R93
    R07 --> R93
    R43 --> R93
    R68 --> R94
    R78 --> R94
    R50 --> R51
    R49 --> R52
    R50 --> R52
    R52 --> R53
    R41 --> R53
    R44 --> R53
    R52 --> R54
    R46 --> R54
    R12 --> R76
    R46 --> R76
    R64 --> R76
    R54 --> R55
    R46 --> R55
    R43 --> R56
    R54 --> R56
    R55 --> R56
    R53 --> R56
    R19 --> R79
    R34 --> R79
    R50 --> R57
    R52 --> R57
    R57 --> R58
    R53 --> R59
    R57 --> R59
    R06 --> R75
    R37 --> R75
    R48 --> R75
    R75 --> R77
    R53 --> R60
    R57 --> R60
    R37 --> R60
    R31 --> R68
    R66 --> R68
    R46 --> R78
    R47 --> R78
    R65 --> R78
    R68 --> R78
    R76 --> R78
    R60 --> R61
    R47 --> R61
    R55 --> R61
    R68 --> R61
    R22 --> R70
    R37 --> R70
    R38 --> R70
    R53 --> R62
    R44 --> R63
    R56 --> R63
    R58 --> R63
    R59 --> R63
    R60 --> R63
    R62 --> R63
    R61 --> R63
    R48 --> R63
    R16 --> R64
    R46 --> R65
    R31 --> R66
    R08 --> R80
    R11 --> R32
    R14 --> R32
    R15 --> R32
    R17 --> R32
    R19 --> R32
    R20 --> R32
    R21 --> R32
    R22 --> R32
    R23 --> R32
    R25 --> R32
    R26 --> R32
    R27 --> R32
    R28 --> R32
    R29 --> R32
    R30 --> R32
    R31 --> R32
    R33 --> R32
    R34 --> R32
    R35 --> R32
    R36 --> R32
    R39 --> R32
    R45 --> R32
    R51 --> R32
    R63 --> R32
    R64 --> R32
    R65 --> R32
    R66 --> R32
    R69 --> R32
    R70 --> R32
    R74 --> R32
    R75 --> R32
    R76 --> R32
    R77 --> R32
    R78 --> R32
    R79 --> R32
    R80 --> R32
    R81 --> R32
    R82 --> R32
    R83 --> R32
    R84 --> R32
    R85 --> R32
    R86 --> R32
    R87 --> R32
    R88 --> R32
    R89 --> R32
    R90 --> R32
    R91 --> R32
    R92 --> R32
    R93 --> R32
    R94 --> R32
```

| Round | Requires | Helpful | Required by | Also helps |
|---|---|---|---|---|
| R01 Hear each speaker through both microphones | — | R26 | R30 | R02 R19 R27 |
| R02 Play one phrase around three physical boards | — | R01 R26 | R21 R22 R23 R29 | R05 R06 R15 R16 R19 R33 R37 |
| R03 Make the jump itself playable | — | R26 | R04 | R24 |
| R04 Put program, route and automation cues on the score | R03 | R24 | R05 R06 R07 | R18 |
| R05 Let one curve play several controls | R04 | R02 R26 | R07 R27 | R06 R14 R15 R22 R24 |
| R06 Change the wiring on a beat | R04 | R02 R05 | R07 R87 R93 R75 | R23 R89 R92 |
| R07 Let the setup script finish | R04 R05 R06 | R12 | R08 R69 R86 R93 | — |
| R08 Give every Studio performance one lifecycle | R07 | R09 R18 | R29 R84 R88 R80 | R25 R34 R46 |
| R09 Embed an APC Key 25 anywhere | — | R19 | R20 R31 | R08 R10 R11 R21 |
| R10 Patch separate browser tabs together | — | R09 | R11 R21 R89 | R20 |
| R11 Extend the same ports beyond one browser | R10 | R09 R19 | R89 R32 | R29 |
| R12 Play a SoundFont and a Decent Sampler preset as instruments | — | R13 R16 | R14 R76 | R07 R17 R25 R27 R46 |
| R13 Find out how many simultaneous reads the card sustains | — | R26 | R14 R15 R17 | R12 R28 R34 |
| R14 Play a palette larger than RAM from SD | R12 R13 | R05 R15 R28 | R32 | R29 |
| R15 Turn SD into a tape machine | R13 | R02 R05 | R32 | R14 |
| R16 Price the VM, native kernels and memory placement | — | R02 R26 | R17 R64 | R12 R18 R22 R28 R35 R36 |
| R17 Load a native instrument from the card | R13 R16 | R12 R18 | R35 R32 | R36 |
| R18 Edit a running instrument or effect | — | R04 R16 | R29 | R08 R17 R28 |
| R19 Play the second Zero as an external synth | — | R02 R01 | R79 R32 | R09 R11 R20 R34 R45 R88 |
| R20 Compare virtual and physical APC feedback | R09 | R19 R10 | R32 | R21 R45 R85 R68 |
| R21 Rehearse the physical stack in WASM | R02 R10 | R09 R20 R23 | R32 | — |
| R22 Spread one instrument over several boards | R02 | R05 R16 R28 | R70 R32 | R33 |
| R23 Lose an effect and keep playing | R02 | R06 R28 | R32 | R21 R29 |
| R24 Keep the last eight bars | — | R03 R05 | R25 R92 | R04 R29 |
| R25 Render a take away from the rig | R24 | R12 R08 | R32 | — |
| R26 Inspect any signal along a route | — | — | R32 | R01 R02 R03 R05 R13 R16 |
| R27 Play one instrument with another | R05 | R01 R12 | R32 | — |
| R28 Show why a patch fits | — | R13 R16 R18 | R32 | R14 R22 R23 R35 R70 |
| R29 Play one complete concert without a browser | R02 R08 R18 | R11 R14 R23 R24 | R32 | R37 |
| R30 Recheck the four acoustic paths in a quiet room | R01 | — | R32 | — |
| R31 Switch APC surface pages while playing | R09 | — | R68 R66 R32 | — |
| R33 Compare a real USB-only RP2350 with the RP2040 | — | R22 R02 | R32 | R36 R50 R80 |
| R34 Serve Studio from external storage and measure the flash saved | — | R13 R19 R08 | R79 R32 | R90 |
| R35 Share native instrument pieces in a 64-page SRAM pool | R17 | R16 R28 | R36 R32 | — |
| R36 Time the shared instrument pool on a physical RP2350 | R35 | R16 R17 R33 | R32 | R50 |
| R37 Rehearse three TDM senders on separate wires | — | R02 R29 | R38 R42 R48 R75 R60 R70 | — |
| R38 Measure pin release during faults, resets and clock loss | R37 | — | R67 R39 R70 | — |
| R67 Acknowledge TDM ownership changes and stop on loss of sync | R38 | — | R71 R39 | — |
| R71 Prepare the rotating YD logic analyser offline | R67 | — | R72 | — |
| R72 Rotate the logic analyser across the three YDs | R71 | — | R39 | — |
| R39 Share one TDM data wire across three YDs after three high-impedance checks | R38 R67 R72 | — | R81 R32 | — |
| R81 Group PCM16 by writer and tighten the three TDM handoffs | R39 | — | R32 | — |
| R40 Update YD B over probe UART and prove rollback | — | — | R41 R42 R73 R44 | — |
| R41 Send the same update over I²C | R40 | — | R73 R44 R53 | — |
| R42 Transfer firmware over TDM using dedicated lanes | R40 R37 | — | R44 | — |
| R69 Rehearse the three Lua consoles and settings offline | R07 R47 | — | R32 | R43 R86 |
| R43 Test independent Lua shells over USB and both UARTs | — | R69 | R44 R84 R86 R88 R93 R56 | R80 |
| R73 Transfer the Studio-sized sampler to YD B over UART | R40 R41 | — | R44 | R80 |
| R44 Run all three updates from Lua and test recovery | R43 R40 R41 R42 R73 | — | R53 R63 | — |
| R45 Time real APC notes to Studio Zero’s digital audio return | — | R19 R20 | R32 | R84 R85 |
| R46 Build a portable song, sample, instrument and script pack | — | R12 R08 | R47 R90 R91 R54 R76 R55 R78 R65 | R83 |
| R47 Test clock, transport, both recording starts and Keep 8 | R46 | — | R69 R83 R84 R92 R78 R61 | R91 R68 |
| R48 Rehearse lost frames, stale routes and held notes in WASM | R37 | — | R75 R63 | — |
| R82 Measure Soft Keys and Duo on one YD | R64 | R76 | R32 | R83 R55 |
| R83 Compare NIGHT 8 timing on a YD with the R47 replay | R47 | R46 R82 | R32 | R84 R92 R63 |
| R84 Check live Studio settings and playback through a disconnect on A | R08 R43 R47 | R83 R45 | R32 | R88 R93 R63 |
| R85 Try Files and page changes on the real APC without an OLED | R66 R68 | R20 R45 R78 | R32 | R94 R61 |
| R86 Swap Lua surfaces while the music keeps playing | R07 R43 | R69 R68 | R32 | R93 R94 |
| R87 Play a stock board from a MIDI keyboard with no setup | R06 R64 R79 | R75 R77 | R32 | — |
| R88 Fit a selectable one-synth USB profile beside Studio | R08 R43 R80 | R19 R84 | R32 | — |
| R89 Change the patchbay view without changing the music | R10 R11 | R06 R75 | R32 | — |
| R90 Carry an instrument and its editors in one folder | R46 | R34 R68 R76 | R32 | R91 R94 |
| R91 Save a complete performance and restore just the song | R46 R65 | R47 R90 | R32 | — |
| R92 Recover a phrase from a routed MIDI Memory input | R24 R47 | R06 R83 | R32 | — |
| R93 Compare a routing snapshot with an ordered Lua macro | R06 R07 R43 | R86 R75 R84 | R32 | — |
| R94 Control one instrument from three independent surfaces | R68 R78 | R85 R86 R90 | R32 | — |
| R74 Build and rehearse the four-port probe offline | — | — | R32 | R49 |
| R49 Qualify four matching ports on a spare probe | — | R74 | R52 | — |
| R50 Test WeAct native USB, PIO host, jumper and recovery | — | R33 R36 | R51 R52 R57 | — |
| R51 Swap roles on a separate rig. Native host, PIO MIDI and serial | R50 | — | R32 | — |
| R52 Commission the breadboard rig, peripherals and four probe ports | R49 R50 | — | R53 R54 R57 | — |
| R53 Discover, silence and update a compute Zero without USB | R52 R41 R44 | — | R56 R59 R60 R62 | — |
| R54 Load and save SD performances, test boot choice and recovery | R52 R46 | R65 | R55 R56 | — |
| R76 Switch between the starter synth and sampled instruments offline | R12 R46 R64 | — | R78 R32 | R82 R90 R55 |
| R55 Play SoundFont and Decent Sampler alongside the starter synth | R54 R46 | R64 R76 R82 | R56 R61 | — |
| R56 Control the rig and run real SD scripts from Lua | R43 R54 R55 R53 | — | R63 | — |
| R79 Discover a changing USB rig and allocate streams offline | R19 R34 | — | R87 R32 | R57 |
| R57 Discover arbitrary USB devices and open streams on demand | R50 R52 | R79 | R58 R59 R60 | — |
| R58 Compare USB audio paths and run two audio devices together | R57 | — | R63 | — |
| R59 Bridge MIDI and audio between two computers | R53 R57 | — | R63 | — |
| R75 Rehearse USB and TDM route changes in the patchbay | R06 R37 R48 | — | R77 R32 | R87 R89 R93 R60 |
| R77 Keep note releases in order during route changes | R75 | — | R32 | R87 R60 |
| R60 Switch between USB and TDM without doubling notes | R53 R57 R37 | R75 R77 | R61 R63 | — |
| R68 Redesign APC page selection and controls across pages | R31 R66 | R20 R47 | R85 R94 R78 R61 | R86 R90 |
| R78 Play and recall a sampled set on the virtual APC | R46 R47 R65 R68 R76 | — | R94 R32 | R85 R61 |
| R61 Play, edit, name and recall a set from the APC and OLED | R60 R47 R55 R68 | R66 R78 R85 | R63 | — |
| R70 Model compute and codec capacity on the existing data lines | R22 R37 R38 | R28 | R32 | R62 |
| R62 Measure scaling from one to five compute Zeros | R53 | R70 | R63 | — |
| R63 Qualify one release across both chips and optional hardware | R44 R56 R58 R59 R60 R62 R61 R48 | R83 R84 | R32 | — |
| R64 Compare the two starter sine instruments offline | R16 | — | R82 R87 R76 R32 | R55 |
| R65 Rehearse Save As and boot selection on disposable files | R46 | — | R91 R78 R32 | R54 |
| R66 Try Files and the 40-pad keyboard in the emulator | R31 | — | R85 R68 R32 | R61 |
| R80 Give Jill a playable WeAct RP2350B Studio with USB serial and UART updates | R08 | R33 R43 R73 | R88 R32 | — |
| R32 Play the whole rig from the APC without a computer | R11 R14 R15 R17 R19 R20 R21 R22 R23 R25 R26 R27 R28 R29 R30 R31 R33 R34 R35 R36 R39 R45 R51 R63 R64 R65 R66 R69 R70 R74 R75 R76 R77 R78 R79 R80 R81 R82 R83 R84 R85 R86 R87 R88 R89 R90 R91 R92 R93 R94 | — | — | — |
