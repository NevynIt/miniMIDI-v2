Historical hold, superseded by README.md.

# R284 · Physical hold · Alpha unavailable

[Inspect the failure and offline repair](https://ai.dweomyr.it/minimidi/probe-hub/#r284). **Do not run the pilot or resume physical tests.** This export is evidence and an offline regression only. No timing admission, physical success or safe Alpha recovery is claimed.

## Physical checkpoint

Jill authorized only the R9 A/C SRAM trial. R276 last released epoch 829. Full USB UIDs and SWD EP0 matched on both paths before the trial. Probe 7-1 50444668805F701C, P2 GP6/7 Alpha 5-1 A1257247063E2178 M33, P4 GP28/29 Charlie 3-1 50447350C057631C M0+. Alpha preflight R110 rev6 stopped, SD and local audio disabled and ISO muted. No physical audio, B/D, card, host operations, flash modifications or probe firmware changes. See before.txt, fault.txt and release.txt.

A stale host variable stopped the first invocation before loading. After correcting that, the idle pilot on Alpha core 0 exceeded the host 100 ms timeout. The R275 cleanup path attempted scratch and register restoration without first verifying a normal breakpoint return. The register equality check failed before the scratch equality check. The original host process exited and no saved register context remains. Alpha CDC did not respond. SWD showed active HardFault, INVSTATE and forced escalation. VTOR still pointed inside the temporary region after writeback. No reset or further experiment attempted. Charlie answered its directed USB ping. Probe idle epoch 850, slot/active/queued/pending/faults/OE/pulls zero, bridges off and clients closed. **Alpha is not released for reuse.** Post-fault silence and original application state cannot be verified.

My pilot used offset 660 for B, the M0+ offset, on M33. B actually spans [648,776). The linked pilot in Unicorn writes 0x107 to the context pointer at +776, 0x146 to padding and 0x186 to the finish breakpoint at +784. The next output store fails at 0x2007f174 under unmapped-memory emulation. This is a reproducible defect. The exact physical fault PC and ordering are unknown. pilot/ contains forensic inputs only. The archived collector has an added execution stop. Do not copy its exception cleanup.
