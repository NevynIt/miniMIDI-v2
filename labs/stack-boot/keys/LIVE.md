# Crossing Live 1.5 · Waveshare RP2350-USB-C 34641

Flash **WS34641-Live.uf2** through native BOOTSEL. Preserve your existing CROSS15.BIN. It contains saves. The supplied factory file is only for a new stick, at its FAT root. Keep backups. With power off, connect the red hub to the GP12/13 PIO port with the APC Key 25 mk2, one class MIDI controller, stick and USB stereo card as available. Native USB goes to the computer or phone. Keep a single qualified supply on the shared rail. The fixed pull-up means root hotplug is unreliable.

## First sound

Set the computer project to 48 kHz stereo. Choose Crossing Live 1.5 for MIDI and as the recording input. Play a note on MIDI channel 1, then try 36, 38 and 42 on channel 10. Recording receives the internal stereo mix. No microphone or external card is required. With a compatible hub card connected, listen directly at the card with computer input monitoring off to avoid hearing the sound twice. Start at low volume.

The computer playback endpoint mixes into the card at half amplitude. This signal is excluded from USB capture. With no card, computer playback has no physical destination. The onboard player still works over USB capture. The card profile is full-speed 48 kHz stereo signed PCM16 with no feedback, tested in software using 001f:0b21 descriptors.

## Controls

Use a CDC terminal, LF line ending. Native MIDI cable 0 defaults to 16-channel keys, alongside the hub keyboard. Cable 1 is the panel path. Send apc to switch the native pair to virtual APC B and keys to switch back. Release notes before changing modes. Physical APC A keeps working. Use mirror on to send the hub keyboard to the computer as MIDI, mirror off to stop it. Disable DAW MIDI echo when mirroring.

| Try | Action |
|---|---|
| scan | Check devices, MIDI counters, card binding, attempted packets and underruns |
| audio | Check computer streams, capture short writes, mix clipping, render cost and late blocks |
| audio clear | Reset audio timing and peak counters. Compare scan before and after to see new card underruns |
| state | See active slots, voices, transport and tape |
| patch 1 0 0 | Load FM Tines on channel 1. Program numbers 0–6 select Tines, Script, Brass, Cascade, Velvet, Kit or Hybrid |
| pocket 2 1 | Load Pocket sound 1 on slot 2. Choices 1–8 with media |
| gm 3 41 | Load GM violin on slot 3. Use 1–128 for melodic voices and 129–136 for kits with media |
| note 1 60 50 | Start C4. Send note 1 60 0 to release |
| lua return note(10,36,80) | Trigger a kick on an active or automatically selected kit. Release with lua return note(10,36,0) |
| play / stop | Start or stop the score |
| record 0 / end | Record to track zero and finish |
| print 30 / loop / dub / undo | Capture 300 ms of tape, loop, overdub and undo. Finish or stop between operations |
| mute / enable | Gate or enable subsequent audio blocks |
| panic / resume | Stop active voices and transport, then re-arm |
| bootsel | Return to ROM recovery |

Press APC Record to pause or resume. While paused, Play checkpoints to the stick. Wait for five flashes. APC MIDI notes 48–52 choose factory songs, 53 reopens the latest save. Changing projects discards unsaved work. The next boot loads the latest valid checkpoint stopped. Cyan indicates computer USB configuration. Blue acknowledges note input. Two red pulses indicate missing controllers, three missing card, four fault and five paused. Computer capture can work without a card.

## Audio checks and limits

Run audio clear, play the flash Tines first, then compare scan and audio before and after a chord. Rising underruns indicate card starvation. Rising short means the native capture FIFO did not accept a full block. maxUs and slow include interruptions. Compare the direct computer recording with card playback to isolate the affected path. Separate USB clocks can drift. There is no adaptive sample rate converter. Slow FAT reads for GM, multi-layer voices, tape writes and serial commands can exceed the real-time budget. Try flash sounds on 1, 2, 3, 4, 5 and 6 before external GM. The 12-voice admission limit is not a timing guarantee.

Build with bash live.sh in labs/stack-boot/keys and the pinned R177, R178, R179 and Lua inputs described in README.md. The build reuses R166 native audio with R178 compact music, R179 final storage, R112 PIO card transport and the existing Lua controls. The native configuration contains seven interfaces including UAC2 playback and capture, CDC and MIDI. The stick stays under firmware control. No mass storage export. Flash 2002516 bytes, 464560 bytes static SRAM, 32768 reserved stack and 35152 bytes of heap margin. No assumed PSRAM.

See live-results.txt. Software tests include simulated endpoints, the actual compact player, the generated UF2 audit and linked music code under Unicorn. Instruction counts exclude USB and are not cycle counts. Prior to specialising the exact return effect, the same harness measured 41792, 53458, 67684 and 89488 instructions at 0, 1, 3 and 6 voices. The isolated packet test uses four prefill frames and a deliberately missed frame. The actual firmware waits eight frames and targets seven queued packets. Physical audio quality, driver compatibility and sustained performance remain unverified.

## RP2350 APC panel build

Run bash live.sh. The 34641 uses native device USB and PIO host. The APC Key 25 mk2 starts on Pages. Press and release Shift to toggle the page menu. On the initial volume bank K3 addresses slot 1 and K8 controls master. The physical board LED briefly changes on panel input. The apc and keys commands select computer MIDI behavior only.

Exit Lua before issuing CDC commands. Run panel, lamps, then turn K8 down and repeat panel. The lamp test requests solid green on the bottom corners over cable 1 for two seconds before resuming the page. Home opens Pages and repaint schedules all lamps again. Use lowercase commands. The queued field counts accepted UI writes. usbBytes counts TinyUSB TX callback bytes on the APC interface including bridged data. Neither proves visible lights. raw1 counts packets on the physical panel cable after binding and rx counts events reaching the panel handler. Use patch 1 to inspect slot 1, or patch for the library selection. Inside Lua use print(panel()) and print(patch(1)).

Offline card-first replay with no stick reported 14 lit lamps, 55 queued and K8 reduced master 83 to 80. ARM instruction estimates for three and six Tines voices were 37390 and 53290 per millisecond excluding USB. The rack loop, FM table and synth dispatcher run from SRAM. Pocket uses fixed point sample positioning. Verify actual panel, underruns and audio timing on the board.

APC2 keeps both cables on the mounted 09e8:004e keybed interface. The player panel ticket follows the same attach and detach. A separate inventory Panel entry is no longer required. The field trace showed Shift on cable 1 with no panel ticket. The precise descriptor was unavailable. The regression removes all but the keybed entry and checks Shift, master, lamp packets and reattachment. Physical confirmation pending.
