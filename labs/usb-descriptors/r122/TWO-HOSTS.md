# R122 · Two-computer field test

**Future physical test.** R122 used two USB links on one PC. The following procedure passed a local replay with cross-host timestamps disabled. The second computer and independent clock drift still need physical verification.

## Prepare

Use a separately authorized fixture. Preserve the wired panel, common ground and existing power arrangement. Have the bench owner verify the two computers’ power and USB connections before moving any cable. Keep the probe and Delta P3 updater separate. Leave all analog outputs, local audio, microphones, SD and monitoring disabled. The travel firmware stays installed until a new operator is assigned.

Use the private R143 kit on both trusted x86-64 Linux machines. The archive SHA-256 is `fd44d43a6ff4631678b91dfe67418bf9c8cdcf05c5bced49734f80c763d8594c`. Install Python 3 and libasound.so.2. Inside the extracted R122 directory run `sha256sum -c SHA256SUMS`. Follow its R122.md admission and targeted installation steps. Keep the two travel images and their verified recovery route available.

Only Alpha connects to host A. Only Charlie connects to host C. Resolve each fresh physical port and full UID independently. Set ALPHA on host A and CHARLIE on host C. Do not copy the other machine’s port numbers. Check each local card is free and the OS routes no system sound to it. Require the matching R143 role and idle output mask. Ensure both operators can immediately interrupt their local client on STOP, SILENT or trouble.

## Play

Use a fresh, increasing ID shared by the two commands. Run each line on **Charlie first**, wait for ARMED and start the matching Alpha command within 15 seconds. Finish and inspect one pair before moving on. Each take uses a single board per client. Keep network MIDI, software through and monitoring off.

| Take | Host C | Host A |
|---|---|---|
| MIDI check | `python3 -B r127/take.py C 900 straight midi --panel "${CHARLIE:?}"` | `python3 -B r127/take.py A 900 straight midi --panel "${ALPHA:?}"` |
| 40 s stereo | `python3 -B r127/take.py C 901 straight both --long --panel "${CHARLIE:?}"` | `python3 -B r127/take.py A 901 straight both --long --panel "${ALPHA:?}"` |
| Click and rim | `python3 -B r127/take.py C 902 onset both --panel "${CHARLIE:?}"` | `python3 -B r127/take.py A 902 onset both --panel "${ALPHA:?}"` |

For each ID, bring the private `.log`, `.in`, `.out` and `.stats` files for both roles together in one trusted `build/r127/takes/` directory after the clients exit. Preserve the role suffixes. Keep the files out of the web bundle.

```sh
python3 -B r127/compare.py build/r127/takes/900 --separate-hosts
python3 -B r127/compare.py build/r127/takes/901 --separate-hosts
python3 -B r127/compare.py build/r127/takes/902 --separate-hosts
```

Look for NATIVE, 24 messages each way on 900, 120 messages and 304 aligned markers each way on 901, then 48 rims per direction on 902. Require no lost releases, frame slips, leakage, echo, FIFO faults or missed deadlines. Report board elapsed times, 47/49-frame counts, FIFO ranges and clock feedback separately. Score right-minus-left in frames on each receiver and divide by 48 for ms. The two PC clocks have unrelated epochs. Absolute one-way latency requires a separate common time reference.

## Finish

Interrupt both clients on any failure. Stop Alpha first if manually intervening. Use the operator guide for Panic, idle verification, exact-target ROM recovery and the assigned handback. Verify the restored player is silent and reflashable and all host clients are closed. Preserve the probe firmware and leave SWD deselected and all bridges off.
