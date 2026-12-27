# Night Crossing · R197

[Open Circuit exchange](https://ai.dweomyr.it/minimidi/object-store/?exchange) or open index.html offline. The live Object Store home links to the same demo. The assigned Labs origin on port 8105 was verified using muted Chromium. Public authentication and physical devices were outside the test.

1. Choose Tracks → Rhythm. Play source and Play result. Step five goes from two notes to one. The pads audition the destination. Enable sound is optional. Mute and Stop are independent controls.
2. Open a local .ncs, a Pack folder or a ZIP. Select a forward first pattern such as Tracks DLR Bristol or Rhythm DN 1. Choose miniMIDI, inspect the preview, consent and save. This MMP1 includes the exact supplied ZIP, or the supplied folder files archived locally, plus the selected NCS, path and editable phrase. A standalone session has no Pack assets. Keep the MMP1 as the reversible master.
3. Reopen the MMP1 and choose its original instrument with no destination template. Expect zero differences. Change first velocity. The table shows zero-based offset and decimal bytes. Undo or approve a new copy. Recover original downloads the input archive or session. A shared Rhythm retrigger velocity cannot be edited independently and will refuse a mismatched return.
4. For the other instrument choose a real destination NCS. The default Probe.ncs uses an original synthetic structure for software testing only. Review the event count, dropped notes, template changes and affected bytes before saving. To keep the chord as sound instead, render the source phrase through miniMIDI Tines. Rendering produces a mono 48 kHz PCM16 WAV, with no editable parts or claim of matching Circuit timbre.

## Fresh native trees

From this directory with Python 3.10+, run the preview on a **copy** of the destination ZIP or directory. The path must identify the template used for the export. For example, after transferring Bristol onto DN 1, use Bash:

```bash
args=(python3 -B assemble.py /tmp/minimidi-circuit/Rhythm.zip 'Rhythm/00_Circuit Rhythm Factory Pack v1.0/Sessions/00_DN 1.ncs' Exchange.ncs)
"${args[@]}"
"${args[@]}" --approve TOKEN_FROM_PREVIEW --save /tmp/new-crossing
```

For a render, substitute the exact target PCM path and Tines.wav. This affects **all** projects referencing the slot. Preview reports trim or zero padding to match its current length. No session retargeting. The R187 writer creates a new directory and compares every byte on reread. No companion files. Use a private, stable local parent. Failed writes may leave an incomplete new directory. No in-place changes or automatic boot selection.

## Contract for Studio

Use core.js as a Node module or include it in a browser closure. Pass Uint8Array. parse(bytes) reads the R191 first lane. convert(phrase, template) returns b, diff triples, changed phrase, prior count and dropped count. bundle(phrase, assets) and unpack(bytes) implement the R161 MMP1 container with a phrase.json profile, up to 20 flat sections. This profile needs an adapter in other players. The browser uses original.ncs, path.txt and optional source.zip. The named render tests use source.zip and render.wav. The JS projection holds steps, bpm and notes [zero-based step, sixth-step tick, pitch, velocity, gate in sixths]. See ui.js for exact return versus explicit template transfer. Keep the original and new file separately.

- Tracks USER 160780 and Rhythm RUSE 169092 only. First pattern, forward from zero, standard rate, integer BPM 40–240. Unknown layouts refuse. The tempo at 52 affects all lanes. End at 1636 or 996, inclusive. Tracks starts at 740 with 28 bytes per step, mask at +0 and up to six pitch/gate/tick/velocity groups from +4. Rhythm starts at 740 with stride 8, pitch/gate/tick mask/velocity at +0…3. Preserve high gate bits. First listed hit wins on Rhythm. The Rhythm interpretation is provisional. No inference of empty slots from zeros.
- Destination probability, sample choices, modulation, effects, scenes, chains, patches, routing and other lanes stay in the template. The projected player ignores them. Incoming assets survive in the master only. No inferred Grid binding, sidechain, pan law, automation timing or FX equivalence. Cross-model output is a destructive simplification on a fresh copy. A direct A→B→A conversion cannot restore omissions. Return via the master.
- Browser cap 64 MiB input and generated MMP1, 8192 entries. ZIP input reads selected sessions with CRC and size checks, retaining the supplied archive unchanged. Folder selection cannot retain empty directories or OS metadata. Keep trusted inputs. Desktop R187 limit 256 MiB. No user uploads. Preparation and archive handling use host memory outside 1–32-frame stereo S16 48 kHz R164 render calls. Check 4 render, 5 refusal and 6 exchange for Studio and future adapters across all nine targets. No generic player change.

## Evidence and replay

Obtain the two Novation example ZIPs privately as [Tracks.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) and [Rhythm.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) in /tmp/minimidi-circuit. Validate using inputs.sha256 there. No vendor content or private render included. Use Node, Playwright Chromium, Python, FFmpeg and C++17.

- python3 -B build.py regenerates standalone index.html. The regular web/build.py bundles the same page. refresh.py takes a pre-Circuit built Object Store HTML in the checkout to refresh only the hosted index. node browser.cjs runs against port 8105. [Browser evidence](browser.txt) covers the six synthetic directions, nonzero digital peaks, both archive returns, template and rejection checks. Bristol returned velocity 67→48 at 747, DN 1 returned 96→48 at 743. Unedited returns compared equal. Playback ran muted.
- python3 -Bu check.py uses the local archive/render pairs named in check.py under /mnt/data. [Native evidence](results.txt) includes digests, exact diffs, wall time and process peak RSS. The original source ZIP survives each MMP1 byte comparison. Bristol → DN 1 changed 14 bytes for three notes. DN 1 → Bristol changed 20 for five. Whole destination trees reread exactly with only the declared session changes. Truncated NCS and damaged project CRC refused.
- Night Train MP3, Glass Tide WAV, Night Ferry WAV and R47 NIGHT 8 WAV paired with the R46 kit are existing previews. FFmpeg decodes to mono 48 kHz. R161 streamed each complete render digitally with zero underruns. For each destination the test separately applies (a) a deliberately coarse two-second level envelope at 120 BPM on note 60, and (b) a clipped-to-length audio excerpt in the longest destination sample slot. All eight phrase trees and eight PCM trees passed. These are explicit experimental choices on disposable copies. They do not reconstruct the named scores or imply that the R47 render was regenerated from R46.
- Firmware unidentified. Exact byte evidence is stronger than the musical hypotheses. Device acceptance, native timing, fidelity and complete arrangement exchange remain unverified. Next compare a single changed velocity against a Components save and test a separate hardware copy under future authorization.

Original code and synthetic example © NevynIt 2026 MIT. R187 7846e4d8, R161 e2b76d3e, R191 6221fb26 and R196 ab6c4c8a supplied the storage, parser, player bridge, monitor and ZIP reader. R164 1b2d4337 WASM via R191. [Namir Sayed-Ahmad Baraza](https://github.com/namirsab/circuit-tracks-tools/tree/f064cee7fd9ba755ed768b152a7734ef7e9b114a) Tracks layout via R188. [Arjun Barrett](https://github.com/101arrowz/fflate) fflate 0.8.3 for folder archives. MIT notices in LICENSE, TOOLS-LICENSE and fflate.txt and the interactive page. Novation content rights separate.
