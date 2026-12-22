# APC Live R110 · R9 player card

Use Alpha **APC Live R110 rev 6** on the wired R9. The OLED shows the bank, transport and Delta status. SIM means Bravo. Only ON means a physical APC. No local speaker, mic or SD. The empty-jack USB output is optional and quiet, at 1/128. Follow STOP and SILENT. All pad positions count from the top left.

## Start and stop

- On a normal reset, wait about five seconds. The band starts stopped with FLASH. After handback in Panic, release Shift and Stop, then tap Play once to unlock. A second Play starts the transport. K8 controls master. Stop All Clips stops the music. **Hold Shift and press Stop All Clips for Panic.**
- For the eight bars, stop first and hold Shift while tapping Record. This rehearses digitally without opening the card. Four kick strengths, a sustained Reed chord, then Delta’s four Bell notes in bar three. Kit and Bass drop out for bars five and six. The band stops at eight. From stopped, Shift + row 2 pad 6 toggles the verified USB Halo layer for the next run. Check the bank on the OLED.
- With the approved card and a real mk2, Shift + row 2 pad 7 requests the set with USB output. Shift + Play opens a live window for about 16 seconds or closes an open window. No automatic output on ordinary boot or Play. A computer emulating the panel needs the separate supervised heartbeat. See the [operator notes](README.md).
- To play by hand, **tap and release** Shift to open Pages. Top pad 6 opens drums. Kick pads in order of increasing force are row 3 pads 1 and 2, then row 2 pads 1 and 2. Tap Shift, top pad 1 to return to MIDI. Play D4, F4 and A4, hold Sustain and release the keys. Release Sustain. Tap Shift, top pad 4 for Scenes. The second side button calls scene two. Wait for the next bar.

## Choose a USB sound

Hold Shift and tap row 2 pad 5. The same shortcut returns to the band. Switching between band and library stops the previous view. Within the library, the old instrument stays playable through loading.

Highlight with a pad on the top four rows or turn K1. Bottom pad 8 or Right opens the selection. **Wait for the list before choosing again.** Left or bottom pad 1 goes up. Bottom pad 7 cancels a load. K2 pages and K3 changes banks inside a SoundFont. K4 clockwise one detent from full selects 48–75 for the next load. K5 clockwise limits the next load to one voice. Counterclockwise restores eight. Wait for READY or READY with reductions, then play. The lower two lines show the active source.

The following paths are **one-based list positions** on the verified scan. Start at the library root. Press bottom pad 8 after every number. Position 11 means row 2 pad 3. Check names on the OLED if the drive has changed.

| Sound | List positions | Play |
| --- | --- | --- |
| SoundFont 2 | 3 → 1 → 1 → 7 → 11 → 1 | The last choice is the program. Hold C4 to loop. |
| Decent Sampler | 3 → 1 → 2 → 5 → 1 | Choose 48–75 first. Play C4 singly. The long stereo release continues after key-up. |
| Prepared Loop | 2 → 4 | Choose full range. Sustain a chord from RAM. |
| Prepared Small | 2 → 5 | Full range. Try C3, E4 and E5 together. |

For a handover, hold Sustain, play C4 on the SoundFont, release the key, select the Decent Sampler sound, then play C3. Release Sustain. Let both tails finish before requesting a third sound. Stop cuts the tails. Bottom pad 6 selects a test saw. To get back to the full flash band, use the library shortcut.

If the USB drive is unavailable, the flash band still plays. A failed preset keeps the last working patch. Check the selection and retry. For a missed hub, stop, Panic and use the normal reset in the [recovery notes](README.md). Leave the panel in Panic for the next operator.
