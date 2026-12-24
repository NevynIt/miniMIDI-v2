# Crossing Live · USB MIDI bridge and Lua

Flash WS34641-Live-Bridge.uf2 on Waveshare 34641. Keep the existing drive and wiring. Native USB goes to the computer, PIO GP12/13 to the cold-attached hub. Preserve a single qualified power source. This build supersedes the earlier Live firmware for these controls.

The bridge starts in both directions. Turn off DAW MIDI echo to avoid a loop. The local synth stays playable. Computer cable 0 sends to the first ordinary MIDI output, otherwise APC keys. Cable 1 goes to the APC panel when present, otherwise the next discovered MIDI output. With additional input cables, events can merge onto the computer's two cables. Only USB devices advertising an output can receive MIDI. An MPK controller does not become an external sound module.

Release keys and sustain before disconnecting or changing routes. Send bridge for counters and outputMask. Bit 0 and bit 1 correspond to computer cables 0 and 1. Use bridge off or bridge on for both directions. mirror off or mirror on changes only hub-to-computer forwarding. Local player Panic does not send an external panic.

Open Studio.html in desktop Chrome or Edge. Under Ports expand Crossing board. Choose board connects the Live remote. Disconnect it before opening Serial terminal. The serial chooser has no USB ID filters. Unrecognized devices can be used as text terminals, subject to browser permissions and operating system support. Only compatible firmware understands Crossing commands. Classic.html keeps the legacy Studio protocol for its original device.

The terminal uses 115200 baud and LF. Send these as separate lines.

    bridge
    lua
    key=60
    print(key)
    note(1,key,55)
    note(1,key,0)
    =scan()
    exit

Lua 5.4 supports one chunk per line, persistent globals, print, note, state, scan and = expressions. The shell has a 16 KiB allocator and 2000-instruction hook. No OS, module loader or filesystem. Panic and mute are accepted inside the shell. Exit or close the serial connection before changing clients. One-shot lua return 6*7 also works outside the shell.

Build using bash live.sh then python3 studio-update.py and node studio-test.cjs. The HTML patch uses the pinned R181 release. The board controls and terminal were tested in muted Chromium with simulated serial ports. See bridge-results.txt. Physical Web Serial and MIDI hardware remain unverified. This package is local and does not change the hosted gallery.
