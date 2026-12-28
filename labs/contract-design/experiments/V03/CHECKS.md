# V03 · Reproduce

From labs/contract-design/experiments/V03 in the linked repository

    bash run.sh
    /opt/browser-venv/bin/python browser.py

Use Bash, Python 3, Node, GCC C++17 and the installed Emscripten environment. Both compilers use -Wall -Wextra -Werror. The host enables UBSan. inputs.py reads accepted commits from handoff.json and checks predecessor metadata. R92 at 7f36d6c67f238d5bdb0a2c413a4a8496eab6c991 supplies labs/sequencer/r92/fixtures/memory-1.json as score and replay.csv as independent golden. Preserve frame, ordinal, port, status and both data bytes. Native output must match every line. Node compares all 737280 signed 16-bit samples per mix with the host and requires nonzero signal. The compiled demo must match the embedded page byte for byte with this toolchain.

## Five tests

1. **Independent extension.** replay.cpp Probe is an extra read-only observer. Prepare, reject empty input, then confirm the address of the last event during a successful call. Voice setup rejects channel 16 and recovers on channel zero. Invalid offset 32 after one write faults Emit, checked through stop and reprepare.
2. **Remove examples.** run.sh separately compiles the approved D03R header with just its D02 and D01 dependencies. No changes to those headers. Only adapters.hpp is consumer support.
3. **Coverage.** P06 scheduled output, routing partition and merge, and a voice input execute locally. V01 informs shared borrowing and V02 independent contexts. Neither benchmark is rerun. D12 transfers and remote clocks are outside scope. Tracks chords, repeats and automation need simultaneous admission. Rhythm retriggers and cuts need ordered release and attack. The probe checks note-off before same-frame retrigger, zero velocity release under sustain and CC64 up. Sample choke policy, pack parsing, device fidelity and unrestricted polyphony remain downstream. No profile fields added.
4. **Uniform preparation.** Work declares 0→1, 1→2, 2→1 MIDI windows and 1→1 MIDI to PCM. Same fits rule accepts 51+0 and 26+25, refuses 26+26 and 51+1. Two input windows can expose 102 events but one sink accepts only 51. The full fixture has 46 alternating controls plus five performance events. It checks ordered ties, failed append and failed merge, invalid bytes and decreasing offsets.
5. **Unused cost.** Host job bytes Emit/Split/Join/Voice/Probe are 3/3/3/40/3. Direct Emit to one voice uses one 256-byte window and one 64-byte PCM output. Routed duet uses four windows and two PCM outputs. Split validates once and selects twice, at most 153 visits and 51 writes. Admitted merge writes at most 51 events. Each voice visits at most 51 events across 32 frames. Second reader adds zero MIDI bytes. No allocation inside PB. Full render arrays and CSV belong to validation. No target cycles or stack qualification.

## Local publication

The self-contained candidate is labs/contract-design/web/V03/index.html with two relative downloads. browser.py serves the checkout locally, checks the root and nested page, downloads, Labs link, silent start, progress, nonzero output, mute and stop using a null audio sink. The shared catalogue and authenticated sync remain integration steps. Expected and observed results follow in evidence.txt.
