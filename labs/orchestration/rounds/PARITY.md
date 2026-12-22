# One miniMIDI performance across nine builds

Jill authorized R156–R171 as one campaign, split into independent rounds. Use the primary ledger at /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py from every worktree. The coordinator dispatches ready owners through the existing named sessions. Owners choose design, experiments and fixes. Supersede earlier quota thresholds. Work offline, preserve the current travel builds, keep playback tests digitally muted, do not flash, push or use real devices. End your claim with evidence and stop. No credentials, photos or private libraries in releases.

## Shared baseline

Read [One miniMIDI experience](../../../docs/one-minimidi.md) in the primary checkout at `/workspace/miniMIDI-v2/docs/one-minimidi.md`. It defines [shared behaviour](../../../docs/one-minimidi.md#shared-requirements), [target differences](../../../docs/one-minimidi.md#platform-differences) and the [six replay checks](../../../docs/one-minimidi.md#reference-performance). Use the same requirements revision across all nine builds.

## Sequencer page follow

Use the [shared page-follow behaviour](../../../docs/one-minimidi.md#sequencer-page-follow) for replay check 3. R157 owns shared APC behaviour, R160 supplies transport position, and R164 and the target owners apply it to physical controllers, simulated controllers and independently drawn step views. R171 verifies the results.

## Starting points

- P85 Wrap on labs/p85-wrap c687c5a, including live MIDI mirroring. Original chart /mnt/data/P85-wrap-manual.pdf. APC on labs/apc-emulator ca7af6f, Pocket, performance panel, R101, R135, R150 and shared key lights. Android on labs/android c9a3cf9 with the R154 WebView fixes. Use git show or git archive on a pinned revision to consume another owner's work.
- MIDI Room is the actual R11 WebSocket room under labs/virtual-rig. Studio is miniMIDI Studio under labs/usb-descriptors, including its offline and connected workflows. Reuse shared virtual-rig players and existing WebAssembly builds.
- R146, R149, R150 and /mnt/data/minimidi-channels include travel firmware, Linux updates and host tests. Linux base in /mnt/data/zero-work and /mnt/data/miniMIDI-Zero-Linux.zip. Retain recovery, USB, existing storage and headless workflows. Never ship a device image containing personal configuration. R80 covers WeAct. Never package a standalone Zero image for the bench's Delta updater.
- Respect the shared glossary and ADRs 0010 and 0011 under labs/orchestration in the primary checkout. Keep routing identity at the boundary, no hidden source tracking after merge. Preserve opt-in sound and mute, shared applied state, local navigation, release pairing and the Labs home link. Reuse the R134/R142 libraries, R138/140 store, R141 tape and existing VM code.
- Waveshare 1.3 inch LCD HAT with ST7789, 240 × 240, joystick and three buttons. Verify pinouts independently for RP2040-PiZero and Linux Zero boards using the [HAT documentation](https://www.waveshare.com/1.3inch-lcd-hat.htm) and board schematics. Document actual collisions and alternatives. Never assume identical GPIO numbers across headers.

## Handoffs

Use the same event units at boundaries (MIDI bytes, monotonically increasing audio frame numbers at a declared sample rate, stereo PCM with format indicated). Each shared contribution must be callable by the common C++ player, with a reproducible test and a worked example. Reuse the existing code. Give the integrating owner branch, commit, paths, build instructions and limits via the ledger. Integration owners can vendor or link pinned contributions in their own checkout and resolve mismatches there. Never edit a sibling checkout. R164 owns a single reproducible baseline and common replay. The target owners consume it and report any necessary shared corrections. Coordinate corrections through the ledger before the final comparison.

For each target deliver the actual runnable artifact, build recipe, concise guide, test results and resource report. Stage a self-contained handoff under /mnt/data/miniMIDI-parity/RNNN/ and commit source and evidence locally. Leave signed APK keys and private data out. Web owners refresh only their own existing Labs surface. A build or mock alone does not demonstrate integration. Hold unresolved work with a concrete next step. R164 pins the common player, requirements and fixture revisions. R165–R170 include their [build record](../../../docs/build-record.md) rows with their handoffs. R171 consolidates all nine rows into one release index, verifies the evidence and carries forward any open differences. Keep individual round results in the ledger.
