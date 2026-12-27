# V02 · Validation record

From labs/contract-design/experiments/V02 run these commands with assertions enabled in a checkout containing the pinned Git objects.

```sh
bash run.sh
python3 local.py
```

Use Python 3, Unicorn 2.1.4, GNU C/C++17, GNU Arm 12.2.1, Emscripten, Node and Playwright Chromium. Set FIRMWARE to the numbered export parent if needed. The default is /mnt/data/Firmware. Set PYTHONPATH to the Unicorn installation. The compiler flags include -Wall -Wextra -Werror. Arm uses -Os, Thumb, soft ABI and no IPA constant propagation. A different toolchain can change exact instruction counts. The local server binds only loopback and exits after testing.

## Pins and scope

[handoff.json](handoff.json) pins D12, D02, D03R and D10. inputs.py follows 120 stage records by Git object, checking identities and final outcomes. D01 is 1849d20afadfa6b5a44754b4488567036c44d024. D03 audit is 358866cc21ad0c46d3907133539fc1e47bf44939. D04R is 921ae0ce9ee519f2e130042d43241aa90c8d2fc8. The earlier D03 is used only for the historical probe. No approved sources change.

[pins](pins) checks the exact input manifests by digest. R213 5da3a0b6a82b13512d4db3f404324a6fb714a1c7 provides the old pulse and R35 envelope regression. R229 e871644d149c89b61ff2ba29d2ee4d0440d4bfb7 and R208 e559e604daeb65a6334a60b3876dcd236e1471a4 supply the FM primitives and tables. voice.cpp adapts R249 871932257d349e3924e0c48a64d848574e8fa7f7 keys.c. Keep their repository license and DSP notices. R204/R207 headers support those earlier exports only. The new PB uses D03R. R266 is linked only to the VM regression.

## Five tests

1. **Independent extension.** [replay.cpp](replay.cpp) checks the old pulse at levels 1024, 2048 and 2016, then uses one R249 reference slot per independent context. Native UBSan checks exact saturated PCM for both dispatch shapes over 72 blocks per size, vacancy, held steal, stale key-up, preferential tail reuse, final retirement, stopped output discard and reprepare. Fifty stale releases after 51 same-key attacks leave the newest voice alive. [shapes.cpp](shapes.cpp) adds a frame-31 clock generator, latest-window RR recorder and PCM byte sink. Invalid binding fails and a fresh preparation returns idle.
2. **Remove examples.** Compile the D10/D03R/D02/D01 and D12 closure with no examples in the translation unit. D04R compiles alone. No sample bank, MIDI allocation policy or playback code in the kernel ABI.
3. **Coverage.** [coverage.csv](coverage.csv) preserves the audit columns, with separate V02 verdict and evidence. The inventory at 5b073889c71df9e470f48587f86c26f248c94918 agrees in both directions including the independent M01–M90 reverse table. 57 units, 90 unique capabilities, 24 processing units, 46 processing capabilities. The other 33 rows retain their provider boundaries. Execution of a shape does not qualify every product in that row.
4. **Uniform preparation.** One Work comparison admits generator, recorder, tap and eight voices. Nine voices and an RR tap under a PB-only budget fail. D10 accepts a matching symbol pair and rejects a missing dependency. D12 accepts two available slots and rejects one. Neither probe launches a scheduler.
5. **Unused cost.** [measure.py](measure.py) checks one table symbol and counts actual PB and sound entries for each measured block. No dummy PB in the RR-only export. One voice carries no spare slots. Idle costs remain because this experiment schedules all admitted jobs. Counts include the native call boundary. See [results](counts.txt).

## Inventory replay and remaining limits

The unmodified historical probe passes with its original entry profile. Exporting an RR-only service with no process member fails as expected there. inputs.py ports the diagnostic to D03R, selects explicit entry sets, substitutes a local half-gain for the retired convenience helper and moves synth checks to the independent client. Both probes yield input 12000, peak 6000, 16384-byte history, echo 12000, RR byte 73 and restart block 100. D03R distinguishes a portless PB+RR monitor from RR alone. The former P23/P24 export gap closes. Service deadlines, network and DMA behavior remain outside that result.

R266 accepts four events and rejects five while D02 accepts five. A 51-event source therefore cannot assume transparent VM admission. The background mailbox represents a service boundary only. No Lua interpreter, GC bound or MSP execution claim. Native extension rejection, mixed outputs and failure recovery run in the ported probe. D03R examples exercise mixer, echo, MIDI transformer, Tracks-style polyphony and Rhythm-style same-lane retrigger, missing flip, stale release and CC changes. V08 owns full Circuit timing and multi-lane playback.

Unicorn loads the ten SRAM-only builds into separate address spaces. M0 models M0+ ISA. Each checks all 72 PCM blocks, including silence, against the host stream. Instruction hooks observe blocks 0, 1, 2, 6 and 71. The two hashes in golden.sha256 pin native action/PCM records and the musical replay. All 864000 WASM samples and 27000 slot rows match native, including dispatch parity. local.py checks the embedded page at 320 and 1280 pixels, the Labs return URL, exact linked downloads, mode changes, cursor movement, nonzero digital signal and silence after mute and stop. No board, deployment, transport or hardware timing qualification.
